// SPDX-License-Identifier: MIT
// Plugin-side research CLI. stdin = bounded raw container bytes; stdout = MusicXML
// iff successful; stderr = fixed description; no paths, process launch or networking.
#include <algorithm>
#include <cmath>
#include <charconv>
#include <cstdint>
#include <array>
#include <iostream>
#include <locale>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "boundedzip.h"
#include "musx/musx.h"
#include "musx/util/Logger.h"
#include "score_encoder.h"

namespace {
using namespace reprise_helper;
using namespace musx::dom;
using musx::util::Fraction;
using Tick = int64_t;
enum class AccidentalDisplay { Automatic, Forced, Parenthesized };
struct WrittenPitch { char step; int alter; int octave; AccidentalDisplay display; };
struct Pitch {
    char step;
    int alter;
    int octave;
    bool tieStart;
    bool tieEnd;
    AccidentalDisplay display;
    std::optional<WrittenPitch> written;
};
struct Transpose { int diatonic; int chromatic; };
struct StandardSound {
    std::string_view name;
    std::string_view musicXmlSound;
    int midiProgram; // MusicXML is one-based.
};
enum class Mark { Accent, Staccato, Tenuto, Staccatissimo, Marcato, DetachedLegato, Fermata, Trill };
enum class Placement { Automatic, Above, Below };
struct WrittenMark { Mark mark; Placement placement; bool operator==(const WrittenMark&) const = default; };
struct SlurMark { int number; bool start; CurveContourDirection placement; };
struct LyricRun {
    std::string text;
    bool hyphenBefore;
    bool hyphenAfter;
};
struct LyricMark {
    int line;
    std::vector<LyricRun> runs;
    enum class Extension { None, Start, Stop } extension = Extension::None;
};
struct Event {
    EntryNumber sourceEntry;
    Fraction at;
    Fraction duration;
    int type;
    int dots;
    int edu;
    bool grace;
    std::vector<Pitch> pitches;
    std::vector<SlurMark> slurs;
    std::vector<WrittenMark> marks;
    std::vector<LyricMark> lyrics;
    bool graceSlash = false;
    std::vector<std::string_view> beams;
};
using Voices = std::map<int, std::vector<Event>>;
struct Meter {
    int id;
    int beats;
    int unit;
    std::vector<int> groups;
    int sourceUnit;
    std::vector<int> sourceGroups;

    bool sameSignature(const Meter& other) const
    {
        return unit == other.unit && groups == other.groups
               && sourceUnit == other.sourceUnit && sourceGroups == other.sourceGroups;
    }
};
struct Key { int fifths; bool minor; bool hidden; bool operator==(const Key&) const = default; };
struct Clef { char sign; int line; int octave; bool operator==(const Clef&) const = default; };
struct Attributes {
    std::optional<Key> key;
    std::optional<Clef> clef;
    std::optional<Key> writtenKey;
    std::optional<Clef> writtenClef;
};
struct Staff {
    int id;
    std::map<int, Voices> measures;
    std::set<int> voices;
    std::map<int, Attributes> attributes;
    std::string name;
    std::string abbreviation;
    bool showName = true;
    bool hasExplicitName = false;
    bool hasExplicitAbbreviation = false;
    bool hasSourceTransposition = false;
    std::optional<Transpose> transpose;
    std::optional<StandardSound> standardSound;
    std::set<std::string> concertPitchLosses;
    std::set<std::string> writtenPitchLosses;
};
using Losses = std::set<std::string>;

std::string checkedLabel(std::string text, Losses& losses, const char* invalid, const char* oversized)
{
    if (text.size() > 4096) {
        losses.insert(oversized);
        return {};
    }
    // Canonical XML character range; also reject malformed UTF-8 rather than
    // risking an invalid conversion due only to optional metadata.
    for (size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i++]);
        uint32_t cp = first;
        size_t trailing = 0;
        uint32_t minimum = 0;
        if (first >= 0xC2 && first <= 0xDF) { cp = first & 0x1F; trailing = 1; minimum = 0x80; }
        else if (first >= 0xE0 && first <= 0xEF) { cp = first & 0x0F; trailing = 2; minimum = 0x800; }
        else if (first >= 0xF0 && first <= 0xF4) { cp = first & 0x07; trailing = 3; minimum = 0x10000; }
        else if (first >= 0x80) { cp = 0; }
        for (size_t n = 0; n < trailing; ++n) {
            if (i == text.size()) { cp = 0; break; }
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xC0) != 0x80) { cp = 0; break; }
            cp = (cp << 6) | (next & 0x3F);
        }
        if (cp < minimum || !(cp == 0x09 || cp == 0x0A || cp == 0x0D
                              || (cp >= 0x20 && cp <= 0xD7FF)
                              || (cp >= 0xE000 && cp <= 0xFFFD)
                              || (cp >= 0x10000 && cp <= 0x10FFFF))) {
            losses.insert(invalid);
            return {};
        }
    }
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) return {};
    return text;
}

// File Info is user-authored metadata, not engraved text or proprietary
// font resources. Bound it separately and do not forward Enigma commands.
using FileInfo = texts::FileInfoText;
std::string plainFileInfo(const DocumentPtr& doc, FileInfo::TextType type, Losses& losses)
{
    const auto item = doc->getTexts()->get<FileInfo>(Cmper(type));
    if (!item || item->text.empty()) return {};
    if (item->text.size() > 4096) {
        losses.insert("oversized-file-info-not-preserved");
        return {};
    }
    return checkedLabel(musx::util::EnigmaString::trimTags(item->text), losses,
                        "invalid-file-info-not-preserved", "oversized-file-info-not-preserved");
}

std::string checkedStaffLabel(std::string label, Losses& losses)
{
    return checkedLabel(std::move(label), losses,
                        "invalid-staff-label-not-preserved", "oversized-staff-label-not-preserved");
}

void xmlText(std::ostream& out, std::string_view text)
{
    for (char c : text) {
        switch (c) {
        case '&': out << "&amp;"; break;
        case '<': out << "&lt;"; break;
        case '>': out << "&gt;"; break;
        case '\r': out << "&#13;"; break;
        default: out << c; break;
        }
    }
}

Meter basicMeter(const MusxInstance<others::Measure>& measure, const DocumentPtr& doc)
{
    check(bool(measure), "missing measure");
    // musxdom's permissive mode can truncate mismatched composite groups.
    // Read the array boundary flags before trusting a single component.
    auto singleGroup = [](const auto& data) {
        return data && !data->items.empty() && data->items.size() <= 16
               && std::none_of(data->items.begin() + 1, data->items.end(), [](const auto& entry) {
                    return !entry || entry->startGroup;
                }) && bool(data->items.front());
    };
    if (measure->compositeNumerator) {
        check(singleGroup(doc->getOthers()->get<others::TimeCompositeUpper>(SCORE_PARTID, Cmper(measure->beats))),
              "unsupported composite numerator groups");
    }
    if (measure->compositeDenominator) {
        check(singleGroup(doc->getOthers()->get<others::TimeCompositeLower>(SCORE_PARTID, Cmper(measure->divBeat))),
              "unsupported composite denominator groups");
    }
    const auto signature = measure->createTimeSignature();
    check(signature && signature->components.size() == 1, "unsupported meter components");
    const auto& original = signature->components.front();
    check(original.units.size() == 1 && original.units.front() > 0 && original.units.front() <= 4096
          && !original.counts.empty() && original.counts.size() <= 16, "unsupported meter beat unit");
    for (const auto& count : original.counts) {
        check(count.numerator() > 0 && count.numerator() <= 64 && count.denominator() == 1,
              "fractional or out-of-range meter count");
    }
    // Use the parser's documented dotted-unit normalization, e.g. 2*1536 EDU = 6/8.
    const auto value = original.normalizeCompound();
    const auto unit = value.units.front();
    check(unit > 0 && 4096 % unit == 0, "unsupported normalized meter unit");
    Meter result{ measure->getCmper(), 0, 4096 / unit, {}, original.units.front(), {} };
    for (const auto& count : original.counts) {
        result.sourceGroups.push_back(count.numerator());
    }
    for (const auto& count : value.counts) {
        check(count.denominator() == 1 && count.numerator() > 0 && count.numerator() <= 64 - result.beats,
              "normalized meter exceeds beat limit");
        result.groups.push_back(count.numerator());
        result.beats += count.numerator();
    }
    check(signature->calcTotalDuration() == Fraction(result.beats, result.unit), "inconsistent meter duration");
    return result;
}

void writeMeter(std::ostream& out, const Meter& meter)
{
    // One beat/beat-type pair: MuseScore retains a '+' numerator but its
    // MusicXML reader doesn't consume multiple distinct denominator pairs.
    out << "<time><beats>";
    for (std::size_t i = 0; i < meter.groups.size(); ++i) {
        if (i) out << '+';
        out << meter.groups[i];
    }
    out << "</beats><beat-type>" << meter.unit << "</beat-type></time>";
}

struct WrittenBarlines {
    bool forwardRepeat = false;
    int backwardPasses = 0;
    std::string_view rightStyle;
    int startEnding = 0;
    int endEnding = 0;
    bool openEnding = false;
};

WrittenBarlines convertBarlines(const DocumentPtr& doc, const MusxInstance<others::Measure>& measure,
                                bool drawFinalBarline, Losses& losses)
{
    using Bar = others::Measure::BarlineType;
    using Action = others::RepeatActionType;
    using Trigger = others::RepeatTriggerType;
    WrittenBarlines result;
    result.forwardRepeat = measure->forwardRepeatBar;
    if (measure->hasTextRepeat) losses.insert("repeat-text-markers-and-jumps-not-preserved");
    if (measure->backwardsRepeatBar) {
        const auto backward = doc->getOthers()->get<others::RepeatBack>(SCORE_PARTID, measure->getCmper());
        // Finale's Always/OnPass and explicit targets are not conventional
        // finite repeats. Do not silently turn them into two passes.
        if (backward && backward->jumpAction == Action::JumpAuto && backward->trigger == Trigger::UntilPass
            && backward->passNumber >= 2 && backward->passNumber <= 32 && !backward->resetOnAction
            && !backward->hidden && !backward->individualPlacement && !backward->staffList) {
            result.backwardPasses = backward->passNumber;
        }
    }
    const auto left = measure->leftBarlineType;
    if (left != Bar::None && left != Bar::Normal && left != Bar::OptionsDefault) {
        losses.insert("explicit-left-barline-not-preserved");
    }
    if (result.backwardPasses) return result;
    switch (measure->barlineType) {
    case Bar::Normal:
        if (drawFinalBarline) result.rightStyle = "light-heavy";
        break;
    case Bar::OptionsDefault:
        if (drawFinalBarline) result.rightStyle = "light-heavy";
        break;
    case Bar::Double: result.rightStyle = "light-light"; break;
    case Bar::Final: result.rightStyle = "light-heavy"; break;
    case Bar::Solid: result.rightStyle = "heavy"; break;
    case Bar::Dashed: result.rightStyle = "dashed"; break;
    case Bar::Tick: result.rightStyle = "tick"; break;
    // The pinned DOM uses None also for an absent barline field.
    case Bar::None: case Bar::Custom:
        losses.insert("special-right-barline-not-preserved");
        break;
    }
    return result;
}


void addConventionalEndings(const DocumentPtr& doc,
                            const MusxInstanceList<others::Measure>& measures,
                            std::map<int, WrittenBarlines>& barlines, Losses& losses)
{
    using Action = others::RepeatActionType;
    using Trigger = others::RepeatTriggerType;
    const auto others = doc->getOthers();
    const auto ending = [&](int id) { return others->get<others::RepeatEndingStart>(SCORE_PARTID, id); };
    const auto passIs = [&](int id, int pass) {
        const auto list = others->get<others::RepeatPassList>(SCORE_PARTID, id);
        return list && list->values == std::vector<int>{pass};
    };
    const auto plain = [&](const auto& e) {
        if (!e || e->hidden || e->trigger != Trigger::OnPass || e->jumpIfIgnoring) return false;
        const auto custom = others->get<others::RepeatEndingText>(SCORE_PARTID, e->getCmper());
        return !custom || custom->text.empty();
    };
    int forward = 0;
    for (std::size_t i = 0; i < measures.size(); ++i) {
        if (measures[i]->forwardRepeatBar) forward = measures[i]->getCmper();
        if (!forward || !measures[i]->hasEnding) continue;
        const int first = measures[i]->getCmper();
        const auto a = ending(first);
        if (!plain(a) || !passIs(first, 1)
            || (a->jumpAction != Action::JumpAuto && a->jumpAction != Action::JumpAbsolute
                && a->jumpAction != Action::JumpRelative)) continue;
        for (auto k = i; k + 1 < measures.size() && k - i < 128; ++k) {
            const auto& m = measures[k];
            if (m->hasTextRepeat || (k != i && (m->hasEnding || m->forwardRepeatBar))) break;
            if (!m->backwardsRepeatBar) continue;
            const int last = m->getCmper();
            const int second = measures[k + 1]->getCmper();
            const auto b = ending(second);
            const auto back = others->get<others::RepeatBack>(SCORE_PARTID, last);
            // Finale's internal always-jump is finite only because pass 2 skips
            // this first ending and the repeat end inside it. Verify the whole
            // pair; do not model standalone Always or jump-to-marker as a repeat.
            if (!plain(b) || !passIs(second, 2) || !measures[k + 1]->hasEnding
                || measures[k + 1]->backwardsRepeatBar || measures[k + 1]->forwardRepeatBar
                || measures[k + 1]->hasTextRepeat || a->calcTargetMeasure() != second
                || !(b->jumpAction == Action::NoJump || (b->jumpAction == Action::JumpAbsolute && b->targetValue == 0))
                || !back || back->hidden || back->resetOnAction || back->jumpAction != Action::JumpAuto
                || back->calcTargetMeasure() != forward
                || !((back->trigger == Trigger::Always && back->passNumber == 0)
                     || (back->trigger == Trigger::UntilPass && back->passNumber == 2))) break;
            barlines.at(first).startEnding = 1;
            barlines.at(last).endEnding = 1;
            barlines.at(last).backwardPasses = 2;
            auto& tail = barlines.at(second);
            tail.startEnding = tail.endEnding = 2;
            // Last ending from Finale's normal 1–2 setup has no closing hook
            // in the native export. Per-system/individual offsets aren't translated.
            tail.openEnding = true;
            if (a->individualPlacement || b->individualPlacement || back->individualPlacement) {
                losses.insert("repeat-ending-individual-layout-not-preserved");
            }
            i = k + 1;
            forward = 0;
            break;
        }
    }
    for (const auto& m : measures) {
        const auto& line = barlines.at(m->getCmper());
        if (m->hasEnding && !line.startEnding) losses.insert("repeat-endings-not-preserved");
        if (m->backwardsRepeatBar && !line.backwardPasses) losses.insert("custom-backward-repeat-not-preserved");
    }
}
void writeBarline(std::ostream& out, const WrittenBarlines& barline, bool start, bool systemEndings)
{
    // Voltas are system objects in Reprise. Repeating the MusicXML ending
    // on every part creates multiple native voltas at the exact same measures.
    const int startEnding = systemEndings ? barline.startEnding : 0;
    const int endEnding = systemEndings ? barline.endEnding : 0;
    if (start) {
        if (!barline.forwardRepeat && !startEnding) return;
        out << "<barline location=\"left\">";
        if (barline.forwardRepeat) out << "<bar-style>heavy-light</bar-style>";
        if (startEnding) out << "<ending number=\"" << startEnding << "\" type=\"start\"/>";
        if (barline.forwardRepeat) out << "<repeat direction=\"forward\"/>";
    } else {
        if (!barline.backwardPasses && !endEnding && barline.rightStyle.empty()) return;
        out << "<barline location=\"right\">";
        if (barline.backwardPasses) out << "<bar-style>light-heavy</bar-style>";
        else if (!barline.rightStyle.empty()) out << "<bar-style>" << barline.rightStyle << "</bar-style>";
        if (endEnding) {
            out << "<ending number=\"" << endEnding << "\" type=\""
                << (barline.openEnding ? "discontinue" : "stop") << "\"/>";
        }
        if (barline.backwardPasses) {
            out << "<repeat direction=\"backward\" times=\"" << barline.backwardPasses << "\"/>";
        }
    }
    out << "</barline>\n";
}

std::optional<Key> basicKey(const MusxInstance<KeySignature>& key, Losses& losses,
                            KeySignature::KeyContext context = KeySignature::KeyContext::Concert)
{
    if (!key || key->keyless || !key->isBuiltIn() || key->calcEDODivisions() != 12) {
        losses.insert("keyless-or-custom-key-not-preserved");
        return {};
    }
    const int fifths = key->getAlteration(context);
    if (fifths < -7 || fifths > 7) {
        losses.insert("key-fifths-out-of-range");
        return {};
    }
    if (key->hideKeySigShowAccis) losses.insert("forced-accidental-display-not-preserved");
    return Key{ fifths, key->isMinor(), key->hideKeySigShowAccis };
}

std::optional<Clef> basicClef(const DocumentPtr& doc, const MusxInstance<others::Staff>& staff,
                             ClefIndex index, Losses& losses)
{
    try {
        const auto clefOptions = doc->getOptions()->get<options::ClefOptions>();
        if (staff && clefOptions && index < clefOptions->clefDefs.size() && staff->calcNumberOfStafflines() == 5
            && staff->notationStyle == others::Staff::NotationStyle::Standard) {
            const auto def = clefOptions->getClefDef(index);
            if (def && !def->isShape && !def->isBlank() && def->staffPosition >= -8 && def->staffPosition <= 0
                && def->staffPosition % 2 == 0) {
                const auto [type, octave] = def->calcInfo(staff);
                const char sign = type == music_theory::ClefType::G ? 'G' : type == music_theory::ClefType::F ? 'F'
                                  : type == music_theory::ClefType::C ? 'C' : '\0';
                if (sign && octave >= -2 && octave <= 2) {
                    // Staff positions in this five-line case count half-lines from the top.
                    return Clef{ sign, 5 + def->staffPosition / 2, octave };
                }
            }
        }
    } catch (const std::exception&) {
        // Missing/unsupported clef metadata: do not infer from Finale clef indices.
    }
    losses.insert("special-or-missing-clef-not-preserved");
    return {};
}

// Parsed upstream syllables are plain text. Reject malformed or optional
// overlong runs rather than feeding invalid UTF-8/XML to the native reader.
bool validLyricRun(std::string_view text)
{
    if (text.empty() || text.size() > 1024 || text.find_first_not_of(" \t\r\n") == std::string_view::npos) return false;
    for (size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i++]);
        unsigned cp = first;
        unsigned tail = 0, least = 0;
        if (first >= 0xC2 && first <= 0xDF) { cp &= 0x1F; tail = 1; least = 0x80; }
        else if (first >= 0xE0 && first <= 0xEF) { cp &= 0x0F; tail = 2; least = 0x800; }
        else if (first >= 0xF0 && first <= 0xF4) { cp &= 0x07; tail = 3; least = 0x10000; }
        else if (first >= 0x80) return false;
        while (tail--) {
            if (i == text.size()) return false;
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (next & 0x3F);
        }
        if (cp < least || !(cp == 0x9 || cp == 0xA || cp == 0xD
                           || (cp >= 0x20 && cp <= 0xD7FF)
                           || (cp >= 0xE000 && cp <= 0xFFFD)
                           || (cp >= 0x10000 && cp <= 0x10FFFF))) return false;
    }
    return true;
}

void addLyrics(const DocumentPtr& doc, std::vector<Staff>& staffs, Losses& losses)
{
    const auto detailPool = doc->getDetails();
    if (!detailPool) return;
    for (auto& staff : staffs) {
        using Line = std::pair<LyricTextType, Cmper>;
        struct Attachment { Event* event; int measure; int voice; size_t ordinal; };
        struct Pending { Attachment anchor; int line; size_t mark; EntryNumber end; };
        std::map<EntryNumber, Attachment> index;
        std::map<int, std::vector<std::pair<int, Event*>>> voiceEvents;
        std::map<Line, int> lines;
        std::vector<Pending> pending;
        for (auto& [measure, voices] : staff.measures) {
            for (auto& [voice, events] : voices) {
                for (auto& event : events) {
                    auto& sequence = voiceEvents[voice];
                    auto [it, inserted] = index.emplace(event.sourceEntry, Attachment{&event, measure, voice, sequence.size()});
                    if (!inserted) it->second.event = nullptr;
                    sequence.emplace_back(measure, &event);
                }
            }
        }
        // Sequence blocks are deterministic: Finale verse, then chorus, then
        // section, ascending text number within each kind.
        using AssignmentList = std::vector<MusxInstance<details::LyricAssign>>;
        std::map<EntryNumber, AssignmentList> byEntry;
        for (const auto& [entry, location] : index) {
            AssignmentList assignments;
            const auto gather = [&](const auto& source) {
                if (source.size() > 32 || assignments.size() + source.size() > 32) {
                    losses.insert("too-many-lyric-assignments-not-preserved");
                    return;
                }
                for (const auto& a : source) if (a) assignments.push_back(a);
            };
            gather(detailPool->getArray<details::LyricAssignVerse>(SCORE_PARTID, entry));
            gather(detailPool->getArray<details::LyricAssignChorus>(SCORE_PARTID, entry));
            gather(detailPool->getArray<details::LyricAssignSection>(SCORE_PARTID, entry));
            if (assignments.empty()) continue;
            if (!location.event || location.event->grace || location.event->pitches.empty()) {
                losses.insert("unsupported-lyric-anchor-not-preserved");
                continue;
            }
            for (const auto& a : assignments) if (a->lyricNumber) lines.emplace(Line{a->getLyricTextType(), a->lyricNumber}, 0);
            byEntry.emplace(entry, std::move(assignments));
        }
        int number = 0;
        for (auto& [identity, line] : lines) line = ++number;
        for (const auto& [entry, assignments] : byEntry) {
            const auto location = index.at(entry);
            auto& lyrics = location.event->lyrics;
            std::map<int, int> frequency;
            for (const auto& a : assignments) {
                if (a->lyricNumber) ++frequency[lines.at(Line{a->getLyricTextType(), a->lyricNumber})];
            }
            for (const auto& a : assignments) {
                if (!a->lyricNumber) {
                    losses.insert("invalid-lyric-assignment-not-preserved");
                    continue;
                }
                const int line = lines.at(Line{a->getLyricTextType(), a->lyricNumber});
                const auto block = a->getLyricText();
                if (line > 32 || frequency[line] != 1 || !block || !a->syllable || a->syllable > block->syllables.size()
                    || !block->syllables[a->syllable - 1]) {
                    losses.insert("invalid-lyric-assignment-not-preserved");
                    continue;
                }
                const auto& syllable = *block->syllables[a->syllable - 1];
                LyricMark mark{line, {}};
                if (syllable.syllable.size() <= 1024) {
                    for (const auto& run : syllable.calcElisionRuns()) {
                        auto text = run.text();
                        if (!validLyricRun(text)) { mark.runs.clear(); break; }
                        mark.runs.push_back({std::move(text), run.hasHyphenBefore, run.hasHyphenAfter});
                    }
                }
                if (mark.runs.empty() || mark.runs.size() > 16) {
                    losses.insert("invalid-lyric-text-not-preserved");
                    continue;
                }
                if (a->wext) {
                    EntryNumber end{};
                    // Only use a unique explicit Finale word-extension endpoint.
                    // Do not infer the final note from a horizontal engraving offset.
                    const auto shapeRefs = detailPool->getArray<details::SmartShapeEntryAssign>(SCORE_PARTID, entry);
                    if (shapeRefs.size() <= 32) {
                        bool matched = false;
                        for (const auto& ref : shapeRefs) if (ref) {
                            const auto shape = doc->getOthers()->get<others::SmartShape>(SCORE_PARTID, ref->shapeNum);
                            if (!shape || shape->hidden || shape->shapeType != others::SmartShape::ShapeType::WordExtension
                                || shape->startLyricType != a->getLyricTextType() || shape->startLyricNum != a->lyricNumber
                                || !shape->startTermSeg || !shape->startTermSeg->endPoint
                                || shape->startTermSeg->endPoint->entryNumber != entry
                                || !shape->endTermSeg || !shape->endTermSeg->endPoint) continue;
                            const auto& left = *shape->startTermSeg->endPoint;
                            const auto& right = *shape->endTermSeg->endPoint;
                            const auto target = index.find(right.entryNumber);
                            if (matched) { end = {}; break; }
                            matched = true;
                            if (target != index.end() && left.calcIsAssigned() && right.calcIsAssigned()
                                && left.calcStaff() == staff.id && right.calcStaff() == staff.id
                                && left.calcMeasure() == location.measure && right.calcMeasure() == target->second.measure) {
                                end = right.entryNumber;
                            }
                        }
                    }
                    if (end && end != entry && !syllable.hasHyphenAfter) pending.push_back({location, line, lyrics.size(), end});
                    else if (end != entry || syllable.hasHyphenAfter) losses.insert("unresolved-lyric-extension-not-preserved");
                } else if (syllable.strippedUnderscores) {
                    losses.insert("unresolved-lyric-extension-not-preserved");
                }
                lyrics.push_back(std::move(mark));
            }
        }
        for (const auto& span : pending) {
            const auto end = index.find(span.end);
            const auto& sequence = voiceEvents.at(span.anchor.voice);
            if (end == index.end() || !end->second.event || end->second.voice != span.anchor.voice
                || end->second.ordinal <= span.anchor.ordinal || end->second.ordinal - span.anchor.ordinal > 128) {
                losses.insert("unresolved-lyric-extension-not-preserved");
                continue;
            }
            bool valid = true;
            for (size_t i = span.anchor.ordinal + 1; i <= end->second.ordinal; ++i) {
                const auto [measure, event] = sequence[i];
                const auto [previousMeasure, previousEvent] = sequence[i - 1];
                if (measure > previousMeasure + 1 || (measure != previousMeasure && event->at != Fraction(0, 1))
                    || (measure == previousMeasure && event->at != previousEvent->at + previousEvent->duration)
                    || event->pitches.empty() || event->grace
                    || std::any_of(event->lyrics.begin(), event->lyrics.end(), [&](const auto& l) { return l.line == span.line; })) {
                    valid = false;
                    break;
                }
            }
            if (!valid) { losses.insert("unresolved-lyric-extension-not-preserved"); continue; }
            span.anchor.event->lyrics[span.mark].extension = LyricMark::Extension::Start;
            end->second.event->lyrics.push_back({span.line, {}, LyricMark::Extension::Stop});
        }
        for (auto& [entry, location] : index) if (location.event) {
            auto& lyrics = location.event->lyrics;
            std::sort(lyrics.begin(), lyrics.end(), [](const auto& a, const auto& b) { return a.line < b.line; });
        }
    }
}

void addWrittenSlurs(const DocumentPtr& doc, const std::vector<Meter>& meters, std::vector<Staff>& staffs, Losses& losses)
{
    using Position = std::pair<std::size_t, Fraction>;
    struct WrittenEntry { int staff; int voice; Position position; Event* event; };
    std::map<int, std::size_t> order;
    for (std::size_t i = 0; i < meters.size(); ++i) order.emplace(meters[i].id, i);

    std::map<EntryNumber, WrittenEntry> index;
    for (auto& staff : staffs) {
        for (auto& [measure, voices] : staff.measures) {
            for (auto& [voice, events] : voices) {
                for (auto& e : events) {
                    const auto [it, added] = index.emplace(e.sourceEntry, WrittenEntry{
                        staff.id, voice, {order.at(measure), e.at}, &e });
                    if (!added) it->second.event = nullptr; // No guessed occurrence for a repeated source ID.
                }
            }
        }
    }

    struct Span { int staff; Position first; Position last; Event* start; Event* end; CurveContourDirection placement; };
    std::vector<Span> spans;
    const auto shapes = doc->getOthers()->getArray<others::SmartShape>(SCORE_PARTID);
    check(shapes.size() <= 8192, "smart shape count limit exceeded");
    for (const auto& shape : shapes) {
        if (!shape || !shape->calcIsSlur() || shape->hidden) continue;
        using Type = others::SmartShape::ShapeType;
        // Only plain entry-based slurs: not dashed/contoured, beat-based, note-level,
        // or pseudo ties identified by ambiguous same-pitch geometry.
        if (!shape->entryBased || shape->startNoteId || shape->endNoteId
            || (shape->shapeType != Type::SlurAuto && shape->shapeType != Type::SlurUp && shape->shapeType != Type::SlurDown)
            || !shape->startTermSeg || !shape->endTermSeg || !shape->startTermSeg->endPoint || !shape->endTermSeg->endPoint) {
            losses.insert("unsupported-written-slur-not-preserved");
            continue;
        }
        try {
            const auto& left = *shape->startTermSeg->endPoint;
            const auto& right = *shape->endTermSeg->endPoint;
            const auto a = index.find(left.entryNumber);
            const auto b = index.find(right.entryNumber);
            if (!left.entryNumber || !right.entryNumber || a == index.end() || b == index.end()
                || !a->second.event || !b->second.event || !shape->calcIsValid()
                || !left.calcIsAssigned() || !right.calcIsAssigned()) {
                losses.insert("missing-written-slur-anchor");
                continue;
            }
            const auto& from = a->second;
            const auto& to = b->second;
            if (from.staff != to.staff || from.voice != to.voice || from.position >= to.position
                || from.staff != left.calcStaff() || to.staff != right.calcStaff()
                || meters[from.position.first].id != left.calcMeasure() || meters[to.position.first].id != right.calcMeasure()
                || from.event->pitches.empty() || to.event->pitches.empty() || from.event->grace || to.event->grace) {
                losses.insert("unsupported-written-slur-not-preserved");
                continue;
            }
            // Avoid reinterpreting a graphical tie surrogate, not just an
            // enharmonic spelling: compare actual semitones, never name strings.
            const auto semitones = [](const Pitch& pitch) {
                const auto step = std::string_view("CDEFGAB").find(pitch.step);
                constexpr int values[] = {0, 2, 4, 5, 7, 9, 11};
                return pitch.octave * 12 + values[step] + pitch.alter;
            };
            const auto sharedPitch = std::any_of(from.event->pitches.begin(), from.event->pitches.end(), [&](const Pitch& p) {
                return std::any_of(to.event->pitches.begin(), to.event->pitches.end(), [&](const Pitch& q) {
                    return semitones(p) == semitones(q);
                });
            });
            if (sharedPitch) {
                losses.insert("same-pitch-slur-or-graphical-tie-not-preserved");
                continue;
            }
            spans.push_back({from.staff, from.position, to.position, from.event, to.event,
                             shape->calcDefinitionContourDirection()});
        } catch (const std::exception&) {
            losses.insert("missing-written-slur-anchor");
        }
    }

    std::stable_sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) {
        return std::tie(a.staff, a.first, a.last) < std::tie(b.staff, b.first, b.last);
    });
    std::map<int, std::array<std::optional<Position>, 6>> occupied;
    for (const auto& span : spans) {
        auto& lanes = occupied[span.staff];
        const auto free = std::find_if(lanes.begin(), lanes.end(), [&](const auto& last) {
            return !last || *last < span.first;
        });
        if (free == lanes.end()) {
            losses.insert("overlapping-slur-limit-exceeded");
            continue;
        }
        *free = span.last;
        const int number = int(free - lanes.begin()) + 1;
        span.start->slurs.push_back({number, true, span.placement});
        span.end->slurs.push_back({number, false, CurveContourDirection::Unspecified});
    }
}

const char* accidentalName(int alter)
{
    switch (alter) {
    case -2: return "flat-flat";
    case -1: return "flat";
    case 0: return "natural";
    case 1: return "sharp";
    case 2: return "double-sharp";
    default: return nullptr;
    }
}

AccidentalDisplay accidentalDisplay(const Note& source, int alter, bool concertSpellingChanged, Losses& losses)
{
    if (!source.showAcci) {
        if (source.freezeAcci) losses.insert("explicitly-hidden-accidental-not-preserved");
        return AccidentalDisplay::Automatic;
    }
    if (!source.parenAcci && !source.freezeAcci) return AccidentalDisplay::Automatic;
    if (concertSpellingChanged || !accidentalName(alter)) {
        losses.insert("unsupported-written-accidental-display-not-preserved");
        return AccidentalDisplay::Automatic;
    }
    return source.parenAcci ? AccidentalDisplay::Parenthesized : AccidentalDisplay::Forced;
}

std::optional<Mark> supportedMark(const DocumentPtr& doc, const others::ArticulationDef::SelectedSymbol& symbol)
{
    if (symbol.isShape || !symbol.font || symbol.font->hidden) return {};
    const auto font = doc->getOthers()->get<others::FontDefinition>(SCORE_PARTID, symbol.font->fontId);
    if (!font) return {};
    // Deliberate document-only whitelist, so recognition does not probe system font data.
    // These are SMuFL families recognized by the pinned musxdom; legacy Maestro is not one.
    static const std::set<std::string_view> families{
        "bravura", "finaleash", "finalebroadway", "finaleengraver", "finalejazz", "finalemaestro",
        "gonville", "leland", "petaluma"
    };
    if (!families.contains(normalizeFontName(font->name))) return {};
    // SMuFL 1.4 normative code points:
    // https://www.w3.org/2021/03/smufl14/tables/articulation.html
    // https://www.w3.org/2021/03/smufl14/tables/holds-and-pauses.html
    switch (symbol.character) {
    case 0xE4A0: case 0xE4A1: return Mark::Accent;
    case 0xE4A2: case 0xE4A3: return Mark::Staccato;
    case 0xE4A4: case 0xE4A5: return Mark::Tenuto;
    case 0xE4A6: case 0xE4A7: return Mark::Staccatissimo;
    case 0xE4AC: case 0xE4AD: return Mark::Marcato;
    case 0xE4B2: case 0xE4B3: return Mark::DetachedLegato;
    case 0xE4C0: case 0xE4C1: return Mark::Fermata;
    case 0xE566: return Mark::Trill;
    default: return {};
    }
}

void addWrittenMarks(const DocumentPtr& doc, const Entry& entry, Event& event, Losses& losses)
{
    if (!entry.articDetail) return;
    const auto assignments = doc->getDetails()->getArray<details::ArticulationAssign>(SCORE_PARTID, event.sourceEntry);
    if (assignments.empty() || assignments.size() > 32) {
        losses.insert("invalid-articulation-assignment-not-preserved");
        return;
    }
    for (const auto& assignment : assignments) {
        if (!assignment || assignment->hide) continue;
        const auto definition = doc->getOthers()->get<others::ArticulationDef>(SCORE_PARTID, assignment->articDef);
        if (!definition || definition->copyMode != others::ArticulationDef::CopyMode::None) {
            losses.insert("unsupported-articulation-not-preserved");
            continue;
        }
        // Without authoritative placement, accept only when both possible
        // glyphs denote the same mark. Preserve explicit assignment placement.
        const auto above = supportedMark(doc, definition->calcSelectedSymbol(true));
        const auto below = supportedMark(doc, definition->calcSelectedSymbol(false));
        const auto mark = assignment->overridePlacement ? (assignment->aboveEntry ? above : below)
                                                        : (above == below ? above : std::nullopt);
        if (!mark || (!entry.isNote && *mark != Mark::Fermata)) {
            losses.insert("unsupported-articulation-not-preserved");
            continue;
        }
        const auto placement = !assignment->overridePlacement ? Placement::Automatic
                             : assignment->aboveEntry ? Placement::Above : Placement::Below;
        const WrittenMark written{ *mark, placement };
        if (std::find(event.marks.begin(), event.marks.end(), written) == event.marks.end()) {
            event.marks.push_back(written);
        }
        if (definition->playArtic) losses.insert("custom-articulation-playback-not-preserved");
    }
}

void writeMarks(std::ostream& out, const std::vector<WrittenMark>& marks)
{
    const auto isArticulation = [](const auto& item) { return item.mark != Mark::Fermata && item.mark != Mark::Trill; };
    if (std::any_of(marks.begin(), marks.end(), isArticulation)) {
        out << "<articulations>";
        for (const auto& item : marks) {
            if (!isArticulation(item)) continue;
            const char* tag = "";
            switch (item.mark) {
            case Mark::Accent: tag = "accent"; break;
            case Mark::Staccato: tag = "staccato"; break;
            case Mark::Tenuto: tag = "tenuto"; break;
            case Mark::Staccatissimo: tag = "staccatissimo"; break;
            case Mark::Marcato: tag = "strong-accent"; break;
            case Mark::DetachedLegato: tag = "detached-legato"; break;
            case Mark::Fermata: case Mark::Trill: continue;
            }
            out << '<' << tag;
            if (item.placement != Placement::Automatic) {
                out << (item.placement == Placement::Above ? " placement=\"above\"" : " placement=\"below\"");
                if (item.mark == Mark::Marcato) {
                    out << (item.placement == Placement::Above ? " type=\"up\"" : " type=\"down\"");
                }
            }
            out << "/>";
        }
        out << "</articulations>";
    }
    for (const auto& item : marks) {
        if (item.mark != Mark::Fermata) continue;
        out << "<fermata";
        if (item.placement != Placement::Automatic) {
            out << (item.placement == Placement::Above ? " type=\"upright\"" : " type=\"inverted\"");
        }
        out << ">normal</fermata>";
    }
    if (std::any_of(marks.begin(), marks.end(), [](const auto& item) { return item.mark == Mark::Trill; })) {
        out << "<ornaments>";
        for (const auto& item : marks) {
            if (item.mark != Mark::Trill) continue;
            out << "<trill-mark";
            if (item.placement != Placement::Automatic) {
                out << (item.placement == Placement::Above ? " placement=\"above\"" : " placement=\"below\"");
            }
            out << "/>";
        }
        out << "</ornaments>";
    }
}

std::vector<char> readInput()
{
    std::vector<char> raw;
    std::array<char, 8192> chunk{};
    while (std::cin) {
        std::cin.read(chunk.data(), chunk.size());
        const auto n = static_cast<std::size_t>(std::cin.gcount());
        check(n <= MaxContainer - raw.size(), "container size limit exceeded");
        raw.insert(raw.end(), chunk.begin(), chunk.begin() + n);
    }
    check(!std::cin.bad() && std::cin.eof(), "input read failed");
    return raw;
}

const char* noteType(int value)
{
    switch (value) {
    case 8192: return "breve";
    case 4096: return "whole";
    case 2048: return "half";
    case 1024: return "quarter";
    case 512: return "eighth";
    case 256: return "16th";
    case 128: return "32nd";
    case 64: return "64th";
    case 32: return "128th";
    case 16: return "256th";
    case 8: return "512th";
    case 4: return "1024th";
    default: return nullptr;
    }
}

void addDenominator(Tick& whole, Tick denominator)
{
    check(denominator > 0 && denominator <= 524288, "duration denominator out of range");
    whole = whole / std::gcd(whole, denominator) * denominator;
    check(whole <= 524288, "combined divisions limit exceeded");
}

Tick ticks(Tick whole, const Fraction& value)
{
    check(value.denominator() > 0 && whole % value.denominator() == 0, "unrepresentable duration");
    return value.numerator() * (whole / value.denominator());
}

std::vector<std::string_view> writtenBeams(const EntryInfoPtr& info)
{
    const auto previous = info.getPreviousInBeamGroup();
    const auto next = info.getNextInBeamGroup();
    if (!previous && !next) return {};
    const auto count = std::min(info.calcNumberOfBeams(), 8u);
    const auto start = info.calcLowestBeamStart();
    const auto end = info.calcLowestBeamEnd();
    const auto stub = info.calcLowestBeamStub();
    const auto& entry = info->getEntry();
    if (entry->isHidden || entry->crossStaff || count == 0) return {};
    std::vector<std::string_view> result;
    for (unsigned level = 1; level <= count; ++level) {
        if (stub && level >= stub) {
            result.push_back(info.calcBeamStubIsLeft() ? "backward hook" : "forward hook");
        } else if (start && level >= start) {
            result.push_back("begin");
        } else if (end && level >= end) {
            result.push_back("end");
        } else {
            result.push_back("continue");
        }
    }
    return result;
}

void writeNote(std::ostream& out, const Event& event, const Pitch* pitch, bool chord,
               int voice, Tick length, Tick whole, int staffNumber)
{
    out << "<note>";
    if (event.grace) {
        // https://www.w3.org/2021/06/musicxml40/musicxml-reference/elements/grace/
        out << (event.graceSlash ? "<grace slash=\"yes\"/>" : "<grace/>");
    }
    if (chord) {
        out << "<chord/>";
    }
    if (pitch) {
        out << "<pitch><step>" << pitch->step << "</step><alter>" << pitch->alter << "</alter><octave>"
            << pitch->octave << "</octave></pitch>";
    } else {
        out << "<rest/>";
    }
    if (!event.grace) {
        out << "<duration>" << length << "</duration>";
    }
    if (pitch && pitch->tieEnd) {
        out << "<tie type=\"stop\"/>";
    }
    if (pitch && pitch->tieStart) {
        out << "<tie type=\"start\"/>";
    }
    out << "<voice>" << voice << "</voice>";
    if (const char* type = noteType(event.type); type && event.dots >= 0 && event.dots <= 4) {
        out << "<type>" << type << "</type>";
        for (int i = 0; i < event.dots; ++i) {
            out << "<dot/>";
        }
    }
    // MusicXML 4.0: an accidental controls engraving, not the pitch/alter.
    // https://www.w3.org/2021/06/musicxml40/musicxml-reference/elements/accidental/
    if (pitch && pitch->display != AccidentalDisplay::Automatic) {
        out << "<accidental cautionary=\"yes\" parentheses=\""
            << (pitch->display == AccidentalDisplay::Parenthesized ? "yes" : "no") << "\">"
            << accidentalName(pitch->alter) << "</accidental>";
    }
    if (!event.grace && length > 0) {
        const auto symbolic = event.edu * (whole / 4096);
        if (symbolic != length) {
            check(symbolic > 0, "invalid symbolic duration");
            const auto common = std::gcd(symbolic, length);
            out << "<time-modification><actual-notes>" << symbolic / common << "</actual-notes><normal-notes>"
                << length / common << "</normal-notes></time-modification>";
        }
    }
    if (staffNumber) out << "<staff>" << staffNumber << "</staff>";
    if (!chord) {
        for (std::size_t level = 0; level < event.beams.size(); ++level) {
            out << "<beam number=\"" << level + 1 << "\">" << event.beams[level] << "</beam>";
        }
    }
    const bool writeSlurs = pitch && !chord && !event.slurs.empty();
    const bool writeArticulations = !chord && !event.marks.empty();
    if ((pitch && (pitch->tieStart || pitch->tieEnd || writeSlurs)) || writeArticulations) {
        out << "<notations>";
        if (pitch && pitch->tieEnd) {
            out << "<tied type=\"stop\"/>";
        }
        if (pitch && pitch->tieStart) {
            out << "<tied type=\"start\"/>";
        }
        if (writeSlurs) {
            for (const auto& mark : event.slurs) {
                out << "<slur type=\"" << (mark.start ? "start" : "stop") << "\" number=\"" << mark.number << "\"";
                if (mark.start && mark.placement == CurveContourDirection::Up) out << " placement=\"above\"";
                if (mark.start && mark.placement == CurveContourDirection::Down) out << " placement=\"below\"";
                out << "/>";
            }
        }
        if (writeArticulations) writeMarks(out, event.marks);
        out << "</notations>";
    }
    if (pitch && !chord) {
        for (const auto& lyric : event.lyrics) {
            out << "<lyric number=\"" << lyric.line << "\">";
            bool first = true;
            for (const auto& run : lyric.runs) {
                if (!first) out << "<elision/>";
                first = false;
                const auto syllabic = run.hyphenBefore ? (run.hyphenAfter ? "middle" : "end")
                                                       : (run.hyphenAfter ? "begin" : "single");
                out << "<syllabic>" << syllabic << "</syllabic><text>";
                xmlText(out, run.text);
                out << "</text>";
            }
            if (lyric.extension == LyricMark::Extension::Start) out << R"(<extend type="start"/>)";
            if (lyric.extension == LyricMark::Extension::Stop) out << R"(<extend type="stop"/>)";
            out << "</lyric>";
        }
    }
    out << "</note>\n";
}


struct LineEnd {
    Tick offset;
    int octaves; // signed sounding-pitch difference; zero for a hairpin
    const char* type;
    int size;
};
using LineMap = std::map<std::pair<int, int>, std::vector<LineEnd>>;

LineMap addWrittenLines(const DocumentPtr& doc, const std::vector<Meter>& meters,
                        std::vector<Staff>& staffs, Tick whole, Losses& losses)
{
    using Type = others::SmartShape::ShapeType;
    using Position = std::pair<int, Tick>;
    struct Span { Position first; Position last; int octaves; const char* kind; };
    std::map<int, Tick> bars;
    for (const auto& m : meters) bars.emplace(m.id, ticks(whole, Fraction(m.beats, m.unit)));
    std::map<int, Staff*> byId;
    for (auto& staff : staffs) byId.emplace(staff.id, &staff);
    std::map<std::pair<int, bool>, std::vector<Span>> groups;
    for (const auto& shape : doc->getOthers()->getArray<others::SmartShape>(SCORE_PARTID)) {
        if (!shape || shape->hidden) continue;
        int octave = 0;
        const char* wedge = nullptr;
        switch (shape->shapeType) {
        case Type::OctaveUp: octave = 1; break;
        case Type::OctaveDown: octave = -1; break;
        case Type::TwoOctaveUp: octave = 2; break;
        case Type::TwoOctaveDown: octave = -2; break;
        case Type::Crescendo: wedge = "crescendo"; break;
        case Type::Decrescendo: wedge = "diminuendo"; break;
        default: continue;
        }
        try {
            check(shape->startTermSeg && shape->endTermSeg && shape->startTermSeg->endPoint
                  && shape->endTermSeg->endPoint && !shape->startNoteId && !shape->endNoteId
                  && shape->calcIsValid(), "unresolved line");
            const auto& a = *shape->startTermSeg->endPoint;
            const auto& b = *shape->endTermSeg->endPoint;
            const int staff = a.calcStaff();
            check(byId.count(staff) && b.calcStaff() == staff && a.calcIsAssigned() && b.calcIsAssigned(), "unresolved line anchor");
            const auto locate = [&](const auto& endpoint) {
                const int measure = endpoint.calcMeasure();
                const auto at = ticks(whole, endpoint.calcGlobalPosition());
                check(at >= 0 && at <= bars.at(measure), "line outside measure");
                return Position{measure, at};
            };
            const auto start = locate(a);
            auto stop = locate(b);
            if (octave) {
                // In Finale's inclusive MusicRange a pitched entry on the
                // terminal beat is still affected. Stop the MusicXML shift
                // after that attack, never after the next attack in any voice.
                const auto& measures = byId.at(staff)->measures;
                if (const auto row = measures.find(stop.first); row != measures.end()) {
                    auto after = bars.at(stop.first);
                    bool terminalPitch = false;
                    for (const auto& [voice, events] : row->second) {
                        for (const auto& event : events) {
                            const auto at = ticks(whole, event.at);
                            if (at == stop.second && !event.pitches.empty() && !event.grace) {
                                terminalPitch = true;
                                after = std::min(after, at + ticks(whole, event.duration));
                            } else if (at > stop.second) {
                                after = std::min(after, at);
                            }
                        }
                    }
                    if (terminalPitch) stop.second = after;
                }
            }
            check(start < stop, "empty line");
            groups[{staff, octave != 0}].push_back({start, stop, octave,
                octave ? (octave > 0 ? "down" : "up") : wedge});
        } catch (const std::exception&) {
            losses.insert(octave ? "unresolved-octave-line-not-preserved" : "unresolved-hairpin-not-preserved");
        }
    }

    LineMap result;
    for (auto& [key, spans] : groups) {
        const auto [staffId, ottava] = key;
        std::stable_sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.first < b.first; });
        if (std::adjacent_find(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.last > b.first; }) != spans.end()) {
            losses.insert(ottava ? "overlapping-octave-lines-not-preserved" : "overlapping-hairpins-not-preserved");
            continue;
        }
        auto& measures = byId.at(staffId)->measures;
        for (const auto& span : spans) {
            if (ottava) {
                // Source pitches here do not include the audible octave line.
                // MusicXML stores sounding pitch; octave-shift restores the written octave.
                std::vector<Pitch*> affected;
                bool valid = true;
                for (auto m = measures.lower_bound(span.first.first); m != measures.end() && m->first <= span.last.first; ++m) {
                    for (auto& [voice, events] : m->second) {
                        for (auto& event : events) {
                            const Position at{m->first, ticks(whole, event.at)};
                            if (at < span.first || at >= span.last) continue;
                            for (auto& pitch : event.pitches) {
                                valid &= (pitch.octave + span.octaves >= 0 && pitch.octave + span.octaves <= 9);
                                affected.push_back(&pitch);
                            }
                        }
                    }
                }
                if (!valid) {
                    losses.insert("octave-line-pitch-outside-musicxml-range");
                    continue;
                }
                for (auto* pitch : affected) pitch->octave += span.octaves;
            }
            const int size = ottava ? 1 + 7 * std::abs(span.octaves) : 0;
            result[{staffId, span.first.first}].push_back({span.first.second, span.octaves, span.kind, size});
            result[{staffId, span.last.first}].push_back({span.last.second, span.octaves, "stop", size});
        }
    }
    for (auto& [key, endpoints] : result) {
        std::stable_sort(endpoints.begin(), endpoints.end(), [](const LineEnd& a, const LineEnd& b) {
            if (a.offset != b.offset) return a.offset < b.offset;
            return std::string_view(a.type) == "stop" && std::string_view(b.type) != "stop";
        });
    }
    return result;
}

void writeLineEnd(std::ostream& out, const LineEnd& end, int staffNumber)
{
    const bool octave = end.octaves != 0;
    out << "<direction placement=\"" << (end.octaves > 0 ? "above" : "below") << "\"><direction-type><"
        << (octave ? "octave-shift" : "wedge") << " type=\"" << end.type << '"';
    if (octave) out << " size=\"" << end.size << '"';
    out << " number=\"" << (staffNumber ? staffNumber : 1) << "\"/></direction-type>";
    if (staffNumber) out << "<staff>" << staffNumber << "</staff>";
    out << "</direction>\n";
}

// An expression is a measure assignment, not a note. Put directions at
// the measure start with a MusicXML offset; this leaves voice cursors alone.
struct WrittenDirection {
    Tick offset;
    std::string words;
    std::string_view dynamic;
    // Tempo is quarter BPM multiplied by 1024 (Finale EDUs per quarter).
    int quarterBpm1024 = 0;
    int velocity = 0;
    int metronomeBpm = 0;
    int metronomeUnit = 0;
    bool rehearsal = false;
};
using DirectionMap = std::map<std::pair<int, int>, std::vector<WrittenDirection>>;

std::string_view recognizedDynamic(std::string_view plain, std::string_view raw, const DocumentPtr& doc)
{
    constexpr std::string_view values[] = { "pppppp", "ppppp", "pppp", "ppp", "pp", "p", "mp", "mf",
                                            "f", "ff", "fff", "ffff", "fffff", "ffffff", "sf", "sfz", "sffz",
                                            "fp", "sfp", "sfpp", "rf", "rfz", "fz", "pf", "n" };
    const auto found = std::find(std::begin(values), std::end(values), plain);
    if (found != std::end(values)) return *found;
    // Scope PUA codepoints to the explicit, known SMuFL font in this file.
    // These are semantic standard identifiers, not data drawn from a font:
    // https://www.w3.org/2021/03/smufl14/tables/dynamics.html
    if (!raw.starts_with("^fontMus(Font0,0)") || raw.find("^font", 1) != std::string_view::npos) return {};
    const auto font = doc->getOthers()->get<others::FontDefinition>(SCORE_PARTID, 0);
    if (!font || font->name != "Finale Maestro") return {};
    constexpr std::string_view glyphs[] = {
        "p", "", "f", "", "", "", "n", "pppppp", "ppppp", "pppp", "ppp", "pp", "mp", "mf", "pf", "ff",
        "fff", "ffff", "fffff", "ffffff", "fp", "fz", "sf", "sfp", "sfpp", "sfz", "", "sffz", "rf", "rfz"
    };
    if (plain.size() == 3 && plain.substr(0, 2) == "\xee\x94") {
        const auto code = static_cast<unsigned char>(plain[2]);
        if (code >= 0xa0 && code - 0xa0 < std::size(glyphs)) return glyphs[code - 0xa0];
    }

    return {};
}

std::pair<int, int> recognizedMetronome(std::string_view plain, std::string_view raw, const DocumentPtr& doc)
{
    // Match an unambiguous single SMuFL note followed by "= <integer>".
    // Finale's MusicXML import uses the text companion font for this glyph.
    // Accept only an explicit known font run naming the actual note.
    if (plain.size() < 5 || plain.substr(0, 2) != "\xee\xb2") return {};
    const auto glyph = raw.find(plain.substr(0, 3));
    if (glyph == std::string_view::npos || raw.find("^font", 1) < glyph) return {};
    if (!raw.starts_with("^fontTxt(Finale Maestro Text,8192)")) {
        const auto font = doc->getOthers()->get<others::FontDefinition>(SCORE_PARTID, 0);
        if (!raw.starts_with("^fontMus(Font0,0)") || !font || font->name != "Finale Maestro") return {};
    }
    int unit = 0;
    switch (static_cast<unsigned char>(plain[2])) {
    case 0xa2: unit = 1; break;
    case 0xa3: case 0xa4: unit = 2; break;
    case 0xa5: case 0xa6: unit = 4; break;
    case 0xa7: case 0xa8: unit = 8; break;
    case 0xa9: case 0xaa: unit = 16; break;
    default: return {};
    }
    plain.remove_prefix(3);
    const auto trim = [&]() {
        const auto first = plain.find_first_not_of(" \t");
        plain.remove_prefix(first == std::string_view::npos ? plain.size() : first);
    };
    trim();
    if (plain.empty() || plain.front() != '=') return {};
    plain.remove_prefix(1);
    trim();
    int bpm = 0;
    const auto [end, error] = std::from_chars(plain.data(), plain.data() + plain.size(), bpm);
    return error == std::errc{} && end == plain.data() + plain.size() && bpm >= 1 && bpm <= 1000
           ? std::pair{unit, bpm} : std::pair{0, 0};
}

DirectionMap writtenDirections(const DocumentPtr& doc, const std::vector<Meter>& meters,
                               const std::vector<Staff>& staffs, Tick whole, Losses& losses)
{
    using Category = others::MarkingCategory::CategoryType;
    using Assignment = others::MeasureExprAssign;
    using Playback = others::PlaybackType;
    DirectionMap result;
    std::map<std::pair<int, Tick>, WrittenDirection> tempos;
    std::set<std::pair<int, Tick>> ambiguousTempo;
    std::size_t count = 0;
    for (const auto& meter : meters) {
        const auto bar = ticks(whole, Fraction(meter.beats, meter.unit));
        for (const auto& assignment : doc->getOthers()->getArray<Assignment>(SCORE_PARTID, Cmper(meter.id))) {
            if (++count > 8192) {
                losses.insert("expression-assignment-limit");
                return {};
            }
            if (!assignment || assignment->hidden || !assignment->calcIsAssignedInRequestedPart()) continue;
            const auto expr = assignment->getTextExpression();
            const auto category = assignment->getMarkingCategory();
            const auto block = expr ? expr->getTextBlock() : nullptr;
            const auto raw = block && block->textType == others::TextBlock::TextType::Expression
                                ? doc->getTexts()->get<texts::ExpressionText>(block->textId) : nullptr;
            if (!expr || !category || !raw || raw->text.size() > 1024 || assignment->eduPosition < 0
                || assignment->layer != 0 || assignment->voice2 || assignment->graceNoteIndex != 0) {
                losses.insert("unsupported-expression-assignment-not-preserved");
                continue;
            }
            const auto offset = ticks(whole, Fraction(assignment->eduPosition, 4096));
            const auto staff = assignment->calcAssignedStaffId(false);
            if (offset >= bar || std::none_of(staffs.begin(), staffs.end(), [staff](const Staff& s) { return s.id == staff; })) {
                losses.insert("unresolved-expression-position-not-preserved");
                continue;
            }
            auto plain = musx::util::EnigmaString::trimTags(raw->text);
            const auto first = plain.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) continue;
            plain = plain.substr(first, plain.find_last_not_of(" \t\r\n") - first + 1);
            WrittenDirection direction{offset, {}, {}, 0, 0};
            const auto type = category->categoryType;
            if (type == Category::Dynamics) {
                direction.dynamic = recognizedDynamic(plain, raw->text, doc);
                if (direction.dynamic.empty()) {
                    losses.insert("unknown-dynamic-symbol-not-preserved");
                    continue;
                }
                if (expr->playbackType == Playback::KeyVelocity && expr->value > 0 && expr->value <= 127)
                    direction.velocity = expr->value;
                if (expr->playbackType != Playback::None && (!direction.velocity || expr->playPass != 0)) {
                    direction.velocity = 0;
                    losses.insert("custom-expression-playback-not-preserved");
                }
            } else if (const auto [unit, bpm] = recognizedMetronome(plain, raw->text, doc);
                       type == Category::TempoMarks && unit && expr->playPass == 0
                       && (expr->playbackType == Playback::None || expr->playbackType == Playback::Tempo)) {
                direction.metronomeUnit = unit;
                direction.metronomeBpm = bpm;
                direction.quarterBpm1024 = bpm * (4096 / unit);
                if (expr->playbackType == Playback::Tempo && expr->value > 0 && expr->value <= 1000
                    && expr->useAuxData && expr->auxData1 > 0 && expr->auxData1 <= 4096) {
                    direction.quarterBpm1024 = expr->value * expr->auxData1;
                }
                const auto key = std::pair{meter.id, offset};
                const auto [it, inserted] = tempos.emplace(key, direction);
                if (!inserted && (it->second.quarterBpm1024 != direction.quarterBpm1024
                                  || it->second.metronomeBpm != bpm || it->second.metronomeUnit != unit)) {
                    ambiguousTempo.insert(key);
                }
                continue;
            } else if (type == Category::TempoMarks || type == Category::ExpressiveText || type == Category::TechniqueText
                       || type == Category::RehearsalMarks) {
                // Initial plain-text slice excludes glyph runs, inserts, layout
                // commands in the output, and non-ASCII until independently tested.
                if (!std::all_of(plain.begin(), plain.end(), [](unsigned char ch) { return ch >= 32 && ch <= 126; })
                    || plain.find('^') != std::string::npos || raw->text.find("^fontMus") != std::string::npos) {
                    losses.insert("non-plain-expression-text-not-preserved");
                    continue;
                }
                direction.words = std::move(plain);
                direction.rehearsal = type == Category::RehearsalMarks;
                if (type == Category::TempoMarks && expr->playbackType == Playback::Tempo && expr->playPass == 0
                    && expr->useAuxData && expr->value > 0 && expr->value <= 1000
                    && (expr->auxData1 == 256 || expr->auxData1 == 384 || expr->auxData1 == 512
                        || expr->auxData1 == 768 || expr->auxData1 == 1024 || expr->auxData1 == 1536
                        || expr->auxData1 == 2048 || expr->auxData1 == 3072)) {
                    direction.quarterBpm1024 = expr->value * expr->auxData1;
                    const auto key = std::pair{meter.id, offset};
                    const auto [it, inserted] = tempos.emplace(key, direction);
                    if (!inserted && (it->second.quarterBpm1024 != direction.quarterBpm1024
                                      || it->second.words != direction.words)) ambiguousTempo.insert(key);
                    continue;
                }
                if (expr->playbackType != Playback::None) losses.insert("custom-expression-playback-not-preserved");
            } else {
                losses.insert("unsupported-expression-category-not-preserved");
                continue;
            }
            result[{staff, meter.id}].push_back(std::move(direction));
        }
    }
    for (auto& [key, direction] : tempos) {
        if (ambiguousTempo.count(key)) {
            losses.insert("conflicting-global-tempo-not-preserved");
        } else {
            result[{staffs.front().id, key.first}].push_back(std::move(direction));
        }
    }
    return result;
}

void writeDirection(std::ostream& out, const WrittenDirection& direction, int staffNumber)
{
    const bool isDynamic = !direction.dynamic.empty();
    out << "<direction placement=\"" << (isDynamic ? "below" : "above") << "\"><direction-type>";
    if (isDynamic) {
        out << "<dynamics><" << direction.dynamic << "/></dynamics>";
    } else if (direction.metronomeUnit) {
        const auto* unit = noteType(4096 / direction.metronomeUnit);
        out << "<metronome><beat-unit>" << unit << "</beat-unit><per-minute>"
            << direction.metronomeBpm << "</per-minute></metronome>";
    } else {
        out << (direction.rehearsal ? "<rehearsal>" : "<words>");
        xmlText(out, direction.words);
        out << (direction.rehearsal ? "</rehearsal>" : "</words>");
    }
    out << "</direction-type>";
    if (direction.offset) out << "<offset sound=\"yes\">" << direction.offset << "</offset>";
    if (staffNumber) out << "<staff>" << staffNumber << "</staff>";
    if (direction.quarterBpm1024) out << "<sound tempo=\"" << direction.quarterBpm1024 / 1024.0 << "\"/>";
    if (direction.velocity) out << "<sound dynamics=\"" << direction.velocity * (100.0 / 90.0) << "\"/>";
    out << "</direction>\n";
}


// SCORE layout only: exact stored measure boundaries, not page geometry.
enum class SourceBreak { System, Page };

std::map<int, SourceBreak> writtenSourceBreaks(const DocumentPtr& doc, const std::vector<Meter>& meters,
                                              Losses& losses)
{
    std::map<int, SourceBreak> result;
    const auto sourceSystems = doc->getOthers()->getArray<others::StaffSystem>(SCORE_PARTID);
    if (sourceSystems.empty()) return result;
    const auto invalidSystems = [&]() {
        losses.insert("unresolved-score-system-breaks-not-preserved");
        return std::map<int, SourceBreak>{};
    };
    if (sourceSystems.size() > meters.size()) return invalidSystems();
    struct Boundary { int first; int end; };
    std::map<int, Boundary> systems;
    std::set<int> measureIds;
    for (const auto& m : meters) measureIds.insert(m.id);
    for (const auto& system : sourceSystems) {
        if (!system || system->getCmper() <= 0 || !measureIds.count(system->startMeas)
            || system->endMeas <= system->startMeas
            || !systems.emplace(system->getCmper(), Boundary{system->startMeas, system->endMeas}).second) {
            return invalidSystems();
        }
    }
    // The entire chain must cover the present score exactly before mapping
    // individual system edges. Do not repair corrupt system or page records.
    if (systems.begin()->second.first != meters.front().id || systems.rbegin()->second.end != meters.back().id + 1)
        return invalidSystems();
    int expected = meters.front().id;
    for (const auto& [id, boundary] : systems) {
        if (boundary.first != expected) return invalidSystems();
        expected = boundary.end;
        if (boundary.first == meters.front().id) continue;
        if (doc->getOthers()->get<others::SplitMeasure>(SCORE_PARTID, Cmper(boundary.first))) {
            losses.insert("split-measure-layout-break-not-preserved");
        } else {
            result.emplace(boundary.first, SourceBreak::System);
        }
    }

    const auto sourcePages = doc->getOthers()->getArray<others::Page>(SCORE_PARTID);
    std::map<int, int> pages;
    bool validPages = sourcePages.size() <= systems.size();
    for (const auto& page : sourcePages) {
        if (!page || page->getCmper() <= 0 || page->isBlank() || !systems.count(page->firstSystemId)
            || !pages.emplace(page->getCmper(), page->firstSystemId).second) {
            validPages = false;
            break;
        }
    }
    if (validPages && !pages.empty()) {
        int precedingSystem = 0;
        int previousPage = 0;
        for (const auto& [id, system] : pages) {
            if (id != previousPage + 1 || (previousPage == 0 && system != systems.begin()->first)
                || system <= precedingSystem) {
                validPages = false;
                break;
            }
            previousPage = id;
            precedingSystem = system;
        }
    }
    if (!validPages) {
        // Blank pages have no score anchor, so retain safe system breaks
        // while declining potentially misleading page numbering/breaks.
        losses.insert("unresolved-score-page-breaks-not-preserved");
        return result;
    }
    for (const auto& [id, system] : pages) {
        const auto it = result.find(systems.at(system).first);
        if (it != result.end()) it->second = SourceBreak::Page;
    }
    return result;
}


struct PageGeometry {
    double millimetersPerFortyTenths;
    int width, height, left, right, top, bottom;
};

std::optional<PageGeometry> writtenPageGeometry(const DocumentPtr& doc)
{
    const auto pages = doc->getOthers()->getArray<others::Page>(SCORE_PARTID);
    if (pages.empty() || !pages.front() || pages.front()->getCmper() != 1 || pages.front()->isBlank()) return {};
    const auto& page = pages.front();
    const auto system = doc->getOthers()->get<others::StaffSystem>(SCORE_PARTID, page->firstSystemId);
    if (!system) return {};
    const double scale = page->calcPageScaling().toDouble() * system->calcSystemScaling().toDouble();
    if (!std::isfinite(scale) || scale < 0.25 || scale > 4 || page->width < 700 || page->height < 700
        || page->width > 16000 || page->height > 16000) return {};
    for (const auto& other : pages) {
        if (!other || other->width != page->width || other->height != page->height
            || other->percent != page->percent || other->margLeft != page->margLeft
            || other->margRight != page->margRight || other->margTop != page->margTop
            || other->margBottom != page->margBottom) return {};
    }
    const double staffSpace = EVPU_PER_SPACE * scale;
    const auto tenths = [&](double value) { return static_cast<int>(std::lround(std::abs(value) * 10 / staffSpace)); };
    PageGeometry geometry{ staffSpace * 4 * (25.4 / 288), tenths(page->width), tenths(page->height),
                           tenths(page->margLeft), tenths(page->margRight),
                           tenths(page->margTop), tenths(page->margBottom) };
    if (geometry.width - geometry.left - geometry.right < 100
        || geometry.height - geometry.top - geometry.bottom < 100
        || geometry.top >= geometry.height / 3) return {};
    return geometry;
}

std::optional<Transpose> stableStaffTranspose(const DocumentPtr& doc, const MusxInstance<others::Staff>& staff)
{
    const auto [interval, alteration] = staff->calcTranspositionInterval();
    if ((interval == 0 && alteration == 0) || interval < -14 || interval > 14
        || alteration < -4 || alteration > 4 || !staff->transposition || !staff->transposition->keysig
        || staff->notationStyle != others::Staff::NotationStyle::Standard
        || staff->percussionMapId.value_or(0) != 0 || staff->calcNumberOfStafflines() != 5
        || !doc->getOthers()->getArray<others::StaffStyleAssign>(SCORE_PARTID, staff->getCmper()).empty()) {
        return {};
    }
    // Finale's interval is concert-to-written; MusicXML stores the reverse.
    return Transpose{ -interval, -music_theory::calc12EdoHalfstepsInInterval(interval, alteration) };
}

std::optional<int> standardStaffProgram(const DocumentPtr& doc, const MusxInstance<others::Staff>& staff)
{
    const auto playback = doc->getOthers()->get<others::StaffPlayData>(SCORE_PARTID, staff->getCmper());
    if (!playback) return {};
    std::optional<Cmper> routeId;
    for (const auto& layer : playback->layers) {
        if (!layer) continue;
        if (!layer->play || layer->solo || layer->playbackRouteIndex < 0 || layer->playbackRouteIndex > 65534) return {};
        const auto id = layer->getPlaybackRouteId();
        if (routeId && *routeId != id) return {};
        routeId = id;
    }
    const auto route = routeId ? doc->getOthers()->get<others::PlaybackRoute>(SCORE_PARTID, *routeId) : nullptr;
    if (!route || (route->patchType != "" && route->patchType != "C0_C32_PC")
        || route->patch < 0 || route->patch > 127
        || route->percussionMapId || !route->soundUuid.empty()
        || route->midiBankSelectLeastSignificantByte || route->midiBankSelectMostSignificantByte) return {};
    return route->patch + 1;
}

std::optional<StandardSound> mappedStandardSound(const DocumentPtr& doc, const MusxInstance<others::Staff>& staff,
                                                 Transpose transpose)
{
    // Use the documented instrument identity, never an edited staff label.
    // In Finale's own MusicXML imports the UUID may be "Blank Staff"; in
    // that case require a single standard MIDI route AND the written interval.
    auto id = staff->instUuid;
    for (char& ch : id) {
        if (ch >= 'A' && ch <= 'F') ch = char(ch - 'A' + 'a');
    }
    const bool noIdentity = id.empty() || id == uuid::BlankStaff || id == uuid::BlankStaff2 || id == uuid::Unknown;
    const auto program = standardStaffProgram(doc, staff);
    const bool hasPlaybackRoute = bool(doc->getOthers()->get<others::StaffPlayData>(SCORE_PARTID, staff->getCmper()));
    const auto matches = [&](bool uuidMatch, int expectedProgram, int diatonic, int chromatic) {
        return transpose.diatonic == diatonic && transpose.chromatic == chromatic
               && ((uuidMatch && (!hasPlaybackRoute || program == expectedProgram))
                   || (noIdentity && program == expectedProgram));
    };
    if (matches(id == uuid::ClarinetBFlat, 72, -1, -2)) {
        return StandardSound{ "Clarinet in Bb", "wind.reed.clarinet.bflat", 72 };
    }
    if (matches(id == uuid::HornF || id == uuid::HornF_WWQuintet, 61, -4, -7)) {
        return StandardSound{ "Horn in F", "brass.french-horn", 61 };
    }
    return {};
}

template<typename NoteProperties>
bool matchesTranspose(const NoteProperties& written, const NoteProperties& concert, Transpose transpose)
{
    const auto writtenStep = int(written.noteName);
    const auto concertStep = int(concert.noteName);
    if (writtenStep < 0 || writtenStep > 6 || written.octave < 0 || written.octave > 9) return false;
    const auto halfSteps = [](int step, int alter, int octave) {
        return 12 * octave + music_theory::calc12EdoHalfstepsInInterval(step, alter);
    };
    return 7 * (concert.octave - written.octave) + concertStep - writtenStep == transpose.diatonic
           && halfSteps(concertStep, concert.alteration, concert.octave)
                  - halfSteps(writtenStep, written.alteration, written.octave) == transpose.chromatic;
}

std::string convert(std::vector<char>& xml)
{
    const auto doc = musx::factory::DocumentFactory::create<musx::xml::pugi::Document>(xml);
    check(bool(doc), "invalid score data");
    const auto staves = doc->getScrollViewStaves(SCORE_PARTID);
    const auto measures = doc->getOthers()->getArray<others::Measure>(SCORE_PARTID);
    check(!staves.empty() && staves.size() <= 64 && !measures.empty() && measures.size() <= 4096
          && staves.size() * measures.size() <= 16000, "unsupported score extent");
    std::vector<Meter> meters;
    for (const auto& m : measures) {
        meters.push_back(basicMeter(m, doc));
    }

    std::vector<Staff> staffs;
    Losses losses{ "structural-import-layout-symbols-and-linked-parts-not-preserved" };
    std::map<int, WrittenBarlines> barlines;
    const auto barlineOptions = doc->getOptions()->get<options::BarlineOptions>();
    for (const auto& m : measures) {
        const bool drawFinal = m == measures.back() && barlineOptions && barlineOptions->drawFinalBarlineOnLastMeas;
        barlines.emplace(m->getCmper(), convertBarlines(doc, m, drawFinal, losses));
    }
    addConventionalEndings(doc, measures, barlines, losses);
    Tick whole = 4096;
    const auto graceOptions = doc->getOptions()->get<options::GraceNoteOptions>();
    std::size_t entries = 0, notes = 0;
    for (const auto& view : staves) {
        const auto s = view->getStaffInstance();
        check(bool(s), "invalid staff");
        Staff staff{};
        staff.id = s->getCmper();
        staff.hasExplicitName = s->fullNameTextId != 0;
        staff.hasExplicitAbbreviation = s->abbrvNameTextId != 0;
        staff.showName = s->calcShowName();
        staff.hasSourceTransposition = s->calcTranspositionInterval() != std::pair{0, 0};
        staff.transpose = stableStaffTranspose(doc, s);
        if (staff.transpose) staff.standardSound = mappedStandardSound(doc, s, *staff.transpose);
        try {
            staff.name = checkedStaffLabel(s->getFullName(), losses);
            staff.abbreviation = checkedStaffLabel(s->getAbbreviatedName(), losses);
        } catch (const std::exception&) {
            losses.insert("invalid-staff-label-not-preserved");
        }
        for (const auto& m : meters) {
            const auto measureId = static_cast<MeasCmper>(m.id);
            const auto current = others::StaffComposite::createCurrent(doc, SCORE_PARTID, s->getCmper(), measureId, 0);
            if (current && current->calcTranspositionInterval() != std::pair{0, 0}) {
                staff.hasSourceTransposition = true;
            }
            if (!current || (staff.transpose && current->calcTranspositionInterval() != s->calcTranspositionInterval())) {
                staff.transpose.reset();
            }
            if (current && (current->notationStyle != others::Staff::NotationStyle::Standard
                            || current->percussionMapId.value_or(0) != 0)) {
                losses.insert("special-staff-notation-not-preserved");
            }
            const auto sourceMeasure = doc->getOthers()->get<others::Measure>(SCORE_PARTID, measureId);
            check(bool(sourceMeasure), "missing source measure");
            const auto time = sourceMeasure->createTimeSignature();
            const auto staffTime = sourceMeasure->createTimeSignature(s->getCmper());
            check(time && staffTime && staffTime->components == time->components,
                  "independent staff meter not supported");
            try {
                const auto display = sourceMeasure->createDisplayTimeSignature(s->getCmper());
                if (!display || display->components != staffTime->components) {
                    losses.insert("display-only-meter-not-preserved");
                }
            } catch (const std::exception&) {
                losses.insert("display-only-meter-not-preserved");
            }
            auto& attributes = staff.attributes[m.id];
            const auto key = sourceMeasure ? sourceMeasure->createKeySignature(s->getCmper()) : MusxInstance<KeySignature>{};
            attributes.key = basicKey(key, losses);
            attributes.clef = basicClef(doc, current, s->calcClefIndexAt(measureId, 0, false), losses);
            if (staff.transpose) {
                try {
                    attributes.writtenKey = basicKey(key, staff.writtenPitchLosses, KeySignature::KeyContext::Written);
                    attributes.writtenClef = basicClef(doc, current, s->calcClefIndexAt(measureId, 0, true), staff.writtenPitchLosses);
                } catch (const std::exception&) {
                    staff.transpose.reset();
                }
                if (!attributes.writtenKey || !attributes.writtenClef) staff.transpose.reset();
            }
            s->iterateClefChangesAtMeasure(measureId, false, [&](const others::Staff::ClefChange& change) {
                if (change.position.numerator() > 0) {
                    losses.insert("mid-measure-clef-change-not-preserved");
                    return false;
                }
                return true;
            });
            if (auto hold = details::GFrameHoldContext(doc, SCORE_PARTID, s->getCmper(), static_cast<Cmper>(m.id))) {
                for (LayerIndex layer = 0; layer < MAX_LAYERS; ++layer) {
                    const auto frame = hold.createEntryFrame(layer);
                    if (!frame) {
                        continue;
                    }
                    for (int voice = 1; voice <= 2; ++voice) {
                        for (auto it = frame->getFirstInterpretedIterator(voice); it; it = it.getNext()) {
                            const auto info = it.getEntryInfo();
                            const auto e = info->getEntry();
                            check(++entries <= 10000, "entry count limit exceeded");
                            auto [type, dots] = e->calcDurationInfo();
                            const auto at = info->elapsedDuration;
                            const auto duration = info->actualDuration;
                            check(at.numerator() >= 0 && (e->graceNote ? duration.numerator() == 0 : duration.numerator() > 0),
                                  "invalid elapsed time or duration");
                            addDenominator(whole, at.denominator());
                            addDenominator(whole, duration.denominator());
                            Event event{ e->getEntryNumber(), at, duration, int(type), int(dots), e->duration, e->graceNote, {}, {}, {}, {} };
                            if (e->isNote) {
                                const auto entryStaff = info.createCurrentStaff();
                                if (!e->isHidden && !e->crossStaff && entryStaff
                                    && entryStaff->notationStyle == others::Staff::NotationStyle::Standard) {
                                    try {
                                        event.beams = writtenBeams(info);
                                    } catch (const std::exception&) {
                                        losses.insert("unresolved-beams-not-preserved");
                                    }
                                }
                                // Only transfer an affirmative source result. The parser applies
                                // both the per-entry flag and the global setting, then excludes
                                // beamed or stemless entries. No playback timing is inferred.
                                if (graceOptions && e->graceNote && !e->isHidden && !e->crossStaff && entryStaff
                                    && entryStaff->notationStyle == others::Staff::NotationStyle::Standard
                                    && (e->slashGrace || graceOptions->slashFlaggedGraceNotes)) {
                                    try {
                                        const auto principal = info.findMainEntryForGraceNote(true);
                                        if (principal && !principal->getEntry()->isHidden && !principal->getEntry()->crossStaff) {
                                            event.graceSlash = info.calcGraceNoteSlash(graceOptions);
                                        }
                                    } catch (const std::exception&) {
                                        losses.insert("grace-slash-not-preserved");
                                    }
                                }
                                if (entryStaff && entryStaff->calcTranspositionInterval() != std::pair{0, 0}) {
                                    staff.hasSourceTransposition = true;
                                }
                                if (staff.transpose && (e->crossStaff || !entryStaff
                                    || entryStaff->calcTranspositionInterval() != s->calcTranspositionInterval())) {
                                    staff.transpose.reset();
                                }
                                check(info.getKeySignature()->calcEDODivisions() == 12, "non-12-EDO pitch excluded");
                                for (std::size_t j = 0; j < e->notes.size(); ++j) {
                                    check(++notes <= 40000, "note count limit exceeded");
                                    const auto noteInfo = NoteInfoPtr(info, j);
                                    const auto p = noteInfo.calcNoteProperties({ .pitchMode = PitchMode::Concert });
                                    check(int(p.noteName) >= 0 && int(p.noteName) <= 6 && p.octave >= 0 && p.octave <= 9,
                                          "pitch outside MusicXML range");
                                    event.pitches.push_back({ "CDEFGAB"[int(p.noteName)], p.alteration, p.octave,
                                                              e->notes[j]->tieStart, e->notes[j]->tieEnd,
                                                              accidentalDisplay(*e->notes[j], p.alteration,
                                                                  entryStaff && entryStaff->calcTranspositionInterval() != std::pair{0, 0},
                                                                  staff.concertPitchLosses) });
                                    if (staff.transpose) {
                                        try {
                                            const auto w = noteInfo.calcNoteProperties({ .pitchMode = PitchMode::Written });
                                            if (matchesTranspose(w, p, *staff.transpose)) {
                                                event.pitches.back().written = WrittenPitch{ "CDEFGAB"[int(w.noteName)], w.alteration, w.octave,
                                                    accidentalDisplay(*e->notes[j], w.alteration, false, staff.writtenPitchLosses) };
                                            } else {
                                                staff.transpose.reset();
                                            }
                                        } catch (const std::exception&) {
                                            staff.transpose.reset();
                                        }
                                    }
                                }
                                check(!event.pitches.empty(), "pitched event has no notes");
                            }
                            addWrittenMarks(doc, *e, event, losses);
                            const int number = int(layer) * 2 + voice;
                            staff.voices.insert(number);
                            check(staff.voices.size() <= 4, "more than four voices on this staff");
                            staff.measures[m.id][number].push_back(std::move(event));
                        }
                    }
                }
            }
        }
        staffs.push_back(std::move(staff));
    }

    for (auto& staff : staffs) {
        for (auto& [measure, voices] : staff.measures) {
            for (auto& [voice, events] : voices) {
                std::size_t first = events.size();
                const auto discard = [&](std::size_t end) {
                    if (first < end) {
                        for (auto i = first; i < end; ++i) events[i].beams.clear();
                        losses.insert("unresolved-beams-not-preserved");
                    }
                    first = events.size();
                };
                for (std::size_t i = 0; i < events.size(); ++i) {
                    auto& beams = events[i].beams;
                    if (beams.empty() || beams.front() == "begin") {
                        discard(i);
                        if (!beams.empty()) first = i;
                    } else if (first == events.size()) {
                        beams.clear();
                        losses.insert("unresolved-beams-not-preserved");
                    } else if (beams.front() == "end") {
                        first = events.size();
                    }
                }
                discard(events.size());
            }
        }
    }

    std::ostringstream out;
    out.imbue(std::locale::classic());
    using Info = FileInfo::TextType;
    // A named full-score keyboard brace over two adjacent anonymous staves
    // is one instrument, not two score-parts under a presentation-only group.
    // Keep individual labels and narrower/ambiguous groups independent.
    std::set<std::size_t> grandStaffStarts;
    try {
        const auto groups = doc->getDetails()->getArray<details::StaffGroup>(
            SCORE_PARTID, doc->calcScrollViewCmper(SCORE_PARTID));
        for (const auto& group : groups) {
            if (!group || !group->bracket || group->bracket->style != details::Bracket::BracketStyle::PianoBrace
                || group->startMeas > meters.front().id || group->endMeas < meters.back().id) {
                continue;
            }
            for (std::size_t upper = 0; upper + 1 < staffs.size(); ++upper) {
                auto& a = staffs[upper];
                auto& b = staffs[upper + 1];
                if (a.id != group->startInst || b.id != group->endInst) continue;
                if (a.hasExplicitName || a.hasExplicitAbbreviation || b.hasExplicitName || b.hasExplicitAbbreviation
                    || !a.name.empty() || !b.name.empty() || grandStaffStarts.count(upper)
                    || (upper > 0 && grandStaffStarts.count(upper - 1)) || grandStaffStarts.count(upper + 1)) {
                    break;
                }
                auto name = checkedStaffLabel(group->getFullName(), losses);
                if (name.empty()) break;
                auto abbreviation = checkedStaffLabel(group->getAbbreviatedName(), losses);
                a.name = std::move(name);
                a.abbreviation = std::move(abbreviation);
                a.showName = a.showName && !group->hideName;
                grandStaffStarts.insert(upper);
                break;
            }
        }
    } catch (const std::exception&) {
        losses.insert("invalid-staff-group-label-not-preserved");
    }

    // MusicXML applies transpose to the entire part. Keep grouped staves
    // in the original concert-pitch path rather than changing just one.
    for (std::size_t i = 0; i < staffs.size(); ++i) {
        auto& staff = staffs[i];
        if (grandStaffStarts.count(i) || (i > 0 && grandStaffStarts.count(i - 1))) staff.transpose.reset();
        const auto& pitchLosses = staff.transpose ? staff.writtenPitchLosses : staff.concertPitchLosses;
        losses.insert(pitchLosses.begin(), pitchLosses.end());
        if (!staff.transpose) {
            if (staff.hasSourceTransposition) losses.insert("written-transposition-not-preserved-concert-pitch");
            continue;
        }
        for (auto& [measure, attrs] : staff.attributes) {
            attrs.key = attrs.writtenKey;
            attrs.clef = attrs.writtenClef;
        }
        for (auto& [measure, voices] : staff.measures) {
            for (auto& [voice, events] : voices) {
                for (auto& event : events) {
                    for (auto& pitch : event.pitches) {
                        const auto& w = pitch.written.value();
                        pitch.step = w.step;
                        pitch.alter = w.alter;
                        pitch.octave = w.octave;
                        pitch.display = w.display;
                    }
                }
            }
        }
    }

    addWrittenSlurs(doc, meters, staffs, losses);
    const auto lines = addWrittenLines(doc, meters, staffs, whole, losses);
    const auto sourceBreaks = writtenSourceBreaks(doc, meters, losses);
    const auto directions = writtenDirections(doc, meters, staffs, whole, losses);
    addLyrics(doc, staffs, losses);

    const auto title = plainFileInfo(doc, Info::Title, losses);
    const auto rights = plainFileInfo(doc, Info::Copyright, losses);
    const auto subtitle = plainFileInfo(doc, Info::Subtitle, losses);
    const auto description = plainFileInfo(doc, Info::Description, losses);
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<score-partwise version=\"4.0\">\n";
    if (!title.empty()) {
        out << "<work><work-title>";
        xmlText(out, title);
        out << "</work-title></work>\n";
    }
    const auto composer = plainFileInfo(doc, Info::Composer, losses);
    const auto lyricist = plainFileInfo(doc, Info::Lyricist, losses);
    const auto arranger = plainFileInfo(doc, Info::Arranger, losses);
    const auto pageGeometry = !subtitle.empty() ? writtenPageGeometry(doc) : std::nullopt;
    if (!subtitle.empty() && !pageGeometry) losses.insert("subtitle-metadata-only-without-validated-page");
    out << "<identification>";
    const std::array<std::pair<const std::string&, const char*>, 3> roles { {
        { composer, "composer" }, { lyricist, "lyricist" }, { arranger, "arranger" }
    } };
    for (const auto& [creator, role] : roles) {
        if (creator.empty()) continue;
        out << "<creator type=\"" << role << "\">";
        xmlText(out, creator);
        out << "</creator>";
    }
    if (!rights.empty()) {
        out << "<rights>";
        xmlText(out, rights);
        out << "</rights>";
    }
    out << "<miscellaneous>";
    const auto miscField = [&](const char* name, const std::string& value) {
        if (value.empty()) return;
        out << "<miscellaneous-field name=\"" << name << "\">";
        xmlText(out, value);
        out << "</miscellaneous-field>";
    };
    miscField("repriseFinaleSubtitle", subtitle);
    miscField("repriseFinaleDescription", description);
    out << "<miscellaneous-field name=\"repriseImportLoss\">";
    bool separator = false;
    for (const auto& loss : losses) {
        if (separator) {
            out << ';';
        }
        separator = true;
        out << loss;
    }
    out << "</miscellaneous-field></miscellaneous></identification>\n";
    if (pageGeometry) {
        const auto& page = *pageGeometry;
        out << "<defaults><scaling><millimeters>" << page.millimetersPerFortyTenths
            << "</millimeters><tenths>40</tenths></scaling><page-layout><page-height>" << page.height
            << "</page-height><page-width>" << page.width << "</page-width><page-margins type=\"both\"><left-margin>"
            << page.left << "</left-margin><right-margin>" << page.right << "</right-margin><top-margin>"
            << page.top << "</top-margin><bottom-margin>" << page.bottom
            << "</bottom-margin></page-margins></page-layout></defaults>\n";
        // Semantic first-page header entries, not inferred from arbitrary page text.
        // In the absence of exact title geometry, use conventional aligned positions within the source margins.
        const int center = (page.left + page.width - page.right) / 2;
        const int top = page.height - page.top;
        const auto credit = [&](const char* type, const std::string& value, int x, int y, const char* align) {
            if (value.empty()) return;
            out << "<credit page=\"1\"><credit-type>" << type << "</credit-type><credit-words default-x=\"" << x
                << "\" default-y=\"" << std::max(y, page.height / 2 + 1) << "\" halign=\"" << align
                << "\" valign=\"top\">";
            xmlText(out, value);
            out << "</credit-words></credit>\n";
        };
        credit("title", title, center, top, "center");
        credit("subtitle", subtitle, center, top - 40, "center");
        credit("composer", composer, page.width - page.right, top - 70, "right");
        credit("lyricist", lyricist, page.left, top - 70, "left");
    }
    out << "<part-list>\n";
    for (std::size_t i = 0; i < staffs.size(); i += grandStaffStarts.count(i) ? 2 : 1) {
        const auto& staff = staffs[i];
        // Keep blank or hidden source labels hidden, but retain a generic
        // part identifier for the track/parts list when there is no label.
        const bool print = staff.showName && !staff.name.empty();
        const auto hidden = print ? "" : " print-object=\"no\"";
        out << "<score-part id=\"P" << staff.id << "\"><part-name" << hidden << '>';
        if (staff.name.empty()) {
            out << "Staff " << staff.id;
        } else {
            xmlText(out, staff.name);
        }
        out << "</part-name>";
        if (!staff.abbreviation.empty()) {
            out << "<part-abbreviation" << (staff.showName ? "" : " print-object=\"no\"") << '>';
            xmlText(out, staff.abbreviation);
            out << "</part-abbreviation>";
        }
        if (staff.transpose && staff.standardSound) {
            const auto& sound = *staff.standardSound;
            const auto id = "P" + std::to_string(staff.id) + "-I1";
            out << "<score-instrument id=\"" << id << "\"><instrument-name>";
            xmlText(out, sound.name);
            out << "</instrument-name><instrument-sound>";
            xmlText(out, sound.musicXmlSound);
            out << "</instrument-sound></score-instrument>";
            out << "<midi-instrument id=\"" << id << "\"><midi-program>" << sound.midiProgram
                << "</midi-program></midi-instrument>";
        }
        out << "</score-part>\n";

    }
    out << "</part-list>\n";
    for (std::size_t i = 0; i < staffs.size();) {
        const auto staffCount = grandStaffStarts.count(i) ? 2 : 1;
        const auto& top = staffs[i];
        using VoiceKey = std::pair<int, int>;
        std::map<VoiceKey, int> voiceNumbers;
        for (int j = 0; j < staffCount; ++j) {
            const auto& staff = staffs[i + j];
            for (const auto id : staff.voices) {
                voiceNumbers.emplace(VoiceKey{j, id}, static_cast<int>(voiceNumbers.size()) + 1);
            }
            if (staff.voices.empty()) {
                voiceNumbers.emplace(VoiceKey{j, 0}, static_cast<int>(voiceNumbers.size()) + 1);
            }
        }
        out << "<part id=\"P" << top.id << "\">\n";
        const Meter* previousMeter = nullptr;
        std::array<std::optional<Key>, 2> writtenKeys;
        std::array<std::optional<Clef>, 2> writtenClefs;
        for (const auto& m : meters) {
            const auto bar = ticks(whole, Fraction(m.beats, m.unit));
            const bool first = previousMeter == nullptr;
            const bool meterChanged = first || !m.sameSignature(*previousMeter);
            const auto& upperKey = top.attributes.at(m.id).key;
            const bool differentKeys = staffCount > 1 && upperKey != staffs[i + 1].attributes.at(m.id).key;
            bool keyChanged = first;
            bool clefChanged = false;
            for (int j = 0; j < staffCount; ++j) {
                const auto& attrs = staffs[i + j].attributes.at(m.id);
                keyChanged |= attrs.key != writtenKeys[j];
                clefChanged |= attrs.clef && attrs.clef != writtenClefs[j];
            }
            out << "<measure number=\"" << m.id << "\">";
            if (i == 0) {
                if (const auto it = sourceBreaks.find(m.id); it != sourceBreaks.end()) {
                    out << (it->second == SourceBreak::Page ? "<print new-page=\"yes\"/>" : "<print new-system=\"yes\"/>");
                }
            }
            if (first || keyChanged || meterChanged || clefChanged) {
                out << "<attributes>";
                if (first) out << "<divisions>" << whole / 4 << "</divisions>";
                if (keyChanged) {
                    const auto emitKey = [&](const std::optional<Key>& key, int number) {
                        out << "<key";
                        if (number) out << " number=\"" << number << '"';
                        if (key && key->hidden) out << " print-object=\"no\"";
                        out << "><fifths>" << (key ? key->fifths : 0) << "</fifths>";
                        if (key) out << "<mode>" << (key->minor ? "minor" : "major") << "</mode>";
                        out << "</key>";
                    };
                    if (!differentKeys) emitKey(upperKey, 0);
                    for (int j = 0; j < staffCount; ++j) {
                        const auto& key = staffs[i + j].attributes.at(m.id).key;
                        if (differentKeys && (first || key != writtenKeys[j])) emitKey(key, j + 1);
                        writtenKeys[j] = key;
                    }
                }
                if (meterChanged) writeMeter(out, m);
                if (first && staffCount > 1) {
                    out << "<staves>" << staffCount << "</staves><part-symbol>brace</part-symbol>";
                }
                for (int j = 0; j < staffCount; ++j) {
                    const auto& clef = staffs[i + j].attributes.at(m.id).clef;
                    if (!clef || clef == writtenClefs[j]) continue;
                    out << "<clef";
                    if (staffCount > 1) out << " number=\"" << j + 1 << '"';
                    out << "><sign>" << clef->sign << "</sign><line>" << clef->line << "</line>";
                    if (clef->octave) out << "<clef-octave-change>" << clef->octave << "</clef-octave-change>";
                    out << "</clef>";
                    writtenClefs[j] = clef;
                }
                if (first && top.transpose) {
                    out << "<transpose><diatonic>" << top.transpose->diatonic
                        << "</diatonic><chromatic>" << top.transpose->chromatic << "</chromatic></transpose>";
                }
                out << "</attributes>";
            }
            out << '\n';
            previousMeter = &m;
            writeBarline(out, barlines.at(m.id), true, i == 0);
            Tick cursor = 0;
            const auto rewind = [&]() {
                if (cursor > 0) {
                    out << "<backup><duration>" << cursor << "</duration></backup>\n";
                    cursor = 0;
                }
            };
            for (int j = 0; j < staffCount; ++j) {
                auto& staff = staffs[i + j];
                const int staffNumber = staffCount > 1 ? j + 1 : 0;
                rewind();
                if (const auto it = directions.find({staff.id, m.id}); it != directions.end()) {
                    for (const auto& direction : it->second) writeDirection(out, direction, staffNumber);
                }
                // Octave shifts are read on the music cursor (not a direction offset).
                if (const auto it = lines.find({staff.id, m.id}); it != lines.end()) {
                    for (const auto& endpoint : it->second) {
                        if (endpoint.offset > cursor) {
                            out << "<forward><duration>" << endpoint.offset - cursor << "</duration></forward>\n";
                            cursor = endpoint.offset;
                        }
                        writeLineEnd(out, endpoint, staffNumber);
                    }
                    rewind();
                }
                auto row = staff.measures.find(m.id);
                if (row == staff.measures.end()) {
                    out << "<note><rest measure=\"yes\"/><duration>" << bar << "</duration><voice>"
                        << voiceNumbers.at({j, staff.voices.empty() ? 0 : *staff.voices.begin()}) << "</voice>";
                    if (staffNumber) out << "<staff>" << staffNumber << "</staff>";
                    out << "</note>\n";
                    cursor = bar;
                } else {
                    for (auto& [originalVoice, events] : row->second) {
                        const auto voice = voiceNumbers.at({j, originalVoice});
                        rewind();
                        std::stable_sort(events.begin(), events.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
                        for (const auto& event : events) {
                            const auto start = ticks(whole, event.at);
                            const auto length = ticks(whole, event.duration);
                            check(start >= cursor && start <= bar && length <= bar - start, "unrepresentable timing: overlapping or overfull voice");
                            if (start > cursor) {
                                out << "<forward><duration>" << start - cursor << "</duration><voice>" << voice << "</voice>";
                                if (staffNumber) out << "<staff>" << staffNumber << "</staff>";
                                out << "</forward>\n";
                            }
                            if (event.pitches.empty()) {
                                writeNote(out, event, nullptr, false, voice, length, whole, staffNumber);
                            } else {
                                for (auto p = std::size_t{0}; p < event.pitches.size(); ++p) {
                                    writeNote(out, event, &event.pitches[p], p != 0, voice, length, whole, staffNumber);
                                }
                            }
                            cursor = start + length;
                        }
                    }
                }
            }
            writeBarline(out, barlines.at(m.id), false, i == 0);
            out << "</measure>\n";
            check(out.tellp() >= 0 && static_cast<std::size_t>(out.tellp()) <= MaxXml - 1024, "MusicXML output limit exceeded");
        }
        out << "</part>\n";
        i += staffCount;
    }
    out << "</score-partwise>\n";
    return out.str();
}
}

int main(int argc, char**)
{
    try {
        check(argc == 1, "no command-line arguments accepted");
#ifdef _WIN32
        check(_setmode(_fileno(stdin), _O_BINARY) >= 0 && _setmode(_fileno(stdout), _O_BINARY) >= 0, "binary pipe setup failed");
#endif
        musx::util::Logger::setCallback([](musx::util::Logger::LogLevel, const std::string&) {});
        auto packed = scoreDat(readInput());
        musx::encoder::ScoreFileEncoder::recodeBuffer(packed.data(), packed.size());
        auto xml = inflateBounded(packed, MAX_WBITS + 16, MaxXml);
        // Keep parser diagnostics out of the protocol and do not echo user-supplied data in error replies.
        std::string output;
        try {
            output = convert(xml);
        } catch (const std::runtime_error&) {
            throw;
        } catch (...) {
            throw std::runtime_error("score parse failed");
        }
        std::cout.write(output.data(), output.size());
        std::cout.flush();
        return std::cout ? 0 : 3;
    } catch (const std::exception& e) {
        // Deliberately do not stream exception text: the third-party parser may supply input-derived content.
        const std::string_view message = e.what();
        constexpr std::string_view safe[] = {
            "no command-line arguments accepted", "non-12-EDO pitch excluded", "unsupported meter",
            "independent staff meter not supported", "unsupported composite numerator groups",
            "unsupported composite denominator groups", "unsupported meter components",
            "unsupported meter beat unit", "fractional or out-of-range meter count",
            "unsupported normalized meter unit", "normalized meter exceeds beat limit",
            "inconsistent meter duration", "smart shape count limit exceeded",
            "unrepresentable timing: overlapping or overfull voice", "score.dat CRC or size mismatch",
            "duplicate score.dat member", "ZIP directory end not found", "invalid container length"
        };
        const auto found = std::find(std::begin(safe), std::end(safe), message);
        std::cerr << "ERROR: " << (found != std::end(safe) ? *found : "invalid, unsupported or oversized input") << '\n';
        return 2;
    } catch (...) {
        std::cerr << "ERROR: conversion failed\n";
        return 2;
    }
}

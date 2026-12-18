// SPDX-License-Identifier: MIT
// Plugin-side research CLI. stdin = bounded raw container bytes; stdout = MusicXML
// iff successful; stderr = fixed description; no paths, process launch or networking.
#include <algorithm>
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
struct Pitch { char step; int alter; int octave; bool tieStart; bool tieEnd; AccidentalDisplay display; };
enum class Mark { Accent, Staccato, Tenuto, Staccatissimo, Marcato, DetachedLegato, Fermata };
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
struct Attributes { std::optional<Key> key; std::optional<Clef> clef; };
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
};

WrittenBarlines convertBarlines(const DocumentPtr& doc, const MusxInstance<others::Measure>& measure, Losses& losses)
{
    using Bar = others::Measure::BarlineType;
    using Action = others::RepeatActionType;
    using Trigger = others::RepeatTriggerType;
    WrittenBarlines result;
    result.forwardRepeat = measure->forwardRepeatBar;
    if (measure->hasEnding) losses.insert("repeat-endings-not-preserved");
    if (measure->hasTextRepeat) losses.insert("repeat-text-markers-and-jumps-not-preserved");
    if (measure->backwardsRepeatBar) {
        const auto backward = doc->getOthers()->get<others::RepeatBack>(SCORE_PARTID, measure->getCmper());
        // Finale's Always/OnPass and explicit targets are not conventional
        // finite repeats. Do not silently turn them into two passes.
        if (backward && backward->jumpAction == Action::JumpAuto && backward->trigger == Trigger::UntilPass
            && backward->passNumber >= 2 && backward->passNumber <= 32 && !backward->resetOnAction
            && !backward->hidden && !backward->individualPlacement && !backward->staffList) {
            result.backwardPasses = backward->passNumber;
        } else {
            losses.insert("custom-backward-repeat-not-preserved");
        }
    }
    const auto left = measure->leftBarlineType;
    if (left != Bar::None && left != Bar::Normal && left != Bar::OptionsDefault) {
        losses.insert("explicit-left-barline-not-preserved");
    }
    if (result.backwardPasses) return result;
    switch (measure->barlineType) {
    case Bar::Normal: break;
    case Bar::Double: result.rightStyle = "light-light"; break;
    case Bar::Final: result.rightStyle = "light-heavy"; break;
    case Bar::Solid: result.rightStyle = "heavy"; break;
    case Bar::Dashed: result.rightStyle = "dashed"; break;
    case Bar::Tick: result.rightStyle = "tick"; break;
    // The pinned DOM uses None also for an absent barline field.
    case Bar::None: case Bar::Custom: case Bar::OptionsDefault:
        losses.insert("special-right-barline-not-preserved");
        break;
    }
    return result;
}

void writeBarline(std::ostream& out, const WrittenBarlines& barline, bool start)
{
    if (start) {
        if (barline.forwardRepeat) {
            out << "<barline location=\"left\"><bar-style>heavy-light</bar-style><repeat direction=\"forward\"/></barline>\n";
        }
    } else if (barline.backwardPasses) {
        out << "<barline location=\"right\"><bar-style>light-heavy</bar-style><repeat direction=\"backward\" times=\""
            << barline.backwardPasses << "\"/></barline>\n";
    } else if (!barline.rightStyle.empty()) {
        out << "<barline location=\"right\"><bar-style>" << barline.rightStyle << "</bar-style></barline>\n";
    }
}

std::optional<Key> basicKey(const MusxInstance<KeySignature>& key, Losses& losses)
{
    if (!key || key->keyless || !key->isBuiltIn() || key->calcEDODivisions() != 12) {
        losses.insert("keyless-or-custom-key-not-preserved");
        return {};
    }
    const int fifths = key->getAlteration(KeySignature::KeyContext::Concert);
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
    const auto otherThanFermata = [](const auto& item) { return item.mark != Mark::Fermata; };
    if (std::any_of(marks.begin(), marks.end(), otherThanFermata)) {
        out << "<articulations>";
        for (const auto& item : marks) {
            if (!otherThanFermata(item)) continue;
            const char* tag = "";
            switch (item.mark) {
            case Mark::Accent: tag = "accent"; break;
            case Mark::Staccato: tag = "staccato"; break;
            case Mark::Tenuto: tag = "tenuto"; break;
            case Mark::Staccatissimo: tag = "staccatissimo"; break;
            case Mark::Marcato: tag = "strong-accent"; break;
            case Mark::DetachedLegato: tag = "detached-legato"; break;
            case Mark::Fermata: continue;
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

void writeNote(std::ostream& out, const Event& event, const Pitch* pitch, bool chord, int voice, Tick length, Tick whole)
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

// An expression is a measure assignment, not a note. Put directions at
// the measure start with a MusicXML offset; this leaves voice cursors alone.
struct WrittenDirection {
    Tick offset;
    std::string words;
    std::string_view dynamic;
    // Tempo is quarter BPM multiplied by 1024 (Finale EDUs per quarter).
    int quarterBpm1024 = 0;
    int velocity = 0;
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
    if (plain == "\xee\x94\xa0") return "p";  // SMuFL dynamicPiano U+E520
    if (plain == "\xee\x94\xaf") return "ff"; // SMuFL dynamicFF U+E52F
    return {};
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
            } else if (type == Category::TempoMarks || type == Category::ExpressiveText || type == Category::TechniqueText) {
                // Initial plain-text slice excludes glyph runs, inserts, layout
                // commands in the output, and non-ASCII until independently tested.
                if (!std::all_of(plain.begin(), plain.end(), [](unsigned char ch) { return ch >= 32 && ch <= 126; })
                    || plain.find('^') != std::string::npos || raw->text.find("^fontMus") != std::string::npos) {
                    losses.insert("non-plain-expression-text-not-preserved");
                    continue;
                }
                direction.words = std::move(plain);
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

void writeDirection(std::ostream& out, const WrittenDirection& direction)
{
    const bool isDynamic = !direction.dynamic.empty();
    out << "<direction placement=\"" << (isDynamic ? "below" : "above") << "\"><direction-type>";
    if (isDynamic) {
        out << "<dynamics><" << direction.dynamic << "/></dynamics>";
    } else {
        out << "<words>";
        xmlText(out, direction.words);
        out << "</words>";
    }
    out << "</direction-type>";
    if (direction.offset) out << "<offset sound=\"yes\">" << direction.offset << "</offset>";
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
    for (const auto& m : measures) {
        barlines.emplace(m->getCmper(), convertBarlines(doc, m, losses));
    }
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
                losses.insert("written-transposition-not-preserved-concert-pitch");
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
                                    losses.insert("written-transposition-not-preserved-concert-pitch");
                                }
                                check(info.getKeySignature()->calcEDODivisions() == 12, "non-12-EDO pitch excluded");
                                for (std::size_t j = 0; j < e->notes.size(); ++j) {
                                    check(++notes <= 40000, "note count limit exceeded");
                                    const auto p = NoteInfoPtr(info, j).calcNoteProperties({ .pitchMode = PitchMode::Concert });
                                    check(int(p.noteName) >= 0 && int(p.noteName) <= 6 && p.octave >= 0 && p.octave <= 9,
                                          "pitch outside MusicXML range");
                                    event.pitches.push_back({ "CDEFGAB"[int(p.noteName)], p.alteration, p.octave,
                                                              e->notes[j]->tieStart, e->notes[j]->tieEnd,
                                                              accidentalDisplay(*e->notes[j], p.alteration,
                                                                  entryStaff && entryStaff->calcTranspositionInterval() != std::pair{0, 0}, losses) });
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

    addWrittenSlurs(doc, meters, staffs, losses);
    const auto sourceBreaks = writtenSourceBreaks(doc, meters, losses);
    const auto directions = writtenDirections(doc, meters, staffs, whole, losses);
    addLyrics(doc, staffs, losses);

    std::ostringstream out;
    out.imbue(std::locale::classic());
    using Info = FileInfo::TextType;
    // MusicXML groups bracket separate parts. MuseScore does not display a
    // standalone group label, so anchor it once on the upper unnamed staff.
    // Never replace an actual staff name, turn this into a single instrument,
    // or apply a group naming/layout that only existed in a linked part.
    struct NamedBrace { std::size_t lower; bool throughBarline; };
    std::map<std::size_t, NamedBrace> namedBraces;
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
                    || !a.name.empty() || !b.name.empty() || namedBraces.count(upper)
                    || (upper > 0 && namedBraces.count(upper - 1)) || namedBraces.count(upper + 1)) {
                    break;
                }
                auto name = checkedStaffLabel(group->getFullName(), losses);
                if (name.empty()) break;
                auto abbreviation = checkedStaffLabel(group->getAbbreviatedName(), losses);
                a.name = std::move(name);
                a.abbreviation = std::move(abbreviation);
                a.showName = a.showName && !group->hideName;
                b.showName = false;
                using DrawStyle = details::StaffGroup::DrawBarlineStyle;
                namedBraces.emplace(upper, NamedBrace{ upper + 1, group->drawBarlines == DrawStyle::ThroughStaves });
                losses.insert("staff-group-name-on-upper-staff-part-not-merged");
                break;
            }
        }
    } catch (const std::exception&) {
        losses.insert("invalid-staff-group-label-not-preserved");
    }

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
    out << "<identification>";
    constexpr std::array<std::pair<Info, const char*>, 3> roles { {
        { Info::Composer, "composer" }, { Info::Lyricist, "lyricist" }, { Info::Arranger, "arranger" }
    } };
    for (const auto& [type, role] : roles) {
        const auto creator = plainFileInfo(doc, type, losses);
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
    out << "</miscellaneous-field></miscellaneous></identification><part-list>\n";
    for (std::size_t i = 0; i < staffs.size(); ++i) {
        const auto& staff = staffs[i];
        if (const auto brace = namedBraces.find(i); brace != namedBraces.end()) {
            out << "<part-group type=\"start\" number=\"" << i + 1 << "\"><group-symbol>brace</group-symbol>"
                << "<group-barline>" << (brace->second.throughBarline ? "yes" : "no")
                << "</group-barline></part-group>\n";
        }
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
        out << "</score-part>\n";
        if (i > 0) {
            if (const auto brace = namedBraces.find(i - 1); brace != namedBraces.end() && brace->second.lower == i) {
                out << "<part-group type=\"stop\" number=\"" << i << "\"/>\n";
            }
        }
    }
    out << "</part-list>\n";
    for (auto& staff : staffs) {
        std::map<int, int> voiceNumbers;
        int n = 0;
        for (const auto id : staff.voices) {
            voiceNumbers[id] = ++n;
        }
        out << "<part id=\"P" << staff.id << "\">\n";
        const Meter* previousMeter = nullptr;
        std::optional<Key> writtenKey;
        std::optional<Clef> writtenClef;
        for (const auto& m : meters) {
            const auto bar = ticks(whole, Fraction(m.beats, m.unit));
            const auto& attrs = staff.attributes.at(m.id);
            const bool first = previousMeter == nullptr;
            const bool keyChanged = first || attrs.key != writtenKey;
            const bool meterChanged = first || !m.sameSignature(*previousMeter);
            const bool clefChanged = attrs.clef && attrs.clef != writtenClef;
            out << "<measure number=\"" << m.id << "\">";
            // Breaks are score-global; one directive on the first part suffices.
            if (staff.id == staffs.front().id) {
                if (const auto it = sourceBreaks.find(m.id); it != sourceBreaks.end()) {
                    out << (it->second == SourceBreak::Page ? "<print new-page=\"yes\"/>" : "<print new-system=\"yes\"/>");
                }
            }
            if (first || keyChanged || meterChanged || clefChanged) {
                out << "<attributes>";
                if (first) {
                    out << "<divisions>" << whole / 4 << "</divisions>";
                }
                if (keyChanged) {
                    out << "<key" << (attrs.key && attrs.key->hidden ? " print-object=\"no\"" : "")
                        << "><fifths>" << (attrs.key ? attrs.key->fifths : 0) << "</fifths>";
                    if (attrs.key) {
                        out << "<mode>" << (attrs.key->minor ? "minor" : "major") << "</mode>";
                    }
                    out << "</key>";
                    writtenKey = attrs.key;
                }
                if (meterChanged) {
                    writeMeter(out, m);
                }
                if (clefChanged) {
                    out << "<clef><sign>" << attrs.clef->sign << "</sign><line>" << attrs.clef->line << "</line>";
                    if (attrs.clef->octave) {
                        out << "<clef-octave-change>" << attrs.clef->octave << "</clef-octave-change>";
                    }
                    out << "</clef>";
                    writtenClef = attrs.clef;
                }
                out << "</attributes>";
            }
            out << '\n';
            previousMeter = &m;
            writeBarline(out, barlines.at(m.id), true);
            if (const auto it = directions.find({staff.id, m.id}); it != directions.end()) {
                for (const auto& direction : it->second) writeDirection(out, direction);
            }
            auto row = staff.measures.find(m.id);
            if (row == staff.measures.end()) {
                out << "<note><rest measure=\"yes\"/><duration>" << bar << "</duration><voice>1</voice></note>\n";
            } else {
                Tick cursor = 0;
                for (auto& [originalVoice, events] : row->second) {
                    const auto voice = voiceNumbers.at(originalVoice);
                    if (cursor > 0) {
                        out << "<backup><duration>" << cursor << "</duration></backup>\n";
                        cursor = 0;
                    }
                    std::stable_sort(events.begin(), events.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
                    for (const auto& event : events) {
                        const auto start = ticks(whole, event.at);
                        const auto length = ticks(whole, event.duration);
                        check(start >= cursor && start <= bar && length <= bar - start, "unrepresentable timing: overlapping or overfull voice");
                        if (start > cursor) {
                            out << "<forward><duration>" << start - cursor << "</duration><voice>" << voice << "</voice></forward>\n";
                        }
                        if (event.pitches.empty()) {
                            writeNote(out, event, nullptr, false, voice, length, whole);
                        } else {
                            for (auto i = std::size_t{0}; i < event.pitches.size(); ++i) {
                                writeNote(out, event, &event.pitches[i], i != 0, voice, length, whole);
                            }
                        }
                        cursor = start + length;
                    }
                }
            }
            writeBarline(out, barlines.at(m.id), false);
            out << "</measure>\n";
            check(out.tellp() >= 0 && static_cast<std::size_t>(out.tellp()) <= MaxXml - 1024, "MusicXML output limit exceeded");
        }
        out << "</part>\n";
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

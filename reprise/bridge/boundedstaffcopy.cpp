// SPDX-License-Identifier: GPL-3.0-only
#include "boundedstaffcopy.h"

#include <algorithm>
#include <memory>
#include <set>

#include "engraving/dom/articulation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/masterscore.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/rw/xmlreader.h"
#include "notation/inotationundostack.h"
#include "translation.h"

namespace reprise {
using namespace mu::engraving;
struct StaffClipboardDetails { Fraction length; Fraction timeStretch; size_t staves; };

static bool inScore(const CopyArea& area, Fraction scoreEnd, size_t scoreStaves)
{
    return area.tick.isValid() && area.length.isValid() && area.length > Fraction()
           && area.tick >= Fraction() && area.tick + area.length <= scoreEnd
           && area.staff < scoreStaves && area.staves > 0 && area.staves <= scoreStaves - area.staff;
}

static std::optional<StaffClipboardDetails> staffClipboardDetails(const muse::ByteArray& data)
{
    constexpr size_t MAX_CLIPBOARD_BYTES = 16 * 1024 * 1024;
    if (data.empty() || data.size() > MAX_CLIPBOARD_BYTES) {
        return std::nullopt;
    }
    XmlReader xml(data);
    if (!xml.readNextStartElement() || xml.name() != "StaffList") {
        return std::nullopt;
    }
    const auto version = xml.attribute("version");
    if (version != Constants::MSC_VERSION_STR && !(MScore::testMode && version == "2.00")) {
        return std::nullopt;
    }
    const auto length = Fraction::fromString(xml.attribute("len"));
    const auto stretch = xml.hasAttribute("timeStretch") ? Fraction::fromString(xml.attribute("timeStretch")) : Fraction(1, 1);
    const int staves = xml.intAttribute("staves", 0);
    if (xml.intAttribute("staff", -1) < 0 || !length.isValid() || length <= Fraction()
        || !stretch.isValid() || stretch <= Fraction() || staves < 1 || staves > 128) {
        return std::nullopt;
    }
    return StaffClipboardDetails { length, stretch, static_cast<size_t>(staves) };
}

static bool fitsCopyTarget(const CopyArea& source, const CopyArea& target, Fraction scoreEnd, size_t scoreStaves)
{
    if (!inScore(source, scoreEnd, scoreStaves) || !inScore(target, scoreEnd, scoreStaves)
        || source.length != target.length || source.staves != target.staves) {
        return false;
    }

    const bool overlapsTicks = source.tick < target.tick + target.length && target.tick < source.tick + source.length;
    const bool overlapsStaves = source.staff < target.staff + target.staves && target.staff < source.staff + source.staves;
    return !(overlapsTicks && overlapsStaves);
}

std::optional<CopyArea> copyableMeasureRange(const mu::notation::INotationPtr& notation)
{
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    const auto undo = notation ? notation->undoStack() : nullptr;
    const auto elements = notation ? notation->elements() : nullptr;
    auto* score = elements ? elements->msScore() : nullptr;
    if (!range || !selection->canCopy() || !score || !score->isMaster() || score->readOnly()
        || !score->masterScore()->excerpts().empty() || !undo || undo->isLocked()
        || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        return {};
    }
    const auto from = range->startTick(), to = range->endTick();
    const auto startStaff = range->startStaffIndex(), endStaff = range->endStaffIndex();
    if (from < mu::engraving::Fraction() || to <= from || to > score->endTick()
        || startStaff >= endStaff || endStaff > score->nstaves() || endStaff - startStaff > 16) {
        return {};
    }
    auto* measure = score->tick2measure(from);
    if (!measure || measure->tick() != from) return {};
    for (int i = 1; measure && i <= 128; ++i, measure = measure->nextMeasure()) {
        if (measure->coveringMMRestOrThis() != measure || measure->isMMRest() || measure->endTick() > to) return {};
        if (measure->endTick() == to)
            return CopyArea{from, to - from, startStaff, endStaff - startStaff};
    }
    return {};
}

bool measureBoundariesMatch(const Score& score, const CopyArea& source, const CopyArea& target)
{
    if (!fitsCopyTarget(source, target, score.endTick(), score.nstaves())) return false;
    auto* a = score.tick2measure(source.tick);
    auto* b = score.tick2measure(target.tick);
    if (!a || !b || a->tick() != source.tick || b->tick() != target.tick) return false;
    const auto sourceEnd = source.tick + source.length;
    const auto targetEnd = target.tick + target.length;
    for (size_t i = 0; a && b && i < 128; ++i, a = a->nextMeasure(), b = b->nextMeasure()) {
        if (a->isMMRest() || b->isMMRest() || a->coveringMMRestOrThis() != a || b->coveringMMRestOrThis() != b
            || a->ticks() != b->ticks() || a->timesig() != b->timesig()) return false;
        if (a->endTick() == sourceEnd) return b->endTick() == targetEnd;
        if (a->endTick() > sourceEnd || b->endTick() >= targetEnd) return false;
    }
    return false;
}

size_t copyAreaMarkings(Score& score, mu::notation::INotationUndoStack& undo,
                       const CopyArea& source, const CopyArea& target, bool articulations, bool dynamics)
{
    if ((!articulations && !dynamics) || undo.isLocked() || score.readOnly() || !score.undoStack()
        || score.undoStack()->hasActiveTransaction() || !measureBoundariesMatch(score, source, target)) return 0;
    struct PendingMark {
        std::unique_ptr<EngravingItem> addition;
        EngravingItem* replace = nullptr;
    };
    constexpr size_t MAX_MARKS = 8192;
    std::vector<PendingMark> pending;
    const track_idx_t firstTrack = source.staff * VOICES;
    const track_idx_t lastTrack = (source.staff + source.staves) * VOICES;
    for (auto* seg = score.tick2rightSegment(source.tick, false, SegmentType::ChordRest);
         seg && seg->tick() < source.tick + source.length; seg = seg->next1(SegmentType::ChordRest)) {
        const auto tick = target.tick + seg->tick() - source.tick;
        auto* dest = score.tick2segment(tick, false, SegmentType::ChordRest);
        if (!dest || dest->tick() != tick) continue;
        for (auto track = firstTrack; track < lastTrack; ++track) {
            const auto dst = target.staff * VOICES + track - firstTrack;
            if (score.staff(track / VOICES)->timeStretch(seg->tick()) != score.staff(dst / VOICES)->timeStretch(tick))
                continue;
            const auto* from = seg->element(track);
            auto* to = dest->element(dst);
            if (articulations && from && from->isChord() && to && to->isChord()) {
                auto* chord = toChord(to);
                std::set<int> present;
                for (const auto* mark : chord->articulations()) present.insert(mark->subtype());
                for (const auto* mark : toChord(from)->articulations()) {
                    if (!mark->isArticulation() || !present.insert(mark->subtype()).second) continue;
                    std::unique_ptr<Articulation> cloned(mark->clone());
                    cloned->setOwnershipParent(chord);
                    cloned->setTrack(dst);
                    cloned->setSelected(false);
                    if (pending.size() >= MAX_MARKS) return 0;
                    pending.push_back({std::move(cloned), nullptr});
                }
            }
            if (!dynamics || !from || !to || !from->isChordRest() || !to->isChordRest()) continue;
            const Dynamic* original = nullptr;
            Dynamic* previous = nullptr;
            bool ambiguous = false;
            for (const auto* candidate : seg->annotations()) {
                if (candidate->track() != track || !candidate->isDynamic()) continue;
                if (original) { ambiguous = true; break; }
                original = toDynamic(candidate);
            }
            if (!original || ambiguous) continue;
            for (auto* candidate : dest->annotations()) {
                if (candidate->track() != dst || !candidate->isDynamic()) continue;
                if (previous) { ambiguous = true; break; }
                previous = toDynamic(candidate);
            }
            if (ambiguous || (previous && previous->dynamicType() == original->dynamicType()
                              && previous->xmlText() == original->xmlText())) continue;
            std::unique_ptr<Dynamic> cloned(original->clone());
            cloned->setOwnershipParent(dest);
            cloned->setTrack(dst);
            cloned->setSelected(false);
            if (pending.size() >= MAX_MARKS) return 0;
            pending.push_back({std::move(cloned), previous});
        }
    }
    if (pending.empty()) return 0;
    undo.prepareChanges(muse::TranslatableString("undoableAction", "Copy selected markings"));
    if (!score.undoStack()->hasActiveTransaction()) { undo.rollbackChanges(); return 0; }
    for (auto& mark : pending) {
        if (mark.replace) score.undoRemoveElement(mark.replace);
        score.undoAddElement(mark.addition.release());
    }
    undo.commitChanges();
    return pending.size();
}

static std::optional<std::vector<CopyArea>> planTargets(const std::optional<CopyArea>& source, const CopyArea& firstTarget,
                                                        Fraction scoreEnd, size_t scoreStaves,
                                                        CopyDirection direction, int count)
{
    constexpr int MAX_COPIES = 32;
    if (count < 1 || count > MAX_COPIES) {
        return std::nullopt;
    }
    std::vector<CopyArea> result;
    result.reserve(static_cast<size_t>(count));
    auto target = firstTarget;
    for (int i = 0; i < count; ++i) {
        if (source ? !fitsCopyTarget(*source, target, scoreEnd, scoreStaves) : !inScore(target, scoreEnd, scoreStaves)) {
            return std::nullopt;
        }
        result.push_back(target);
        if (direction == CopyDirection::AcrossMeasures) {
            target.tick += target.length;
        } else {
            target.staff += target.staves;
        }
    }
    return result;
}

std::optional<std::vector<CopyArea>> planCopies(const CopyArea& source, const CopyArea& firstTarget,
                                               Fraction scoreEnd, size_t scoreStaves, CopyDirection direction, int count)
{
    return planTargets(source, firstTarget, scoreEnd, scoreStaves, direction, count);
}

static bool pasteImpl(Score& score, mu::notation::INotationUndoStack& undo, const std::optional<CopyArea>& source,
                      const CopyArea& firstTarget, const muse::ByteArray& data, CopyDirection direction, int count)
{
    if (undo.isLocked() || score.transactionManager()->currentTransaction()) {
        return false;
    }
    const auto details = staffClipboardDetails(data);
    if (!details || details->length != firstTarget.length || details->staves != firstTarget.staves) {
        return false;
    }
    const auto targets = planTargets(source, firstTarget, score.endTick(), score.nstaves(), direction, count);
    if (!targets) {
        return false;
    }

    const auto stretch = details->timeStretch;
    for (const CopyArea& area : *targets) {
        Segment* start = score.tick2segment(area.tick, false, SegmentType::ChordRest);
        if (!start || start->tick() != area.tick) {
            return false;
        }
        for (auto staff = area.staff; staff < area.staff + area.staves; ++staff) {
            if (start->isTupletSubdivisionOnStaff(staff) || start->isInsideTupletOnStaff(staff)) {
                return false;
            }
            for (auto* measure = score.tick2measure(area.tick); measure && measure->tick() < area.tick + area.length;
                 measure = measure->nextMeasure()) {
                if (score.staff(staff)->timeStretch(measure->tick()) != stretch) {
                    return false;
                }
            }
        }
    }

    undo.prepareChanges(muse::TranslatableString("reprise/shortcuts", "Paste multiple copies"));
    auto* transaction = score.transactionManager()->currentTransaction();
    if (!transaction) {
        undo.rollbackChanges();
        return false;
    }
    for (const CopyArea& area : *targets) {
        // Re-resolve the segment: an earlier paste may have rebuilt adjacent segments.
        Segment* start = score.tick2segment(area.tick, false, SegmentType::ChordRest);
        XmlReader xml(data.toQByteArrayNoCopy());
        if (!start || start->tick() != area.tick || !Paste::pasteStaff(*transaction, &score, xml, start, area.staff)) {
            undo.rollbackChanges();
            return false;
        }
    }
    undo.commitChanges();
    return true;
}

bool pasteCopies(Score& score, mu::notation::INotationUndoStack& undo, const CopyArea& source,
                 const CopyArea& firstTarget, const muse::ByteArray& data, CopyDirection direction, int count)
{
    return pasteImpl(score, undo, source, firstTarget, data, direction, count);
}

}

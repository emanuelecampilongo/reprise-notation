// SPDX-License-Identifier: GPL-3.0-only
#include "boundedstaffcopy.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>

#include "engraving/dom/articulation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/page.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/spannermap.h"
#include "engraving/dom/tie.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/dom/utils.h"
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

static bool fitsCopyTarget(const CopyArea& source, const CopyArea& target, Fraction scoreEnd, size_t scoreStaves,
                           bool allowOverlap = false)
{
    if (!inScore(source, scoreEnd, scoreStaves) || !inScore(target, scoreEnd, scoreStaves)
        || source.length != target.length || source.staves != target.staves || source == target) {
        return false;
    }

    const bool overlapsTicks = source.tick < target.tick + target.length && target.tick < source.tick + source.length;
    const bool overlapsStaves = source.staff < target.staff + target.staves && target.staff < source.staff + source.staves;
    return allowOverlap || !(overlapsTicks && overlapsStaves);
}

std::optional<CopyArea> copyableMeasureRange(const mu::notation::INotationPtr& notation, CopyAlignment alignment)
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
    const bool whole = alignment == CopyAlignment::WholeMeasures;
    auto* measure = score->tick2measure(from);
    if (!measure || (whole && measure->tick() != from)) return {};
    for (int i = 1; measure && i <= 128; ++i, measure = measure->nextMeasure()) {
        if (measure->coveringMMRestOrThis() != measure || measure->isMMRest()) return {};
        if (measure->endTick() >= to) {
            if (whole && measure->endTick() != to) return {};
            return CopyArea{from, to - from, startStaff, endStaff - startStaff};
        }
    }
    return {};
}

static bool partialCopyAreaSafe(const Score& score, const CopyArea& area, bool source)
{
    const auto end = area.tick + area.length;
    const auto firstTrack = area.staff * VOICES;
    const auto endTrack = (area.staff + area.staves) * VOICES;
    const auto containsTrack = [firstTrack, endTrack](track_idx_t track) { return track >= firstTrack && track < endTrack; };
    const auto inside = [&area, end](const EngravingItem* item) {
        return item && item->tick() >= area.tick && item->tick() < end;
    };
    for (auto staff = area.staff; staff < area.staff + area.staves; ++staff) {
        if (score.staff(staff)->staffList().size() != 1) return false;
    }
    for (auto* measure = score.tick2measure(area.tick); measure && measure->tick() < end; measure = measure->nextMeasure()) {
        for (auto staff = area.staff; staff < area.staff + area.staves; ++staff) {
            if (measure->isMeasureRepeatGroup(staff) || score.staff(staff)->timeStretch(measure->tick()) != Fraction(1, 1))
                return false;
        }
        for (auto* segment = measure->first(SegmentType::ChordRest); segment && segment->tick() < end;
             segment = segment->next(SegmentType::ChordRest)) {
            for (auto track = firstTrack; track < endTrack; ++track) {
                const auto* item = segment->element(track);
                if (!item || !item->isChordRest()) continue;
                const auto* cr = toChordRest(item);
                if (cr->endTick() <= area.tick) continue;
                if (cr->links() || cr->staffMove() || cr->tuplet() || cr->isMeasureRepeat()) return false;
                const bool cut = cr->tick() < area.tick || cr->endTick() > end;
                // The native paste may split an undecorated destination rest,
                // but must never truncate a real entry spanning either boundary.
                if (cut && (source || !cr->isRest() || !cr->el().empty() || !cr->lyrics().empty()
                            || toRest(cr)->deadSlapped())) return false;
                if (!cr->isChord()) continue;
                const auto* chord = toChord(cr);
                if (chord->tremoloTwoChord()) return false;
                for (const auto* note : chord->notes()) {
                    if (note->links() || note->incomingPartialTie() || note->outgoingPartialTie()
                        || (note->tieBack() && !inside(note->tieBack()->startNote()))
                        || (note->tieFor() && !inside(note->tieFor()->endNote()))) return false;
                }
            }
        }
        if (source) {
            // System-wide annotations are not copied as staff-local beat data.
            for (auto* segment = measure->first(); segment && segment->tick() < end; segment = segment->next()) {
                if (segment->tick() < area.tick) continue;
                for (const auto* item : segment->annotations()) {
                    if (containsTrack(item->track()) && item->systemFlag()) return false;
                }
            }
        }
    }
    for (const auto& interval : score.spannerMap().findOverlapping(area.tick.ticks(), end.ticks())) {
        const auto* spanner = interval.value;
        const bool startInside = containsTrack(spanner->track());
        const bool endInside = containsTrack(spanner->effectiveTrack2());
        if ((startInside || endInside) && spanner->tick() < end && spanner->tick2() > area.tick
            && (startInside != endInside || spanner->tick() < area.tick
                || spanner->tick2() >= end || spanner->systemFlag())) return false;
    }
    return true;
}

std::optional<CopyArea> measureAlignedCopyTarget(const Score& score, const CopyArea& source,
                                                Fraction measureStart, staff_idx_t staff, CopyAlignment alignment)
{
    if (!inScore(source, score.endTick(), score.nstaves())
        || !measureStart.isValid() || measureStart < Fraction() || measureStart >= score.endTick()) return {};
    auto* first = score.tick2measure(source.tick);
    auto* target = score.tick2measure(measureStart);
    if (!first || !target || target->tick() != measureStart) return {};
    const auto offset = source.tick - first->tick();
    const auto sourceEnd = source.tick + source.length;
    const CopyArea destination{measureStart + offset, source.length, staff, source.staves};
    if (!fitsCopyTarget(source, destination, score.endTick(), score.nstaves())) return {};
    const bool whole = alignment == CopyAlignment::WholeMeasures;
    if (whole && !offset.isZero()) return {};
    for (int i = 0; first && target && i < 128; ++i, first = first->nextMeasure(), target = target->nextMeasure()) {
        if (first->isMMRest() || first->coveringMMRestOrThis() != first
            || target->isMMRest() || target->coveringMMRestOrThis() != target
            || first->ticks() != target->ticks() || first->timesig() != target->timesig()) return {};
        if (sourceEnd <= first->endTick()) {
            const bool partial = !offset.isZero() || sourceEnd != first->endTick();
            if (partial && (whole || !partialCopyAreaSafe(score, source, true)
                            || !partialCopyAreaSafe(score, destination, false))) return {};
            return destination;
        }
    }
    return {};
}

static bool measureAndStaffAt(const Score& score, const muse::PointF& position, Measure*& measure, staff_idx_t& staff)
{
    if (!std::isfinite(position.x()) || !std::isfinite(position.y())) return false;
    // Use the same measure/staff resolver as native range drop. A measure
    // target does not need a ChordRest at the mouse position.
    if (!dragPositionToMeasure(position, &score, &measure, &staff)
        || !measure || staff >= score.nstaves() || !measure->visible(staff)) return {};
    const auto* system = measure->system();
    const auto* page = system ? system->page() : nullptr;
    if (!page || !page->ldata()->bbox().contains(position - page->pos())) return {};

    const auto bounds = measure->canvasBoundingRect();
    if (position.x() < bounds.left() || position.x() > bounds.right()) return {};
    // Accept the space between visible staves, but not the title frame or
    // arbitrary blank space above or below a system.
    const auto margin = measure->spatium() * 2.0;
    for (staff_idx_t i = 0; i < score.nstaves(); ++i) {
        const auto* staffLayout = system->staff(i);
        if (!staffLayout || !staffLayout->show() || !score.staff(i)->show()) continue;
        if (position.y() < staffLayout->bbox().top() + system->canvasPos().y() - margin) return {};
        break;
    }
    for (size_t i = score.nstaves(); i > 0; --i) {
        const auto* staffLayout = system->staff(i - 1);
        if (!staffLayout || !staffLayout->show() || !score.staff(i - 1)->show()) continue;
        if (position.y() > staffLayout->bbox().bottom() + system->canvasPos().y() + margin) return {};
        break;
    }
    return true;
}

std::optional<CopyArea> measureAlignedCopyTargetAt(const Score& score, const CopyArea& source,
                                                   const muse::PointF& position, CopyAlignment alignment)
{
    Measure* measure = nullptr;
    staff_idx_t staff = muse::nidx;
    if (!measureAndStaffAt(score, position, measure, staff)) return {};
    return measureAlignedCopyTarget(score, source, measure->tick(), staff, alignment);
}

std::optional<CopyArea> nativeCopyableRange(const mu::notation::INotationPtr& notation, CopyAlignment alignment)
{
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    const auto undo = notation ? notation->undoStack() : nullptr;
    const auto elements = notation ? notation->elements() : nullptr;
    const auto* score = elements ? elements->msScore() : nullptr;
    if (!range || !selection->canCopy() || !score || score->readOnly() || !undo || undo->isLocked()
        || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return {};
    const auto from = range->startTick(), to = range->endTick();
    const auto first = range->startStaffIndex(), last = range->endStaffIndex();
    if (last <= first || last - first > 16) return {};
    const CopyArea area{from, to - from, first, last - first};
    if (!inScore(area, score->endTick(), score->nstaves())) return {};
    const auto* measure = score->tick2measure(from);
    if (!measure || (alignment == CopyAlignment::WholeMeasures && measure->tick() != from)) return {};
    for (int i = 0; measure && i < 128; ++i, measure = measure->nextMeasure()) {
        if (measure->endTick() < to) continue;
        if (alignment == CopyAlignment::WholeMeasures && measure->endTick() != to) return {};
        return area;
    }
    return {};
}

std::optional<CopyArea> nativeAlignedCopyTargetAt(const Score& score, const CopyArea& source,
                                                  const muse::PointF& position, bool allowOverlap)
{
    if (!inScore(source, score.endTick(), score.nstaves())) return {};
    Measure* measure = nullptr;
    staff_idx_t staff = muse::nidx;
    if (!measureAndStaffAt(score, position, measure, staff)) return {};
    const auto* first = score.tick2measure(source.tick);
    if (!first) return {};
    const auto tick = measure->tick() + (source.tick - first->tick());
    // Stock can fall back to the clicked segment when the offset won't fit.
    // The aligned gesture must never silently use a different start tick.
    if (tick >= measure->endTick()) return {};
    const CopyArea target{tick, source.length, staff, source.staves};
    if (!fitsCopyTarget(source, target, score.endTick(), score.nstaves(), allowOverlap)) return {};
    for (int i = 0; measure && i < 128; ++i, measure = measure->nextMeasure()) {
        if (measure->endTick() >= target.tick + target.length) return target;
    }
    return {};
}

bool dropNativeAlignedCopy(const mu::notation::INotationPtr& notation, const CopyArea& source,
                           const CopyArea& target, const muse::PointF& position, CopyAlignment alignment, bool allowOverlap)
{
    if (nativeCopyableRange(notation, alignment) != std::optional(source)) return false;
    const auto* score = notation->elements()->msScore();
    if (nativeAlignedCopyTargetAt(*score, source, position, allowOverlap) != std::optional(target)) return false;
    if (alignment == CopyAlignment::WholeMeasures) {
        const auto* end = score->tick2measure(target.tick + target.length - Fraction::fromTicks(1));
        if (!end || end->endTick() != target.tick + target.length) return false;
    }
    const auto interaction = notation->interaction();
    // Snapshot the complete source before native paste can replace any part of
    // it. Overlap is safe for an explicitly authorized copy, never a move.
    const auto data = interaction->selection()->mimeData();
    constexpr size_t MAX_BYTES = 16 * 1024 * 1024;
    if (data.empty() || data.size() > MAX_BYTES
        || !interaction->startDropRange(source.tick, source.length, source.staff, source.staves, true)) return false;
    // Do not call updateDropRange: there is no native drag preview to render.
    // dropRange resolves the same anchors and owns the undo transaction.
    if (interaction->dropRange(data.toQByteArrayNoCopy(), position, false)) return true;
    // A native early return may leave an armed drop. endDrop is idempotent.
    interaction->endDrop();
    return false;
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
                      const CopyArea& firstTarget, const muse::ByteArray& data, CopyDirection direction, int count,
                      bool createPartialStart = false)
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
        if (!createPartialStart && (!start || start->tick() != area.tick)) {
            return false;
        }
        for (auto staff = area.staff; staff < area.staff + area.staves; ++staff) {
            if (start && start->tick() == area.tick
                && (start->isTupletSubdivisionOnStaff(staff) || start->isInsideTupletOnStaff(staff))) {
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

    undo.prepareChanges(createPartialStart ? muse::TranslatableString("undoableAction", "Copy range")
                                            : muse::TranslatableString("reprise/shortcuts", "Paste multiple copies"));
    auto* transaction = score.transactionManager()->currentTransaction();
    if (!transaction) {
        undo.rollbackChanges();
        return false;
    }
    for (const CopyArea& area : *targets) {
        // Re-resolve the segment: an earlier paste may have rebuilt adjacent segments.
        Segment* start = score.tick2segment(area.tick, false, SegmentType::ChordRest);
        if (createPartialStart && (!start || start->tick() != area.tick)) {
            auto* measure = score.tick2measure(area.tick);
            if (measure) start = measure->undoGetSegment(SegmentType::ChordRest, area.tick);
        }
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

bool pasteMeasureAlignedCopy(Score& score, mu::notation::INotationUndoStack& undo, const CopyArea& source,
                             const CopyArea& target, const muse::ByteArray& data)
{
    auto* measure = score.tick2measure(target.tick);
    if (!measure || measureAlignedCopyTarget(score, source, measure->tick(), target.staff,
                                             CopyAlignment::PreserveBeatOffsets) != std::optional(target)) return false;
    return pasteImpl(score, undo, source, target, data, CopyDirection::AcrossMeasures, 1,
                     !measureBoundariesMatch(score, source, target));
}

}

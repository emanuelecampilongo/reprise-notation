// SPDX-License-Identifier: GPL-3.0-only
#include "notationanchors.h"
#include "chordmarkings.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <limits>

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/letring.h"
#include "engraving/dom/palmmute.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/vibrato.h"
#include "engraving/dom/trill.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/system.h"
#include "engraving/editing/editslur.h"
#include "engraving/editing/navigation.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/editspanner.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationundostack.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace reprise {
NotationAnchors::NotationAnchors(IControlledView& view, const INotationConfiguration& configuration)
    : m_view(view), m_configuration(configuration)
{
}

void NotationAnchors::begin(const INotationPtr& notation, std::function<void()> onInvalidated)
{
    clear();
    if (notation && notation->interaction() == m_view.notationInteraction()) {
        m_notation = notation;
        m_undoIndex = notation->undoStack()->currentStateIndex();
        m_changes = notation->undoStack()->changesChannel();
        m_changes.onReceive(this, [this, onInvalidated = std::move(onInvalidated)](const ScoreChanges&) {
            m_notation.reset();
            ++m_generation;
            if (onInvalidated) {
                onInvalidated();
            }
        });
    }
}

void NotationAnchors::clear()
{
    m_changes.disconnect(this);
    m_notation.reset();
    ++m_generation;
}

INotationPtr NotationAnchors::activeNotation() const
{
    const auto notation = m_notation.lock();
    if (!notation || notation->interaction() != m_view.notationInteraction()
        || m_undoIndex != notation->undoStack()->currentStateIndex()) {
        return {};
    }
    const Score* score = notation->elements()->msScore();
    return score && !score->readOnly() && !score->undoStack()->hasActiveTransaction() ? notation : nullptr;
}

std::optional<NotationAnchors::ChordAnchor> NotationAnchors::hitChord(const QPointF& viewPosition) const
{
    return hitRhythm(viewPosition, m_configuration.selectionProximity() * 0.5, false);
}

std::optional<NotationAnchors::RhythmAnchor> NotationAnchors::hitRhythm(const QPointF& viewPosition, qreal radiusInViewPixels,
                                                                    bool includeRests) const
{
    const auto notation = activeNotation();
    const double scale = m_view.currentScaling();
    if (!notation || scale <= 0.0 || !std::isfinite(scale) || !qIsFinite(radiusInViewPixels)
        || radiusInViewPixels < 0 || !qIsFinite(viewPosition.x()) || !qIsFinite(viewPosition.y())) {
        return {};
    }

    const auto logicalPos = m_view.toLogical(viewPosition);
    // Bound the generic hit-test resource usage, not the plugin's normal snap threshold.
    const float width = static_cast<float>(std::min(qreal(64), radiusInViewPixels) / scale);
    const auto hits = notation->interaction()->hitElements(logicalPos, width);
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        const auto* element = *it;
        if (!element) {
            continue;
        }
        const Note* note = element->isNote() ? toNote(element) : nullptr;
        const ChordRest* rhythm = note ? note->chord() : (element->isChordRest() ? toChordRest(element) : nullptr);
        if (!rhythm || rhythm->isMMRest() || (rhythm->isChord() && toChord(rhythm)->isGrace())
            || (!includeRests && !rhythm->isChord()) || rhythm->score() != notation->elements()->msScore()) {
            continue;
        }
        RhythmAnchor anchor;
        anchor.m_tick = rhythm->tick();
        anchor.m_track = rhythm->track();
        anchor.m_identity = rhythm;
        anchor.m_noteIdentity = note; // The visual fallback below is never an exact note hit.
        const Note* anchorNote = note ? note : (rhythm->isChord() ? toChord(rhythm)->upNote() : nullptr);
        anchor.m_position = anchorNote ? anchorNote->canvasPos() : rhythm->canvasPos();
        anchor.m_generation = m_generation;
        return anchor;
    }
    return {};
}

Note* NotationAnchors::findExactNotehead(Score& score, const muse::PointF& point,
                                         const std::vector<EngravingItem*>& hits,
                                         std::optional<voice_idx_t> preferredVoice)
{
    if (!qIsFinite(point.x()) || !qIsFinite(point.y())) return nullptr;
    Note* best = nullptr;
    double bestDistance = std::numeric_limits<double>::infinity();
    const auto consider = [&](Note* note) {
        if (!note || !note->visible() || !note->selectable() || !note->isInteractionAvailable()
            || note->score() != &score || !note->staffType() || note->staffType()->group() != StaffGroup::STANDARD) return;
        const auto* chord = note->chord();
        if (!chord || chord->isGrace() || !chord->visible() || !chord->measure()
            || !chord->measure()->visible(chord->staffIdx()) || !chord->segment() || !chord->segment()->enabled()
            || chord->segment()->element(chord->track()) != chord) return;
        const auto box = note->canvasBoundingRect();
        if (!box.contains(point)) return;
        // Adjacent/displaced seconds and overlapping voices can both intersect
        // the point. Pick the printed head nearest its own center; the active
        // voice resolves coincident heads, otherwise preserve native ordering.
        const auto center = box.center();
        const double dx = center.x() - point.x();
        const double dy = center.y() - point.y();
        const double distance = dx * dx + dy * dy;
        const bool closer = distance < bestDistance;
        const bool preferredTie = best && preferredVoice && qFuzzyCompare(distance + 1.0, bestDistance + 1.0)
            && note->voice() == *preferredVoice && best->voice() != *preferredVoice;
        if (!best || closer || preferredTie) {
            best = note;
            bestDistance = distance;
        }
    };
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        if (*it && (*it)->isNote()) consider(toNote(*it));
        else if (*it && (*it)->isChord()) {
            for (auto* note : toChord(*it)->notes()) consider(note);
        }
    }
    // A native hit-shape search can omit a head's bounding-box edge when
    // another item has a hit at that point. Inspect only the printed heads of
    // this measure, never snap an empty position to a neighbouring onset.
    auto* mb = score.searchMeasureBase(point, true);
    auto* measure = mb && mb->isMeasure() ? toMeasure(mb) : nullptr;
    if (measure && !measure->isMMRest()) {
        for (auto* at = measure->first(SegmentType::ChordRest); at; at = at->next(SegmentType::ChordRest)) {
            if (!at->enabled()) continue;
            for (track_idx_t track = 0; track < score.ntracks(); ++track) {
                auto* item = at->element(track);
                if (!item || !item->isChord()) continue;
                for (auto* note : toChord(item)->notes()) consider(note);
            }
        }
    }
    return best;
}

std::optional<NotationAnchors::RhythmAnchor> NotationAnchors::hitExactNotehead(const QPointF& viewPosition) const
{
    const auto notation = activeNotation();
    const double scale = m_view.currentScaling();
    if (!notation || !qIsFinite(scale) || scale <= 0.0
        || !qIsFinite(viewPosition.x()) || !qIsFinite(viewPosition.y())) return {};
    auto* score = notation->elements()->msScore();
    const auto point = m_view.toLogical(viewPosition);
    const auto hits = notation->interaction()->hitElements(point, static_cast<float>(std::min(qreal(1.0) / scale, qreal(64.0))));
    const auto& cursor = score->inputState();
    const auto voice = cursor.noteEntryMode() && cursor.isValid() ? std::optional<voice_idx_t>(cursor.voice()) : std::nullopt;
    auto* note = findExactNotehead(*score, point, hits, voice);
    if (!note) return {};
    auto* chord = note->chord();
    RhythmAnchor anchor;
    anchor.m_tick = chord->tick();
    anchor.m_track = chord->track();
    anchor.m_identity = chord;
    anchor.m_noteIdentity = note;
    anchor.m_position = note->canvasPos();
    anchor.m_generation = m_generation;
    return anchor;
}

std::optional<NotationAnchors::RhythmAnchor> NotationAnchors::nextRhythm(const RhythmAnchor& from, bool includeRests) const
{
    const auto* start = resolve(from);
    if (!start || (!includeRests && !start->isChord())) return {};
    const auto* next = Navigation::nextChordRest(start, { .skipGrace = true, .skipMeasureRepeatRests = false, .disableOverRepeats = true });
    if (!next || next->score() != start->score() || next->track() != start->track()
        || next->tick() <= start->tick() || next->isMMRest() || (!includeRests && !next->isChord())) return {};
    RhythmAnchor anchor;
    anchor.m_tick = next->tick();
    anchor.m_track = next->track();
    anchor.m_identity = next;
    anchor.m_position = next->canvasPos();
    anchor.m_generation = m_generation;
    return anchor;
}

std::optional<NotationAnchors::OnsetAnchor> NotationAnchors::hitOnset(const QPointF& viewPosition) const
{
    const auto notation = activeNotation();
    if (!notation || !std::isfinite(viewPosition.x()) || !std::isfinite(viewPosition.y())) {
        return {};
    }
    const auto point = m_view.toLogical(viewPosition);
    if (!std::isfinite(point.x()) || !std::isfinite(point.y())) {
        return {};
    }
    const auto* score = notation->elements()->msScore();
    staff_idx_t staff = muse::nidx;
    const auto* measure = score->pos2measure(point, &staff, nullptr, nullptr, nullptr);
    if (!measure || measure->isMMRest() || staff >= score->nstaves() || !measure->visible(staff)) {
        return {};
    }
    const auto* system = measure->system();
    const auto* systemStaff = system ? system->staff(staff) : nullptr;
    if (!systemStaff) {
        return {};
    }
    const auto rect = systemStaff->bbox().translated(system->canvasPos());
    const auto measureRect = measure->canvasBoundingRect();
    const auto margin = measure->spatium() * 2.0;
    if (point.x() < measureRect.left() || point.x() > measureRect.right()
        || point.y() < rect.top() - margin || point.y() > rect.bottom() + margin) {
        return {};
    }

    const Segment* nearest = nullptr;
    double distance = 0;
    for (auto* segment = measure->first(SegmentType::ChordRest); segment; segment = segment->next(SegmentType::ChordRest)) {
        if (!segment->enabled()) {
            continue;
        }
        const double separation = std::abs(segment->canvasPos().x() - point.x());
        if (!nearest || separation < distance) {
            nearest = segment;
            distance = separation;
        }
    }
    if (!nearest) {
        return {};
    }
    OnsetAnchor anchor;
    anchor.m_staff = staff;
    anchor.m_tick = nearest->tick();
    anchor.m_identity = nearest;
    anchor.m_generation = m_generation;
    return anchor;
}

std::optional<NotationAnchors::RhythmAnchor> NotationAnchors::hitStaffMeasureRhythm(const QPointF& viewPosition) const
{
    const auto onset = hitOnset(viewPosition);
    const auto* segment = onset ? resolveOnset(*onset) : nullptr;
    const auto* measure = segment ? segment->measure() : nullptr;
    if (!measure) return {};
    const auto point = m_view.toLogical(viewPosition);
    const ChordRest* nearest = nullptr;
    double distance = 0;
    for (auto* at = measure->first(SegmentType::ChordRest); at; at = at->next(SegmentType::ChordRest)) {
        if (!at->enabled()) continue;
        for (auto track = onset->staff() * VOICES; track < (onset->staff() + 1) * VOICES; ++track) {
            const auto* item = at->element(track);
            if (!item || !item->isChordRest() || item->isMMRest() || (item->isChord() && toChord(item)->isGrace())) continue;
            const auto separation = std::abs(at->canvasPos().x() - point.x());
            if (!nearest || separation < distance) {
                nearest = toChordRest(item);
                distance = separation;
            }
        }
    }
    if (!nearest) return {};
    RhythmAnchor anchor;
    anchor.m_tick = nearest->tick();
    anchor.m_track = nearest->track();
    anchor.m_identity = nearest;
    anchor.m_position = nearest->canvasPos();
    anchor.m_generation = m_generation;
    return anchor;
}

std::optional<NotationAnchors::RhythmAnchor> NotationAnchors::hitChordAtInputColumn(const QPointF& viewPosition, voice_idx_t voice, qreal maxStaffSpaces) const
{
    const auto notation = activeNotation();
    if (!notation) return {};
    const auto hit = findChordAtInputColumn(*notation->elements()->msScore(), m_view.toLogical(viewPosition), voice, maxStaffSpaces);
    if (!hit) return {};
    const auto* chord = hit->chord;
    RhythmAnchor anchor;
    anchor.m_tick = chord->tick();
    anchor.m_track = chord->track();
    anchor.m_identity = chord;
    anchor.m_position = chord->upNote()->canvasPos();
    anchor.m_generation = m_generation;
    return anchor;
}

std::optional<NotationAnchors::ChordColumnHit> NotationAnchors::findChordAtInputColumn(
    Score& nativeScore, const muse::PointF& point, voice_idx_t voice, qreal maxStaffSpaces)
{
    if (voice >= VOICES || !qIsFinite(point.x()) || !qIsFinite(point.y())
        || !qIsFinite(maxStaffSpaces) || maxStaffSpaces < 0.25 || maxStaffSpaces > 4.0) return {};
    auto* score = &nativeScore;
    // Resolve the visible staff and actual notehead columns independently of
    // the current input cursor. Native insertion intentionally prefers that
    // cursor's staff and the segment origin rather than the printed head.
    staff_idx_t staffIndex = muse::nidx;
    const auto* measure = score->pos2measure(point, &staffIndex, nullptr, nullptr, nullptr);
    if (!measure || measure->isMMRest() || staffIndex >= score->nstaves()
        || !measure->visible(staffIndex)) return {};
    const auto measureRect = measure->canvasBoundingRect();
    if (point.x() < measureRect.left() || point.x() > measureRect.right()) return {};
    const auto track = staffIndex * VOICES + voice;
    const ChordRest* nearest = nullptr;
    double nearestCenter = 0.0;
    double distance = std::numeric_limits<double>::infinity();
    for (auto* at = measure->first(SegmentType::ChordRest); at; at = at->next(SegmentType::ChordRest)) {
        const auto* item = at->element(track);
        if (!at->enabled() || !item || !item->isChordRest() || !item->visible()) continue;
        const auto* entry = toChordRest(item);
        double centerX = entry->canvasBoundingRect().center().x();
        double dx = std::abs(centerX - point.x());
        if (entry->isChord()) {
            const auto* candidate = toChord(entry);
            if (candidate->isGrace()) continue;
            dx = std::numeric_limits<double>::infinity();
            for (const auto* note : candidate->notes()) {
                const double x = note->canvasBoundingRect().center().x();
                if (note->visible() && std::abs(x - point.x()) < dx) {
                    dx = std::abs(x - point.x());
                    centerX = x;
                }
            }
        }
        // A rest is a barrier: don't jump to a neighbouring chord.
        if (dx <= distance) { nearest = entry; distance = dx; nearestCenter = centerX; }
    }
    if (!nearest || !nearest->isChord() || !std::isfinite(distance)) return {};
    const auto* chord = toChord(nearest);
    const auto* staff = chord->staff();
    if (!staff || !staff->part() || !staff->part()->instrument(chord->tick())
        || staff->part()->instrument(chord->tick())->useDrumset()
        || staff->staffType(chord->tick())->group() != StaffGroup::STANDARD || !chord->upNote()
        || chord->staffMove() || chord->part()->isSharedPart()) return {};
    if (distance > chord->spatium() * maxStaffSpaces) return {};
    return ChordColumnHit{chord, nearestCenter};
}

const Segment* NotationAnchors::resolveOnset(const OnsetAnchor& anchor) const
{
    const auto notation = activeNotation();
    if (!notation || anchor.m_generation != m_generation) {
        return nullptr;
    }
    const auto* score = notation->elements()->msScore();
    // Only the original on-score segment is valid for this lease.
    const auto* segment = score->tick2segment(anchor.m_tick, true, SegmentType::ChordRest);
    return segment && segment == anchor.m_identity && segment->enabled() ? segment : nullptr;
}

ChordRest* NotationAnchors::resolve(const RhythmAnchor& anchor) const
{
    const auto notation = activeNotation();
    if (!notation || anchor.m_generation != m_generation) {
        return nullptr;
    }
    Score* score = notation->elements()->msScore();
    const Segment* segment = score->tick2segment(anchor.m_tick, true, SegmentType::ChordRest);
    EngravingItem* item = segment ? segment->element(anchor.m_track) : nullptr;
    return item && item == anchor.m_identity && item->isChordRest() ? toChordRest(item) : nullptr;
}

bool NotationAnchors::isValid(const RhythmAnchor& anchor) const
{
    return resolve(anchor) != nullptr;
}

std::optional<NotationAnchors::Relation> NotationAnchors::relation(const RhythmAnchor& from, const RhythmAnchor& to) const
{
    const auto* start = resolve(from);
    const auto* end = resolve(to);
    if (!start || !end) {
        return {};
    }
    const auto* startMeasure = start->findMeasure();
    const auto* endMeasure = end->findMeasure();
    return Relation { start->tick() < end->tick(), start->track() == end->track(),
                      track2staff(start->track()) == track2staff(end->track()),
                      startMeasure && endMeasure && startMeasure->system() && startMeasure->system() == endMeasure->system() };
}

size_t NotationAnchors::copyMarkings(const ChordAnchor& from, const ChordAnchor& to, MarkFamilies families)
{
    const auto notation = activeNotation();
    auto* source = resolve(from);
    auto* target = resolve(to);
    if (!notation || !source || !target || !source->isChord() || !target->isChord()) {
        return 0;
    }
    const auto interaction = notation->interaction();
    if (m_view.isNoteEnterMode() || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        return 0;
    }
    return copyChordMarkings(*toChord(source), *toChord(target), *notation->undoStack(), families);
}

bool NotationAnchors::addSlur(const ChordAnchor& from, const ChordAnchor& to)
{
    return addSpan(SpanKind::Slur, from, to);
}

Note* NotationAnchors::resolveExactNote(const RhythmAnchor& anchor) const
{
    auto* rhythm = resolve(anchor);
    if (!rhythm || !rhythm->isChord() || !anchor.m_noteIdentity) return nullptr;
    const auto& notes = toChord(rhythm)->notes();
    const auto found = std::find(notes.cbegin(), notes.cend(), anchor.m_noteIdentity);
    return found == notes.cend() ? nullptr : *found;
}

bool NotationAnchors::addSpan(SpanKind kind, const RhythmAnchor& from, const RhythmAnchor& to)
{
    const auto notation = activeNotation();
    auto* start = resolve(from);
    auto* end = resolve(to);
    if (!notation || !start || !end || start->tick() >= end->tick()
        || track2staff(start->track()) != track2staff(end->track())) {
        return false;
    }
    auto* score = notation->elements()->msScore();
    auto undoStack = notation->undoStack();
    if (undoStack->isLocked() || !start->segment() || !end->segment()) {
        return false;
    }
    const auto oldIndex = undoStack->currentStateIndex();
    switch (kind) {
    case SpanKind::Slur:
        undoStack->transaction(muse::TranslatableString("reprise", "Add slur"), [&](Transaction& transaction) {
            EditSlur::addSlur(transaction, score, start, end, nullptr);
        });
        break;
    case SpanKind::OctaveAbove:
    case SpanKind::OctaveBelow:
    case SpanKind::FifteenthAbove:
    case SpanKind::FifteenthBelow:
    case SpanKind::TwentySecondAbove:
    case SpanKind::TwentySecondBelow:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add ottava"), [&](Transaction& transaction) {
            auto* span = Factory::createOttava(score->dummy());
            auto type = OttavaType::OTTAVA_8VA;
            switch (kind) {
            case SpanKind::OctaveAbove: type = OttavaType::OTTAVA_8VA; break;
            case SpanKind::OctaveBelow: type = OttavaType::OTTAVA_8VB; break;
            case SpanKind::FifteenthAbove: type = OttavaType::OTTAVA_15MA; break;
            case SpanKind::FifteenthBelow: type = OttavaType::OTTAVA_15MB; break;
            case SpanKind::TwentySecondAbove: type = OttavaType::OTTAVA_22MA; break;
            case SpanKind::TwentySecondBelow: type = OttavaType::OTTAVA_22MB; break;
            default: break;
            }
            span->setOttavaType(type);
            EditSpanner::addSpanner(transaction, score, span, track2staff(start->track()), start->segment(), end->segment());
        });
        break;
    case SpanKind::Trill:
    case SpanKind::UpPrall:
    case SpanKind::DownPrall:
    case SpanKind::PrallPrall:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add trill"), [&](Transaction& transaction) {
            auto* span = Factory::createTrill(score->dummy());
            auto type = TrillType::TRILL_LINE;
            switch (kind) {
            case SpanKind::Trill: type = TrillType::TRILL_LINE; break;
            case SpanKind::UpPrall: type = TrillType::UPPRALL_LINE; break;
            case SpanKind::DownPrall: type = TrillType::DOWNPRALL_LINE; break;
            case SpanKind::PrallPrall: type = TrillType::PRALLPRALL_LINE; break;
            default: break;
            }
            span->setTrillType(type);
            EditSpanner::addSpanner(transaction, score, span, track2staff(start->track()), start->segment(), end->segment());
        });
        break;
    case SpanKind::Glissando:
    case SpanKind::WavyGlissando: {
        auto* startNote = resolveExactNote(from);
        auto* endNote = resolveExactNote(to);
        if (!startNote || !endNote || startNote->track() != endNote->track()) return false;
        auto drop = std::unique_ptr<Glissando>(Factory::createGlissando(score->dummy()));
        drop->setGlissandoType(kind == SpanKind::Glissando ? GlissandoType::STRAIGHT : GlissandoType::WAVY);
        // An explicitly requested line variant must survive style refreshes.
        drop->setPropertyFlags(Pid::GLISS_TYPE, PropertyFlags::UNSTYLED);
        drop->setEndElement(endNote);
        drop->styleChanged();
        EditData data;
        data.dropElement = drop.get();
        if (!startNote->acceptDrop(data)) return false;
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add glissando"), [&](Transaction& transaction) {
            data.dropElement = drop.release(); // Native note drop takes ownership.
            startNote->drop(transaction, data);
        });
        break;
    }
    case SpanKind::Pedal:
    case SpanKind::PedalStar:
    case SpanKind::PedalHooks:
    case SpanKind::PedalEndAngle:
    case SpanKind::PedalAngles:
    case SpanKind::PedalStartAngle:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add pedal line"), [&](Transaction& transaction) {
            auto* span = Factory::createPedal(score->dummy());
            auto begin = HookType::NONE;
            auto finish = HookType::HOOK_90;
            switch (kind) {
            case SpanKind::PedalStar: begin = HookType::NONE; finish = HookType::ROSETTE; break;
            case SpanKind::PedalHooks: begin = HookType::HOOK_90; finish = HookType::HOOK_90; break;
            case SpanKind::PedalEndAngle: begin = HookType::HOOK_90; finish = HookType::HOOK_45; break;
            case SpanKind::PedalAngles: begin = HookType::HOOK_45; finish = HookType::HOOK_45; break;
            case SpanKind::PedalStartAngle: begin = HookType::HOOK_45; finish = HookType::HOOK_90; break;
            default: break;
            }
            span->setLineVisible(kind != SpanKind::PedalStar);
            span->setBeginHookType(begin);
            span->setEndHookType(finish);
            span->setBeginText(span->propertyDefault(Pid::BEGIN_TEXT).value<muse::String>());
            span->setContinueText(span->propertyDefault(Pid::CONTINUE_TEXT).value<muse::String>());
            span->setEndText(span->propertyDefault(Pid::END_TEXT).value<muse::String>());
            EditSpanner::addSpanner(transaction, score, span, track2staff(start->track()), start->segment(), end->segment());
        });
        break;
    case SpanKind::GuitarVibrato:
    case SpanKind::GuitarVibratoWide:
    case SpanKind::SawtoothVibrato:
    case SpanKind::SawtoothVibratoWide:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add vibrato"), [&](Transaction& transaction) {
            auto* span = Factory::createVibrato(score->dummy());
            auto type = VibratoType::GUITAR_VIBRATO;
            switch (kind) {
            case SpanKind::GuitarVibratoWide: type = VibratoType::GUITAR_VIBRATO_WIDE; break;
            case SpanKind::SawtoothVibrato: type = VibratoType::VIBRATO_SAWTOOTH; break;
            case SpanKind::SawtoothVibratoWide: type = VibratoType::VIBRATO_SAWTOOTH_WIDE; break;
            default: break;
            }
            span->setVibratoType(type);
            EditSpanner::addSpanner(transaction, score, span, track2staff(start->track()), start->segment(), end->segment());
        });
        break;
    case SpanKind::LetRing:
    case SpanKind::PalmMute:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add playing technique line"), [&](Transaction& transaction) {
            Spanner* span = kind == SpanKind::LetRing
                            ? static_cast<Spanner*>(Factory::createLetRing(score->dummy()))
                            : static_cast<Spanner*>(Factory::createPalmMute(score->dummy()));
            EditSpanner::addSpanner(transaction, score, span, track2staff(start->track()), start->segment(), end->segment());
        });
        break;
    case SpanKind::StaffLine:
    case SpanKind::SystemLine:
    case SpanKind::PlainLine:
    case SpanKind::RightArrow:
    case SpanKind::LeftArrow:
    case SpanKind::BarreLine:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add line"), [&](Transaction& transaction) {
            auto* span = Factory::createTextLine(score->dummy());
            const bool system = kind == SpanKind::SystemLine;
            if (system) { span->setSystemFlag(true); span->initStyle(); }
            const bool diagonal = kind == SpanKind::PlainLine || kind == SpanKind::RightArrow || kind == SpanKind::LeftArrow;
            span->setDiagonal(diagonal);
            span->setBeginHookType(kind == SpanKind::LeftArrow ? HookType::ARROW : HookType::NONE);
            span->setEndHookType(kind == SpanKind::RightArrow ? HookType::ARROW : diagonal ? HookType::NONE : HookType::HOOK_90);
            if (kind == SpanKind::BarreLine) span->setBeginText(u"VII");
            else if (system) span->setBeginText(u"System");
            else if (kind == SpanKind::StaffLine) span->setBeginText(u"Staff");
            EditSpanner::addSpanner(transaction, score, span, system ? 0 : track2staff(start->track()),
                                    start->segment(), end->segment());
        });
        break;
    case SpanKind::Ritardando:
    case SpanKind::Rallentando:
    case SpanKind::Accelerando:
    case SpanKind::Allargando:
    case SpanKind::Calando:
    case SpanKind::Lentando:
    case SpanKind::Morendo:
    case SpanKind::Precipitando:
    case SpanKind::Smorzando:
    case SpanKind::Sostenuto:
    case SpanKind::Stringendo:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add gradual tempo change"), [&](Transaction& transaction) {
            auto* span = Factory::createGradualTempoChange(score->dummy());
            auto type = GradualTempoChangeType::Undefined;
            const char* text = "";
            switch (kind) {
            case SpanKind::Ritardando: type = GradualTempoChangeType::Ritardando; text = "rit."; break;
            case SpanKind::Rallentando: type = GradualTempoChangeType::Rallentando; text = "rall."; break;
            case SpanKind::Accelerando: type = GradualTempoChangeType::Accelerando; text = "accel."; break;
            case SpanKind::Allargando: type = GradualTempoChangeType::Allargando; text = "allarg."; break;
            case SpanKind::Calando: type = GradualTempoChangeType::Calando; text = "calando"; break;
            case SpanKind::Lentando: type = GradualTempoChangeType::Lentando; text = "lentando"; break;
            case SpanKind::Morendo: type = GradualTempoChangeType::Morendo; text = "morendo"; break;
            case SpanKind::Precipitando: type = GradualTempoChangeType::Precipitando; text = "precipitando"; break;
            case SpanKind::Smorzando: type = GradualTempoChangeType::Smorzando; text = "smorz."; break;
            case SpanKind::Sostenuto: type = GradualTempoChangeType::Sostenuto; text = "sost."; break;
            case SpanKind::Stringendo: type = GradualTempoChangeType::Stringendo; text = "string."; break;
            default: break;
            }
            const auto mark = muse::String::fromUtf8(text);
            span->setTempoChangeType(type);
            span->setBeginText(mark);
            span->setContinueText(muse::String(u"(%1)").arg(mark));
            EditSpanner::addSpanner(transaction, score, span, 0, start->segment(), end->segment());
        });
        break;
    case SpanKind::Crescendo:
    case SpanKind::Diminuendo:
    case SpanKind::CrescendoLine:
    case SpanKind::DiminuendoLine:
        undoStack->transaction(muse::TranslatableString("undoableAction", "Add hairpin"), [&](Transaction& transaction) {
            auto* span = Factory::createHairpin(score->dummy());
            auto type = HairpinType::CRESC_HAIRPIN;
            if (kind == SpanKind::Diminuendo) type = HairpinType::DIM_HAIRPIN;
            else if (kind == SpanKind::CrescendoLine) type = HairpinType::CRESC_LINE;
            else if (kind == SpanKind::DiminuendoLine) type = HairpinType::DIM_LINE;
            span->setHairpinType(type);
            EditSpanner::addSpanner(transaction, score, span, track2staff(start->track()), start->segment(), end->segment());
        });
        break;
    }
    return undoStack->currentStateIndex() != oldIndex;
}
}

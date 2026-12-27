// SPDX-License-Identifier: GPL-3.0-only
#include "staffnotationedits.h"
#include "stockpaletteicons.h"
#include "durationreflow.h"
#include "boundedstaffcopy.h"
#include "engraving/dom/mscore.h"
#include "typedtempo.h"
#include "anchoredmark.h"
#include "onsetaudition.h"
#include "audio/main/iplayback.h"
#include "modularity/ioc.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/rest.h"
#include "notation/imasternotation.h"
#include "notation/inotationplayback.h"
#include "repeatendingedits.h"
#include "repeatnavigation.h"
#include "engraving/dom/volta.h"
#include "boundedmeteredit.h"
#include "boundedkeyedit.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/timesig.h"
#ifdef REPRISE_HAVE_STOCK_PALETTE
#include "palette/widgets/scopedtimeeditor.h"
#endif

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include "engraving/dom/key.h"
#include "engraving/dom/masterscore.h"
#include "engraving/editing/editkeysig.h"

#include "async/asyncable.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/cleflist.h"
#include "engraving/dom/part.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/editing/editclef.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/types/typesconv.h"
#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace reprise {
namespace {
bool idleForSelectionEditor(const INotationInteraction& interaction, const EngravingItem& element, bool allowSpannerGrips)
{
    const auto* score = element.score();
    if (!score || score->readOnly() || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || interaction.isTextEditingStarted() || interaction.isDragStarted()) {
        return false;
    }
    const bool grips = interaction.isGripEditStarted();
    // Selecting a line segment installs its grips immediately. This is not
    // a drag or text edit and should not block an editor for that line.
    if (allowSpannerGrips && element.isSpannerSegment() && grips) {
        return true;
    }
    return !interaction.isEditingElement() && !grips;
}
struct MeterSelection {
    Fraction start;
    Fraction end;
    staff_idx_t firstStaff = muse::nidx;
    staff_idx_t endStaff = muse::nidx;
    int count = 0;
    bool operator==(const MeterSelection&) const = default;
};

std::optional<MeterSelection> markRange(const INotationPtr& notation)
{
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    const auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!range || !score || !score->isMaster() || !score->masterScore()->excerpts().empty() || score->readOnly()
        || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return {};
    const auto first = range->startTick();
    const auto last = range->endTick();
    const auto staff = range->startStaffIndex();
    const auto endStaff = range->endStaffIndex();
    if (first < Fraction() || last <= first || last > score->endTick() || staff >= endStaff || endStaff > score->nstaves()
        || endStaff - staff > 16) return {};
    const auto* measure = score->tick2measure(first);
    int count = 0;
    for (; measure && measure->tick() < last; measure = measure->nextMeasure()) {
        if (++count > 128 || measure->isMMRest() || measure->coveringMMRestOrThis() != measure) return {};
    }
    return count ? std::optional(MeterSelection{first,last,staff,endStaff,count}) : std::nullopt;
}

std::vector<ChordRest*> annotationTargets(const INotationPtr& notation, const std::optional<MeterSelection>& span)
{
    std::vector<ChordRest*> result;
    if (!notation) return result;
    const auto interaction = notation->interaction();
    const auto selection = interaction ? interaction->selection() : nullptr;
    auto* score = notation->elements()->msScore();
    if (!selection || !score || !score->isMaster() || !score->masterScore()->excerpts().empty()) return result;
    if (span) {
        const auto staffCount = span->endStaff - span->firstStaff;
        result.reserve(staffCount);
        std::vector<bool> seen(staffCount, false);
        auto* measure = score->tick2measure(span->start);
        for (; measure && measure->tick() < span->end; measure = measure->nextMeasure()) {
            for (auto* seg = measure->first(SegmentType::ChordRest); seg && seg->tick() < span->end;
                 seg = seg->next(SegmentType::ChordRest)) {
                if (seg->tick() < span->start) continue;
                for (auto staff = span->firstStaff; staff < span->endStaff; ++staff) {
                    const auto index = staff - span->firstStaff;
                    if (seen[index]) continue;
                    for (track_idx_t voice = 0; voice < VOICES; ++voice) {
                        const auto track = staff * VOICES + voice;
                        auto* item = seg->element(track);
                        if (!item || !(item->isChord() || (item->isRest() && !item->isMMRest()))
                            || !score->selectionFilter().canSelectVoice(track)) continue;
                        result.push_back(toChordRest(item));
                        seen[index] = true;
                        break;
                    }
                }
                // The scan is already in score and staff order. Once each
                // staff has its first eligible onset, no later item can win.
                if (result.size() == staffCount) return result;
            }
        }
        // Do not silently skip a targeted staff.
        if (result.size() != span->endStaff - span->firstStaff) result.clear();
    } else {
        const auto& items = selection->elements();
        if (items.size() < 2 || items.size() > 512) return result;
        for (auto* item : items) {
            if (!item || item->score() != score || !(item->isNote() || (item->isRest() && !item->isMMRest()))
                || !idleForSelectionEditor(*interaction, *item, false)) return {};
            auto* cr = item->isNote() ? static_cast<ChordRest*>(toNote(item)->chord()) : toRest(item);
            if (!cr || !cr->segment() || cr->measure()->coveringMMRestOrThis() != cr->measure()) return {};
            result.push_back(cr);
        }
    }
    std::sort(result.begin(), result.end(), [](const auto* a, const auto* b) {
        return a->tick() == b->tick() ? a->track() < b->track() : a->tick() < b->tick();
    });
    result.erase(std::unique(result.begin(), result.end(), [](const auto* a, const auto* b) {
        return a->tick() == b->tick() && a->staffIdx() == b->staffIdx();
    }), result.end());
    return result;
}

std::optional<MeterSelection> wholeMeasureInterval(const INotationPtr& notation, bool allowSingle = false)
{
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!range || !score || score != score->masterScore() || !score->masterScore()->excerpts().empty()
        || score->readOnly() || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        return {};
    }
    const auto start = range->startTick();
    const auto end = range->endTick();
    const auto staff = range->startStaffIndex();
    const auto staffEnd = range->endStaffIndex();
    if (start < Fraction(0, 1) || end <= start || end > score->endTick()
        || staff >= staffEnd || staffEnd > score->nstaves()) {
        return {};
    }
    const auto* measure = score->tick2measure(start);
    if (!measure || measure->tick() != start) {
        return {};
    }
    int count = 0;
    for (; measure && measure->tick() < end; measure = measure->nextMeasure()) {
        if (++count > 128 || measure->endTick() > end || measure->isMMRest()
            || measure->coveringMMRestOrThis() != measure) {
            return {};
        }
        if (measure->endTick() == end) {
            return count >= (allowSingle ? 1 : 2) ? std::optional(MeterSelection{start, end, staff, staffEnd, count}) : std::nullopt;
        }
    }
    return {};
}

std::optional<ClefType> clefTypeForId(const QString& id)
{
    if (id.isEmpty() || id.size() > 24) {
        return {};
    }
    const auto code = id.toStdString();
    for (int i = int(ClefType::INVALID) + 1; i < int(ClefType::MAX); ++i) {
        const auto candidate = static_cast<ClefType>(i);
        if (TConv::toXml(candidate).ascii() == code) {
            return candidate;
        }
    }
    return {};
}

Clef* explicitClefAt(Staff& staff, Measure& measure)
{
    const auto at = [&staff](Segment* segment) {
        auto* item = segment ? segment->element(staff.idx() * VOICES) : nullptr;
        return item && item->isClef() && !item->generated() ? toClef(item) : nullptr;
    };
    if (auto* own = at(measure.findSegment(SegmentType::Clef, measure.tick()))) {
        return own;
    }
    if (auto* header = at(measure.findSegmentR(SegmentType::HeaderClef, Fraction(0, 1)))) {
        return header;
    }
    const auto* previous = measure.prevMeasure();
    return previous ? at(previous->findSegmentR(SegmentType::Clef, previous->ticks())) : nullptr;
}

const EngravingItem* nativeClefSlot(const Staff& staff, const Measure& measure)
{
    const auto* previous = measure.prevMeasure();
    const auto* segment = previous ? previous->findSegmentR(SegmentType::Clef, previous->ticks())
                                   : measure.findSegmentR(SegmentType::HeaderClef, Fraction(0, 1));
    return segment ? segment->element(staff.idx() * VOICES) : nullptr;
}

QString changeClefInterval(INotationUndoStack& undo, Staff& staff, Measure& first, const Measure& last, ClefType type)
{
    auto* score = staff.score();
    const auto start = first.tick();
    const auto end = last.endTick();
    auto* previous = first.prevMeasure();
    auto* boundary = score && end < score->endTick() ? score->tick2measure(end) : nullptr;
    if (!score || score != score->masterScore() || !score->masterScore()->excerpts().empty() || score->readOnly()
        || !score->undoStack() || undo.isLocked() || score->undoStack()->hasActiveTransaction()
        || first.score() != score || last.score() != score || start >= end || end > score->endTick()
        || score->tick2measure(start) != &first || score->tick2measure(last.tick()) != &last
        || (end < score->endTick() && (!boundary || boundary->tick() != end || last.next() != boundary || last.sectionBreak()))
        || (previous && (previous->endTick() != start || previous->next() != &first || previous->sectionBreak()
                         || previous->isMMRest() || previous->coveringMMRestOrThis() != previous))
        || !staff.part() || staff.part()->instruments().size() != 1
        || !staff.part()->instrument(start)->transpose().isZero() || staff.staffList().size() != 1
        || ClefInfo::staffGroup(type) != StaffGroup::STANDARD) {
        return QStringLiteral("unsupported");
    }

    for (const auto* measure = &first; measure && measure->tick() < end; measure = measure->nextMeasure()) {
        if (measure->isMMRest() || measure->coveringMMRestOrThis() != measure
            || staff.staffType(measure->tick())->group() != StaffGroup::STANDARD
            || (measure != &last && (measure->next() != measure->nextMeasure() || measure->sectionBreak()))) {
            return QStringLiteral("unsupported");
        }
        for (const auto* segment = measure->first(); segment; segment = segment->next()) {
            if (segment->tick() < end && staff.staffType(segment->tick())->group() != StaffGroup::STANDARD) {
                return QStringLiteral("unsupported");
            }
        }
    }

    const auto& clefs = staff.clefList();
    const auto internal = clefs.upper_bound(start.ticks());
    if (internal != clefs.end() && internal->first < end.ticks()) {
        return QStringLiteral("internal-change");
    }

    const auto originalStart = staff.clefType(start);
    const auto restoreType = boundary ? staff.clefType(end) : ClefTypeList();
    const auto before = start > Fraction(0, 1) ? staff.clefType(start - Fraction::fromTicks(1)) : ClefTypeList();
    auto* existingStart = explicitClefAt(staff, first);
    auto* explicitBoundary = boundary ? explicitClefAt(staff, *boundary) : nullptr;
    if (originalStart.concertClef != originalStart.transposingClef
        || (boundary && (restoreType.concertClef != restoreType.transposingClef
                         || staff.staffType(end)->group() != StaffGroup::STANDARD))
        || (existingStart && existingStart->forInstrumentChange())
        || (explicitBoundary && explicitBoundary->forInstrumentChange())) {
        return QStringLiteral("unsupported");
    }
    if (originalStart == ClefTypeList(type)) {
        return QStringLiteral("applied");
    }
    // A native writer can change the generated flag outside an Undo property
    // change. Only use an empty target or a verified existing explicit slot.
    if (const auto* slot = nativeClefSlot(staff, first); slot && (slot != existingStart || slot->generated())) {
        return QStringLiteral("unsupported");
    }
    if (existingStart && (nativeClefSlot(staff, first) != existingStart || existingStart->isSmall() != bool(previous))) {
        return QStringLiteral("unsupported");
    }
    if (boundary && !explicitBoundary && nativeClefSlot(staff, *boundary)) {
        return QStringLiteral("unsupported");
    }

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Change clef"));
    auto* transaction = score->transactionManager()->currentTransaction();
    if (!transaction) {
        undo.rollbackChanges();
        return QStringLiteral("failed");
    }
    if (boundary && !explicitBoundary && restoreType != ClefTypeList(type)) {
        EditClef::undoChangeClef(*transaction, score, &staff, boundary, restoreType.concertClef);
    }
    EditClef::undoChangeClef(*transaction, score, &staff,
                            existingStart ? static_cast<EngravingItem*>(existingStart) : &first, type);

    if (staff.clefType(start) != ClefTypeList(type)
        || (start > Fraction(0, 1) && staff.clefType(start - Fraction::fromTicks(1)) != before)
        || (boundary && (staff.clefType(end) != restoreType
                         || (explicitBoundary && explicitClefAt(staff, *boundary) != explicitBoundary)))) {
        undo.rollbackChanges();
        return QStringLiteral("failed");
    }
    undo.commitChanges();
    return QStringLiteral("applied");
}

bool compatibleStaff(Staff& staff, const Measure& source, ClefType type)
{
    auto* score = staff.score();
    if (!score || score->readOnly()) {
        return false;
    }
    const auto tick = source.tick();
    const auto* measure = score->tick2measure(tick);
    if (!measure || measure->tick() != tick) {
        return false;
    }
    const auto* previous = source.prevMeasure();
    const auto* linkedPrevious = measure->prevMeasure();
    if (previous ? !linkedPrevious || linkedPrevious->tick() != previous->tick() : linkedPrevious != nullptr) {
        return false;
    }
    const auto group = staff.staffType(tick)->group();
    const auto clefGroup = ClefInfo::staffGroup(type);
    return group == clefGroup || (group == StaffGroup::JIANPU && clefGroup == StaffGroup::STANDARD);
}
}

class StaffNotationEdits::State : public muse::async::Asyncable
{
public:
    explicit State(const std::shared_ptr<mu::project::IProjectSession>& session, StaffSelectionScope scope)
        : project(session), allowSingleMeasure(scope == StaffSelectionScope::CompleteMeasureSpan)
    {
        const auto scoreNotation = session ? session->currentNotation() : nullptr;
        const auto interaction = scoreNotation ? scoreNotation->interaction() : nullptr;
        const auto selection = interaction ? interaction->selection() : nullptr;
        const bool selectEnding = scope == StaffSelectionScope::RepeatEnding;
        auto* element = selection && !selection->isRange() ? selection->element() : nullptr;
        auto* measure = element ? element->findMeasure() : nullptr;
        auto* staff = element ? element->staff() : nullptr;
        const auto undo = scoreNotation ? scoreNotation->undoStack() : nullptr;
        if (scope == StaffSelectionScope::AnnotationAnchor && selection && selection->isRange()) {
            const auto span = markRange(scoreNotation);
            if (undo && span && !annotationTargets(scoreNotation, span).empty()) {
                annotationRange = span;
                notation = scoreNotation;
                revision = undo->currentStateIndex();
                undo->changesChannel().onReceive(this, [this](const ScoreChanges&) { notation.reset(); });
            }
            return;
        }
        if (scope == StaffSelectionScope::MarkRange && selection && selection->isRange()) {
            markingRange = markRange(scoreNotation);
            if (undo && markingRange) {
                notation = scoreNotation;
                revision = undo->currentStateIndex();
                undo->changesChannel().onReceive(this, [this](const ScoreChanges&) { notation.reset(); });
            }
            return;
        }
        if ((scope == StaffSelectionScope::AnnotationAnchor || scope == StaffSelectionScope::MarkRange)
            && undo && selection && !selection->isRange() && selection->elements().size() > 1) {
            if (!annotationTargets(scoreNotation, {}).empty()) {
                discreteMarks = selection->elements();
                discreteArticulations = scope == StaffSelectionScope::MarkRange;
                notation = scoreNotation;
                revision = undo->currentStateIndex();
                undo->changesChannel().onReceive(this, [this](const ScoreChanges&) { notation.reset(); });
            }
            return;
        }
        if ((scope == StaffSelectionScope::MeasureInterval || allowSingleMeasure) && selection && selection->isRange()) {
            interval = wholeMeasureInterval(scoreNotation, allowSingleMeasure);
            if (undo && interval) {
                notation = scoreNotation;
                revision = undo->currentStateIndex();
                undo->changesChannel().onReceive(this, [this](const ScoreChanges&) { notation.reset(); });
            }
            return;
        }
        if (!element || !undo || (selectEnding ? !asVolta(element) : (!measure || !staff))
            || !idleForSelectionEditor(*interaction, *element, selectEnding)) {
            return;
        }

        if ((scope == StaffSelectionScope::MeasureInterval || allowSingleMeasure) && !element->isNote()
            && !(element->isRest() && !element->isMMRest())) {
            return;
        }
        notation = scoreNotation;
        if (!selectEnding && (element->isNote() || (element->isRest() && !element->isMMRest()))) {
            markingTarget = element;
        }
        if (!selectEnding && element->isTempoText()) {
            tempoTarget = element;
        }
        ending = selectEnding ? asVolta(element) : nullptr;
        index = selectEnding ? muse::nidx : staff->idx();
        tick = selectEnding ? Fraction(0, 1) : measure->tick();
        revision = undo->currentStateIndex();
        undo->changesChannel().onReceive(this, [this](const ScoreChanges&) { notation.reset(); });
    }

    static Volta* asVolta(EngravingItem* element)
    {
        if (!element) {
            return nullptr;
        }
        if (element->isVoltaSegment()) {
            return toVoltaSegment(element)->volta();
        }
        return element->isVolta() ? toVolta(element) : nullptr;
    }

    INotationPtr resolve() const
    {
        const auto session = project.lock();
        const auto result = notation.lock();
        if (!session || !result || session->currentNotation() != result) {
            return {};
        }
        const auto undo = result->undoStack();
        return undo && !undo->isLocked() && undo->currentStateIndex() == revision ? result : nullptr;
    }

    Volta* selectedEnding(const INotationPtr& current) const
    {
        if (!current || !ending) {
            return nullptr;
        }
        const auto interaction = current->interaction();
        const auto selection = interaction ? interaction->selection() : nullptr;
        auto* element = selection && !selection->isRange() ? selection->element() : nullptr;
        auto* target = asVolta(element);
        return target && target == ending && target->score() == current->elements()->msScore()
               && idleForSelectionEditor(*interaction, *element, true) ? target : nullptr;
    }

    ChordRest* selectedRhythm(const INotationPtr& current) const
    {
        const auto interaction = current ? current->interaction() : nullptr;
        const auto selection = interaction ? interaction->selection() : nullptr;
        auto* selected = selection && !selection->isRange() ? selection->element() : nullptr;
        if (!selected || selected != markingTarget || selected->score() != current->elements()->msScore()
            || !idleForSelectionEditor(*interaction, *selected, false)) {
            return nullptr;
        }
        return selected->isNote() ? static_cast<ChordRest*>(toNote(selected)->chord()) : toChordRest(selected);
    }

    Measure* selectedRhythmMeasure(const INotationPtr& current) const
    {
        auto* target = selectedRhythm(current);
        return target ? target->measure() : nullptr;
    }

    std::pair<Measure*, Measure*> selectedWholeMeasures(const INotationPtr& current) const
    {
        if (!current) {
            return {};
        }
        if (!interval) {
            auto* measure = selectedRhythmMeasure(current);
            return {measure, measure};
        }
        if (wholeMeasureInterval(current, allowSingleMeasure) != interval) {
            return {};
        }
        auto* score = current->elements()->msScore();
        auto* first = score->tick2measure(interval->start);
        auto* last = first;
        for (int i = 1; last && i < interval->count; ++i) {
            last = last->nextMeasure();
        }
        return {first, last};
    }

    Measure* selectedSingleMeasure(const INotationPtr& current) const
    {
        if (!allowSingleMeasure) return selectedRhythmMeasure(current);
        const auto [first, last] = selectedWholeMeasures(current);
        return first && first == last ? first : nullptr;
    }

    TempoText* selectedTempo(const INotationPtr& current) const
    {
        if (!current || !tempoTarget) {
            return nullptr;
        }
        const auto interaction = current->interaction();
        const auto selection = interaction ? interaction->selection() : nullptr;
        auto* target = selection && !selection->isRange() ? selection->element() : nullptr;
        return target && target == tempoTarget && target->isTempoText()
               && target->score() == current->elements()->msScore()
               && idleForSelectionEditor(*interaction, *target, false) ? toTempoText(target) : nullptr;
    }

    std::optional<MeterSelection> interval;
    bool sameDiscreteMarks(const INotationPtr& current) const
    {
        const auto interaction = current ? current->interaction() : nullptr;
        const auto selection = interaction ? interaction->selection() : nullptr;
        return !discreteMarks.empty() && selection && !selection->isRange() && selection->elements() == discreteMarks;
    }

    std::vector<ChordRest*> annotationAnchors(const INotationPtr& current) const
    {
        if (annotationRange && markRange(current) == annotationRange) return annotationTargets(current, annotationRange);
        if (!discreteArticulations && sameDiscreteMarks(current)) return annotationTargets(current, {});
        return {};
    }

    std::vector<EngravingItem*> discreteMarks;
    bool discreteArticulations = false;

    std::optional<MeterSelection> annotationRange;
    std::optional<MeterSelection> markingRange;
    std::weak_ptr<mu::project::IProjectSession> project;
    const bool allowSingleMeasure;
    std::weak_ptr<INotation> notation;
    const EngravingItem* tempoTarget = nullptr;
    const EngravingItem* markingTarget = nullptr; // Compared only with current selection.
    Volta* ending = nullptr; // Compared only against live selection after revision validation.
    Fraction tick;
    staff_idx_t index = muse::nidx;
    size_t revision = 0;
};

StaffNotationEdits::StaffNotationEdits(const std::shared_ptr<mu::project::IProjectSession>& project, bool selectedEnding,
                                       std::shared_ptr<mu::playback::IPlaybackController> playback)
    : m_state(std::make_unique<State>(project, selectedEnding ? StaffSelectionScope::RepeatEnding : StaffSelectionScope::Element)),
    m_playback(selectedEnding ? nullptr : std::move(playback))
{}

StaffNotationEdits::StaffNotationEdits(const std::shared_ptr<mu::project::IProjectSession>& project, StaffSelectionScope scope)
    : m_state(std::make_unique<State>(project, scope))
{}

StaffNotationEdits::~StaffNotationEdits() = default;

void StaffNotationEdits::setStockPaletteContext(const muse::modularity::ContextPtr& context)
{
    m_paletteContext = context;
    m_stockPaletteIcons = std::make_unique<StockPaletteIcons>(context);
}

QVariantMap StaffNotationEdits::stockPaletteIcon(const QString& palette, const QString& item, const QVariantMap& appearance) const
{
    return m_stockPaletteIcons ? m_stockPaletteIcons->icon(palette, item, appearance) : QVariantMap();
}

bool StaffNotationEdits::auditionSelectedOnset(bool selectedStaffOnly, int milliseconds)
{
    const auto notation = m_state->resolve();
    if (!m_playback || !notation || !notation->isMaster() || !canApplySelectedMark()) {
        return false;
    }
    const auto* selected = notation->interaction()->selection()->element();
    const auto* cr = selected->isNote() ? static_cast<const ChordRest*>(toNote(selected)->chord()) : toRest(selected);
    const auto master = notation->masterNotation();
    const auto playback = master ? master->playback() : nullptr;
    if (!cr || !cr->segment() || !playback) {
        return false;
    }
    const auto staff = selectedStaffOnly ? std::optional<staff_idx_t>(cr->staffIdx()) : std::nullopt;
    const auto context = notation->iocContext();
    const auto audio = context ? muse::modularity::ioc(context)->resolve<muse::audio::IPlayback>("reprise_bridge") : nullptr;
    return auditionOnset(*cr->segment(), staff, milliseconds, *m_playback, *playback, audio);
}

bool StaffNotationEdits::available() const
{
    return bool(m_state->resolve());
}

int StaffNotationEdits::keyMeasureCount() const
{
    return meterMeasureCount(); // Both editors use the same validated measure selection.
}

QVariantMap StaffNotationEdits::selectedKeyTransposeContext() const
{
    return selectedKeyTransposeContextWithPolicy(false, false);
}

QVariantMap StaffNotationEdits::selectedKeyTransposeContextWithPolicy(bool allowExplicitBoundaryInstrumentChange,
                                                                      bool preserveIndependentSilentKeys) const
{
    const KeyTransposeOptions options{allowExplicitBoundaryInstrumentChange, preserveIndependentSilentKeys};
    const auto notation = m_state->resolve();
    if (!notation) return {};
    auto* score = notation->elements()->msScore();
    if (!score) return {};
    const auto* measure = m_state->selectedRhythmMeasure(notation);
    const auto interval = m_state->interval;
    const auto boundary = measure ? nextConcertKeyBoundary(*score, measure->tick()) : std::nullopt;
    const bool bounded = interval.has_value();
    QString reason = QStringLiteral("unavailable");
    int count = 0;
    if (bounded) {
        count = interval->count;
        if (interval->firstStaff != 0 || interval->endStaff != score->nstaves()) reason = QStringLiteral("requires-all-staves");
        else if (!score->selectionFilter().isFiltered(VoicesSelectionFilterTypes::ALL)
                 || !score->selectionFilter().isFiltered(NotesInChordSelectionFilterTypes::ALL)
                 || !score->selectionFilter().includeSingleNotes()) reason = QStringLiteral("selection-filter");
    } else if (boundary) {
        for (auto* bar = measure; bar && bar->tick() < *boundary; bar = bar->nextMeasure()) ++count;
    }
    auto issue = KeyRangeIssue::None;
    int preservedKeyStaffCount = 0;
    const auto result = bounded && wholeMeasureInterval(notation, m_state->allowSingleMeasure) == interval
        ? keyTransposeIntervalResult(*score, interval->start, interval->end, &issue, options, &preservedKeyStaffCount)
        : !bounded && boundary ? keyTransposeSpanResult(*score, measure->tick(), *boundary, &issue, options, &preservedKeyStaffCount)
                              : KeyRangeResult::TransposeUnavailable;
    const bool available = result == KeyRangeResult::Applied;
    if (available) reason = QStringLiteral("available");
    else if (reason == QStringLiteral("unavailable")) {
        if (!score->masterScore()->excerpts().empty()) reason = QStringLiteral("linked-parts");
        else if (result == KeyRangeResult::BoundaryTie) reason = QStringLiteral("boundary-tie");
        else {
            switch (issue) {
            case KeyRangeIssue::InvalidSpan: reason = QStringLiteral("invalid-span"); break;
            case KeyRangeIssue::LinkedStaff: reason = QStringLiteral("linked-staff"); break;
            case KeyRangeIssue::MissingInstrument: reason = QStringLiteral("missing-instrument"); break;
            case KeyRangeIssue::InstrumentAtStart: reason = QStringLiteral("instrument-at-start"); break;
            case KeyRangeIssue::InstrumentInside: reason = QStringLiteral("instrument-inside"); break;
            case KeyRangeIssue::InstrumentAtEnd: reason = QStringLiteral("instrument-at-end"); break;
            case KeyRangeIssue::MultiMeasureRest: reason = QStringLiteral("multi-measure-rest"); break;
            case KeyRangeIssue::PercussionChange: reason = QStringLiteral("percussion-change"); break;
            case KeyRangeIssue::UnsupportedKey: reason = QStringLiteral("unsupported-key"); break;
            case KeyRangeIssue::InternalKeyChange: reason = QStringLiteral("internal-key-change"); break;
            case KeyRangeIssue::DerivedRestore: reason = QStringLiteral("derived-restore"); break;
            case KeyRangeIssue::NoPitchedStaves: reason = QStringLiteral("no-pitched-staves"); break;
            case KeyRangeIssue::IndependentActiveKey: reason = QStringLiteral("independent-active-key"); break;
            case KeyRangeIssue::None:
                if (result == KeyRangeResult::Unsupported) reason = QStringLiteral("unsupported-span");
                break;
            }
        }
    }
    return {{QStringLiteral("available"), available}, {QStringLiteral("bounded"), bounded},
            {QStringLiteral("measureCount"), count}, {QStringLiteral("reason"), reason},
            {QStringLiteral("preservedKeyStaffCount"), preservedKeyStaffCount}};
}

bool StaffNotationEdits::canTransposeSelectedKey() const
{
    const auto notation = m_state->resolve();
    if (!notation) return false;
    auto* score = notation->elements()->msScore();
    if (m_state->interval) {
        return wholeMeasureInterval(notation, m_state->allowSingleMeasure) == m_state->interval
               && canTransposeKeyInterval(*score, m_state->interval->start, m_state->interval->end);
    }
    const auto* measure = m_state->selectedRhythmMeasure(notation);
    if (!measure) return false;
    const auto start = measure->tick();
    const auto end = nextConcertKeyBoundary(*score, start);
    return end && canTransposeKeySpan(*score, start, *end);
}

QString StaffNotationEdits::changeSelectedConcertKey(int fifths, bool transposeNotes)
{
    return changeSelectedConcertKeyWithAppearance(fifths, transposeNotes, false, false);
}

QString StaffNotationEdits::changeSelectedConcertKeyWithAppearance(int fifths, bool transposeNotes, bool naturals, bool doubleBarline)
{
    return changeSelectedConcertKeyWithPolicy(fifths, transposeNotes, naturals, doubleBarline, false, false);
}

QString StaffNotationEdits::changeSelectedConcertKeyWithPolicy(int fifths, bool transposeNotes, bool naturals, bool doubleBarline,
                                                               bool allowExplicitBoundaryInstrumentChange, bool preserveIndependentSilentKeys)
{
    const KeyChangeAppearance appearance {naturals, doubleBarline};
    const KeyTransposeOptions options{allowExplicitBoundaryInstrumentChange, preserveIndependentSilentKeys};
    const auto notation = m_state->resolve();
    if (!notation || fifths < -7 || fifths > 7 || !keyMeasureCount()) {
        return QStringLiteral("stale");
    }
    auto* score = notation->elements()->msScore();
    KeyRangeResult result = KeyRangeResult::TransposeUnavailable;
    if (m_state->interval) {
        result = changeBoundedConcertKey(*notation->undoStack(), *score,
                                         m_state->interval->start, m_state->interval->end,
                                         static_cast<Key>(fifths), transposeNotes, appearance, options);
    } else if (!transposeNotes) {
        return setScoreKeySignatureWithAppearance(fifths, appearance) ? QStringLiteral("applied") : QStringLiteral("unsupported");
    } else {
        const auto* measure = m_state->selectedRhythmMeasure(notation);
        if (!measure) return QStringLiteral("stale");
        const auto start = measure->tick();
        const auto end = nextConcertKeyBoundary(*score, start);
        if (end) result = changeConcertKeySpan(*notation->undoStack(), *score, start, *end, static_cast<Key>(fifths), appearance, options);
    }
    switch (result) {
    case KeyRangeResult::Applied: return QStringLiteral("applied");
    case KeyRangeResult::Unsupported: return QStringLiteral("unsupported");
    case KeyRangeResult::TransposeUnavailable: return QStringLiteral("transpose-unavailable");
    case KeyRangeResult::BoundaryTie: return QStringLiteral("boundary-tie");
    case KeyRangeResult::Failed: return QStringLiteral("failed");
    }
    return QStringLiteral("failed");
}

QString StaffNotationEdits::changeSelectedAtonalKey(bool naturals, bool doubleBarline)
{
    const auto notation = m_state->resolve();
    if (!notation || !keyMeasureCount()) return QStringLiteral("stale");
    const KeyChangeAppearance appearance {naturals, doubleBarline};
    if (!m_state->interval) {
        return setScoreKeySignatureWithAppearance(0, appearance, true)
               ? QStringLiteral("applied") : QStringLiteral("unsupported");
    }
    const auto& range = *m_state->interval;
    const auto result = changeBoundedAtonalKey(*notation->undoStack(), *notation->elements()->msScore(),
                                              range.start, range.end, appearance);
    if (result == KeyRangeResult::Applied) return QStringLiteral("applied");
    return result == KeyRangeResult::Failed ? QStringLiteral("failed") : QStringLiteral("unsupported");
}

bool StaffNotationEdits::setScoreKeySignature(int fifths)
{
    return setScoreKeySignatureWithAppearance(fifths, {});
}

bool StaffNotationEdits::setScoreKeySignatureWithAppearance(int fifths, KeyChangeAppearance appearance, bool atonal)
{
    const auto notation = m_state->resolve();
    if (!notation || fifths < -7 || fifths > 7) {
        return false;
    }
    auto* score = notation->elements()->msScore();
    const auto tick = m_state->tick;
    auto* anchor = score ? score->staff(m_state->index) : nullptr;
    if (!score || score != score->masterScore() || score->readOnly() || !anchor || anchor->isDrumStaff(tick)
        || score->undoStack()->hasActiveTransaction()) {
        return false;
    }
    std::set<const Staff*> handled;
    std::vector<Staff*> targets;
    for (Staff* staff : score->staves()) {
        if (staff->isDrumStaff(tick) || handled.contains(staff)) {
            continue;
        }
        for (const Staff* linked : staff->staffList()) {
            if (!linked || !linked->score()) {
                return false;
            }
            if (linked->isDrumStaff(tick)) {
                continue;
            }
            auto* measure = linked->score()->tick2measure(tick);
            if (linked->score()->readOnly() || !measure || measure->tick() != tick) {
                return false;
            }
            handled.insert(linked);
        }
        targets.push_back(staff);
    }
    if (targets.empty()) {
        return false;
    }

    KeySigEvent event;
    event.setConcertKey(static_cast<Key>(fifths));
    if (atonal) {
        event.setCustom(true);
        event.setMode(KeyMode::NONE);
    }
    const auto matches = [&](const Staff* staff) {
        const auto actual = staff->keySigEvent(tick);
        return actual.isAtonal() == atonal && (atonal || actual.concertKey() == event.concertKey());
    };
    const bool keyChanged = !std::all_of(targets.begin(), targets.end(), matches);
    const auto undo = notation->undoStack();
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Change key signature"));
    auto* transaction = score->transactionManager()->currentTransaction();
    if (!transaction) {
        undo->rollbackChanges();
        return false;
    }
    for (auto* staff : targets) {
        EditKeySig::undoChangeKeySig(*transaction, score, staff, tick, event);
    }
    if (!std::all_of(handled.cbegin(), handled.cend(), matches)) {
        undo->rollbackChanges();
        return false;
    }
    if (keyChanged) prepareKeyChangeAppearance(*score, tick, appearance);
    undo->commitChanges();
    m_state->notation.reset();
    return true;
}

bool StaffNotationEdits::hasMarkRange() const
{
    return (m_state->markingRange && markRange(m_state->resolve()) == m_state->markingRange)
        || (m_state->discreteArticulations && m_state->sameDiscreteMarks(m_state->resolve()));
}

bool StaffNotationEdits::canApplySelectedMark() const
{
    if (m_state->annotationRange || !m_state->discreteMarks.empty()) {
        return hasMarkRange() || !m_state->annotationAnchors(m_state->resolve()).empty();
    }
    if (m_state->markingRange) return hasMarkRange();
    const auto notation = m_state->resolve();
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    auto* target = selection && !selection->isRange() ? selection->element() : nullptr;
    return target && target == m_state->markingTarget && target->score() == notation->elements()->msScore()
           && idleForSelectionEditor(*interaction, *target, false);
}

QVariantMap StaffNotationEdits::tempoBpmLimits(const QString& beat) const
{
    const auto duration = tempo::beat(beat);
    const auto weight = beat.isEmpty() ? 1.0 : (duration ? tempo::quarterWeight(*duration) : 0.0);
    if (weight <= 0.0) {
        return {};
    }
    return { { "minimum", std::ceil(Constants::MIN_TEMPO.val * 600.0 / weight - 1e-8) / 10.0 },
             { "maximum", std::floor(Constants::MAX_TEMPO.val * 600.0 / weight + 1e-8) / 10.0 } };
}

bool StaffNotationEdits::insertSelectedTempo(const QString& beat, double bpm, const QString& caption, const QString& rightBeat)
{
    const auto recipe = tempo::recipe(beat, bpm, caption, rightBeat);
    return recipe && canApplySelectedMark() && applySelectedTempoMark(m_state->resolve(), *recipe, m_state->annotationAnchors(m_state->resolve()));
}

bool StaffNotationEdits::insertSelectedTempoRestoration(const QString& restore, const QString& caption)
{
    const auto recipe = tempo::restoration(restore, caption);
    return recipe && canApplySelectedMark() && applySelectedTempoMark(m_state->resolve(), *recipe, m_state->annotationAnchors(m_state->resolve()));
}

QVariantMap StaffNotationEdits::selectedTempoInfo() const
{
    const auto* target = m_state->selectedTempo(m_state->resolve());
    if (!target) {
        return {};
    }
    const auto editable = tempo::editable(*target);
    if (!editable) {
        return { { "selected", true }, { "editable", false } };
    }
    return { { "selected", true }, { "editable", true }, { "bpm", editable->bpm },
             { "minimum", std::ceil(Constants::MIN_TEMPO.val * 600.0 / editable->weight - 1e-8) / 10.0 },
             { "maximum", std::floor(Constants::MAX_TEMPO.val * 600.0 / editable->weight + 1e-8) / 10.0 } };
}

bool StaffNotationEdits::changeSelectedTempo(double bpm)
{
    const auto notation = m_state->resolve();
    auto* target = m_state->selectedTempo(notation);
    const auto editable = target ? tempo::editable(*target) : std::nullopt;
    if (!editable || !tempo::validBpm(bpm, editable->weight)) {
        return false;
    }
    for (const auto* linked : target->linkList()) {
        // Changing linked tempi with independently edited labels is not supported.
        if (!linked || !linked->score() || linked->score()->readOnly() || !linked->isTempoText()
            || toTempoText(linked)->xmlText() != target->xmlText()) {
            return false;
        }
    }

    auto printed = target->xmlText().toQString();
    if (editable->printedBpm) {
        printed.replace(editable->number.capturedStart(1), editable->number.capturedLength(1), tempo::bpmText(bpm));
    }
    const auto text = muse::String::fromQString(printed);
    const auto playback = BeatsPerSecond(bpm * editable->weight / 60.0);
    if (target->xmlText() == text && std::abs(target->tempo().val - playback.val) < 1e-8) {
        return true;
    }

    const auto undo = notation->undoStack();
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Change tempo"));
    if (!target->score()->undoStack()->hasActiveTransaction()) {
        undo->rollbackChanges();
        return false;
    }
    auto* item = static_cast<EngravingObject*>(target);
    if (target->xmlText() != text) {
        item->undoChangeProperty(Pid::TEXT, PropertyValue(text));
    }
    item->undoChangeProperty(Pid::TEMPO, PropertyValue(playback));
    if (target->xmlText() != text || std::abs(target->tempo().val - playback.val) > 1e-8) {
        undo->rollbackChanges();
        return false;
    }
    undo->commitChanges();
    m_state->notation.reset();
    return true;
}

bool StaffNotationEdits::applySelectedMark(const QString& kind, const QString& code)
{
    const auto mark = AnchoredMark::parse(kind, code);
    if (!mark || !canApplySelectedMark()) {
        return false;
    }
    return applySelectedAnchoredMark(m_state->resolve(), *mark, hasMarkRange(), m_state->annotationAnchors(m_state->resolve()));
}

bool StaffNotationEdits::canSetSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter) const
{
    const auto* measure = m_state->selectedSingleMeasure(m_state->resolve());
    return measure && canSetRepeatBoundaries(*measure, { startBefore, endAfter, startAfter });
}

bool StaffNotationEdits::setSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter)
{
    const auto notation = m_state->resolve();
    auto* measure = m_state->selectedSingleMeasure(notation);
    return measure && setRepeatBoundaries(*measure, *notation->undoStack(), { startBefore, endAfter, startAfter });
}

bool StaffNotationEdits::setSelectedRepeatSpanBoundaries(bool startBefore, bool endAfter, bool startAfter)
{
    const auto current = m_state->resolve();
    const auto [first, last] = m_state->selectedWholeMeasures(current);
    return first && last && setRepeatSpanBoundaries(*first, *last, *current->undoStack(),
                                                    { startBefore, endAfter, startAfter });
}

QVariantMap StaffNotationEdits::selectedWholeMeasureNumbers() const
{
    const auto [first, last] = m_state->selectedWholeMeasures(m_state->resolve());
    if (!first || !last) return {};
    return {
        { QStringLiteral("first"), first->measureIndex() + 1 },
        { QStringLiteral("last"), last->measureIndex() + 1 },
        { QStringLiteral("next"), last->nextMeasure() ? last->nextMeasure()->measureIndex() + 1 : 0 }
    };
}

int StaffNotationEdits::selectedRepeatPlayCount() const
{
    const auto* measure = m_state->selectedSingleMeasure(m_state->resolve());
    return measure && measure->repeatEnd() ? measure->repeatCount() : 0;
}

bool StaffNotationEdits::setSelectedRepeatBoundariesWithCount(bool startBefore, bool endAfter, bool startAfter, int playCount)
{
    const auto notation = m_state->resolve();
    auto* measure = m_state->selectedSingleMeasure(notation);
    return measure && setRepeatBoundaries(*measure, *notation->undoStack(), { startBefore, endAfter, startAfter, playCount });
}

namespace {
QString navigationStatus(NavigationPlacement placement)
{
    switch (placement) {
    case NavigationPlacement::Available: return QStringLiteral("available");
    case NavigationPlacement::Unsupported: return QStringLiteral("unsupported");
    case NavigationPlacement::DuplicateLabel: return QStringLiteral("duplicate-label");
    case NavigationPlacement::OtherJump: return QStringLiteral("other-jump");
    case NavigationPlacement::Sections: return QStringLiteral("sections");
    case NavigationPlacement::NoBackwardTarget: return QStringLiteral("no-backward-target");
    case NavigationPlacement::InvalidReferences: return QStringLiteral("invalid-references");
    case NavigationPlacement::Failed: return QStringLiteral("failed");
    }
    return QStringLiteral("failed");
}
}

QString StaffNotationEdits::navigationMarkAvailability(const QString& kind, const QString& preset) const
{
    const auto* measure = m_state->selectedSingleMeasure(m_state->resolve());
    return measure ? navigationStatus(classifyNavigationMark(*measure, kind, preset)) : QStringLiteral("stale");
}

QString StaffNotationEdits::insertSelectedNavigationMark(const QString& kind, const QString& preset)
{
    const auto notation = m_state->resolve();
    auto* measure = m_state->selectedSingleMeasure(notation);
    return measure ? navigationStatus(insertNavigationMark(*measure, *notation->undoStack(), kind, preset))
                   : QStringLiteral("stale");
}

QString StaffNotationEdits::selectedVoltaPlacement() const
{
    const auto current = m_state->resolve();
    const auto [first, last] = m_state->selectedWholeMeasures(current);
    if (!first || !last) {
        return QStringLiteral("stale");
    }
    switch (classifyVoltaPlacement(*first, *last)) {
    case VoltaPlacement::Available: return QStringLiteral("available");
    case VoltaPlacement::Overlap: return QStringLiteral("overlap");
    case VoltaPlacement::InvalidRange: return QStringLiteral("unsupported");
    }
    return QStringLiteral("unsupported");
}

bool StaffNotationEdits::canCreatePairedEndings() const
{
    const auto current = m_state->resolve();
    const auto [first, last] = m_state->selectedWholeMeasures(current);
    return first && last && canInsertPairedEndings(*first, *last);
}

bool StaffNotationEdits::createPairedEndings()
{
    const auto current = m_state->resolve();
    const auto [first, last] = m_state->selectedWholeMeasures(current);
    return first && last && insertPairedEndings(*first, *last, *current->undoStack());
}

bool StaffNotationEdits::insertSelectedVolta(const QVariantList& requested, bool open, const QString& label)
{
    if (requested.isEmpty() || requested.size() > 32) {
        return false;
    }
    std::vector<int> passes;
    for (const auto& value : requested) {
        bool ok = false;
        const double n = value.toDouble(&ok);
        if (!ok || !std::isfinite(n) || n < 1.0 || n > 99.0 || n != std::trunc(n)) {
            return false;
        }
        passes.push_back(static_cast<int>(n));
    }
    const auto current = m_state->resolve();
    const auto [first, last] = m_state->selectedWholeMeasures(current);
    return first && last && insertVolta(*first, *last, *current->undoStack(), passes,
                                      open ? EndingHook::Open : EndingHook::Closed, muse::String::fromQString(label));
}

QVariantMap StaffNotationEdits::repeatEndingState() const
{
    const auto* ending = m_state->selectedEnding(m_state->resolve());
    if (!ending) {
        return {};
    }
    QVariantList passes;
    const auto nativePasses = ending->endings();
    if (nativePasses.size() <= 32) {
        for (const int pass : nativePasses) {
            passes.append(pass);
        }
    }
    const auto hook = ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>();
    const auto label = ending->text().toQString();
    return { { QStringLiteral("passes"), passes },
             { QStringLiteral("hook"), hook == HookType::NONE ? QStringLiteral("open")
                                       : hook == HookType::HOOK_90 ? QStringLiteral("closed") : QStringLiteral("other") },
             { QStringLiteral("label"), label.size() <= 32 ? label : QString() } };
}

bool StaffNotationEdits::setRepeatEnding(int pass, bool open, const QString& label)
{
    const auto notation = m_state->resolve();
    if (!notation || !m_state->ending || pass < 1 || pass > 32 || label.size() > 32
        || label.isEmpty() || label.contains(QLatin1Char('<')) || label.contains(QLatin1Char('&'))) {
        return false;
    }
    auto* ending = m_state->selectedEnding(notation);
    if (!ending) {
        return false;
    }
    const auto text = muse::String::fromQString(label);
    const auto undo = notation->undoStack();
    return editRepeatEnding(*ending, *undo, { pass }, open ? EndingHook::Open : EndingHook::Closed, &text);
}

QVariantMap StaffNotationEdits::previewSelectedDurationReflow(int numerator, int denominator, int dots) const
{
    return durationReflowPreview(m_state->selectedRhythm(m_state->resolve()), numerator, denominator, dots);
}

QString StaffNotationEdits::applySelectedDurationReflow(int numerator, int denominator, int dots)
{
    const auto notation = m_state->resolve();
    auto* entry = m_state->selectedRhythm(notation);
    return entry ? applyDurationReflow(notation, entry, numerator, denominator, dots) : QStringLiteral("stale");
}

QVariantMap StaffNotationEdits::selectedRangeCopyLimits() const
{
    const auto notation = m_state->resolve();
    const auto interval = m_state->interval;
    if (!notation || !interval || wholeMeasureInterval(notation) != interval) return {};
    const auto* score = notation->elements()->msScore();
    const CopyArea source { interval->start, interval->end - interval->start,
                            interval->firstStaff, interval->endStaff - interval->firstStaff };
    const auto count = [&](CopyDirection direction) {
        const CopyArea first = direction == CopyDirection::AcrossMeasures
                               ? CopyArea {interval->end, source.length, source.staff, source.staves}
                               : CopyArea {source.tick, source.length, source.staff + source.staves, source.staves};
        int limit = 0;
        while (limit < 32 && planCopies(source, first, score->endTick(), score->nstaves(), direction, limit + 1)) ++limit;
        return limit;
    };
    return {{ "following", count(CopyDirection::AcrossMeasures) }, { "below", count(CopyDirection::DownStaves) }};
}

QString StaffNotationEdits::copySelectedRange(const QString& direction, int count)
{
    const auto notation = m_state->resolve();
    const auto interval = m_state->interval;
    if (!notation || !interval || wholeMeasureInterval(notation) != interval) return QStringLiteral("stale");
    if (count < 1 || count > 32 || (direction != QStringLiteral("following") && direction != QStringLiteral("below"))) {
        return QStringLiteral("unsupported");
    }
    const auto placement = direction == QStringLiteral("following") ? CopyDirection::AcrossMeasures : CopyDirection::DownStaves;
    const CopyArea source { interval->start, interval->end - interval->start,
                            interval->firstStaff, interval->endStaff - interval->firstStaff };
    const CopyArea first = placement == CopyDirection::AcrossMeasures
                           ? CopyArea {interval->end, source.length, source.staff, source.staves}
                           : CopyArea {source.tick, source.length, source.staff + source.staves, source.staves};
    auto* score = notation->elements()->msScore();
    if (!planCopies(source, first, score->endTick(), score->nstaves(), placement, count)) return QStringLiteral("no-space");
    const auto data = notation->interaction()->selection()->mimeData();
    if (!pasteCopies(*score, *notation->undoStack(), source, first, data, placement, count)) {
        MScore::setError(MsError::MS_NO_ERROR);
        return QStringLiteral("unsafe");
    }
    return QStringLiteral("applied");
}

int StaffNotationEdits::meterMeasureCount() const
{
    const auto notation = m_state->resolve();
    if (!notation) {
        return 0;
    }
    if (m_state->interval) {
        return wholeMeasureInterval(notation, m_state->allowSingleMeasure) == m_state->interval ? m_state->interval->count : 0;
    }
    return m_state->selectedRhythmMeasure(notation) ? 1 : 0;
}

QString StaffNotationEdits::changeSelectedMeter(int numerator, int denominator)
{
    return changeSelectedMeterWithAppearance(numerator, denominator, QStringLiteral("numeric"));
}

QString StaffNotationEdits::changeSelectedMeterWithAppearance(int numerator, int denominator, const QString& appearance)
{
    return changeSelectedMeterWithDetails(numerator, denominator, appearance, {}, {}, {});
}

QVariantMap StaffNotationEdits::requestTimeSignature()
{
#ifdef REPRISE_HAVE_STOCK_PALETTE
    if (meterMeasureCount()) {
        auto result = mu::palette::requestTimeSignature(m_paletteContext);
        if (meterMeasureCount()) {
            return result;
        }
    }
#endif
    return {};
}

QString StaffNotationEdits::changeSelectedMeterWithDetails(int numerator, int denominator, const QString& appearance,
                                                          const QString& top, const QString& bottom, const QVariantList& groups)
{
    return changeMeter(numerator, denominator, appearance, top, bottom, groups, true);
}

QString StaffNotationEdits::changeMeterFromSelection(int numerator, int denominator, const QString& appearance,
                                                     const QString& top, const QString& bottom, const QVariantList& groups)
{
    return changeMeter(numerator, denominator, appearance, top, bottom, groups, false);
}

QString StaffNotationEdits::changeMeter(int numerator, int denominator, const QString& appearance,
                                       const QString& top, const QString& bottom, const QVariantList& groups, bool bounded)
{
    if (!bounded && meterMeasureCount() != 1) {
        return QStringLiteral("invalid-target");
    }
    const auto notation = m_state->resolve();
    if (!notation || !meterMeasureCount()) {
        return QStringLiteral("stale");
    }
    if (numerator < 1 || numerator > 128 || denominator < 1 || denominator > 64 || (denominator & (denominator - 1))) {
        return QStringLiteral("invalid-signature");
    }
    auto* score = notation->elements()->msScore();
    const auto [first, last] = m_state->selectedWholeMeasures(notation);
    if (!first || !last) {
        return QStringLiteral("stale");
    }
    auto type = TimeSigType::NORMAL;
    if (appearance == QLatin1String("common") && numerator == 4 && denominator == 4) {
        type = TimeSigType::FOUR_FOUR;
    } else if (appearance == QLatin1String("cut") && numerator == 2 && denominator == 2) {
        type = TimeSigType::ALLA_BREVE;
    } else if (appearance == QLatin1String("cut-bach") && numerator == 2 && denominator == 2) {
        type = TimeSigType::CUT_BACH;
    } else if (appearance == QLatin1String("cut-triple") && numerator == 9 && denominator == 8) {
        type = TimeSigType::CUT_TRIPLE;
    } else if (appearance != QLatin1String("numeric")) {
        return QStringLiteral("invalid-signature");
    }
    auto signature = Factory::makeTimeSig(score->dummy());
    signature->setSig(Fraction(numerator, denominator), type);
    if (top.size() > 32 || bottom.size() > 32 || groups.size() > 4096
        || (type != TimeSigType::NORMAL && (!top.isEmpty() || !bottom.isEmpty() || !groups.isEmpty()))) {
        return QStringLiteral("invalid-signature");
    }
    const auto plainText = [](const QString& field) {
        return std::none_of(field.begin(), field.end(), [](QChar c) { return !c.isPrint() || c == '<' || c == '>'; });
    };
    if (!plainText(top) || !plainText(bottom)) {
        return QStringLiteral("invalid-signature");
    }
    Groups beaming;
    int previous = -1;
    for (const QVariant& value : groups) {
        const auto node = value.toMap();
        bool positionOk = false, actionOk = false;
        const int position = node.value("position").toInt(&positionOk);
        const int action = node.value("action").toInt(&actionOk);
        // Positions are ordered 32nd-note units; each nibble holds a small native beam action.
        if (node.size() != 2 || !positionOk || !actionOk || position <= previous
            || position >= (numerator * 32 + denominator - 1) / denominator
            || action <= 0 || (action & ~0x333) != 0) {
            return QStringLiteral("invalid-signature");
        }
        beaming.addNode({position, action});
        previous = position;
    }
    signature->setGroups(beaming);
    signature->setNumeratorString(muse::String::fromQString(top));
    signature->setDenominatorString(muse::String::fromQString(bottom));
    if (!bounded) {
        auto* master = score->masterScore();
        const auto start = first->tick();
        auto* anchor = master ? master->tick2measure(start) : nullptr;
        const auto undo = notation->undoStack();
        if (!anchor || anchor->tick() != start || !master->nstaves()
            || undo->isLocked() || master->undoStack()->hasActiveTransaction()) {
            return QStringLiteral("invalid-target");
        }
        const auto scores = master->scoreList();
        if (std::any_of(scores.cbegin(), scores.cend(), [](const Score* linked) { return !linked || linked->readOnly(); })) {
            return QStringLiteral("invalid-target");
        }
        const auto* original = master->staff(0)->timeSig(start);
        if (original && anchor->timesig().identical(signature->sig()) && *original == *signature) {
            return QStringLiteral("applied");
        }
        undo->prepareChanges(muse::TranslatableString("undoableAction", "Change time signature"));
        auto* transaction = master->transactionManager()->currentTransaction();
        if (!transaction) {
            undo->rollbackChanges();
            return QStringLiteral("native-rejected");
        }
        MScore::setError(MsError::MS_NO_ERROR);
        EditTimeSig::addTimeSig(*transaction, master, anchor, 0, Factory::copyTimeSig(*signature), false);
        const auto nativeError = MScore::_error;
        const auto* installed = master->staff(0)->timeSig(start);
        if (!installed || !(*installed == *signature)) {
            undo->rollbackChanges();
            MScore::setError(MsError::MS_NO_ERROR);
            return nativeError == MsError::CANNOT_SPLIT_TUPLET ? QStringLiteral("tuplet-boundary")
                                                               : QStringLiteral("native-rejected");
        }
        undo->commitChanges();
        return QStringLiteral("applied");
    }
    switch (applyBoundedMeter(*notation->undoStack(), *first, *last, *signature)) {
    case MeterEditResult::Applied: return QStringLiteral("applied");
    case MeterEditResult::InvalidTarget: return QStringLiteral("invalid-target");
    case MeterEditResult::InvalidSignature: return QStringLiteral("invalid-signature");
    case MeterEditResult::PickupOrIrregularMeasure: return QStringLiteral("irregular");
    case MeterEditResult::ExistingInternalChange: return QStringLiteral("internal-change");
    case MeterEditResult::LocalMeter: return QStringLiteral("local-meter");
    case MeterEditResult::InterruptedRange: return QStringLiteral("interrupted");
    case MeterEditResult::IncompleteNewMeasure: return QStringLiteral("incomplete");
    case MeterEditResult::NativeRewriteFailed: return QStringLiteral("native-rejected");
    }
    return QStringLiteral("native-rejected");
}

bool StaffNotationEdits::setMeasureTimeSignature(int numerator, int denominator)
{
    return changeSelectedMeter(numerator, denominator) == QLatin1String("applied");
}
int StaffNotationEdits::clefMeasureCount() const
{
    if (m_state->interval && m_state->interval->endStaff != m_state->interval->firstStaff + 1) {
        return 0;
    }
    return meterMeasureCount();
}

QVariantMap StaffNotationEdits::clefContext() const
{
    const auto notation = m_state->resolve();
    if (!notation || !clefMeasureCount()) return {};
    const auto [first, last] = m_state->selectedWholeMeasures(notation);
    const auto index = m_state->interval ? m_state->interval->firstStaff : m_state->index;
    const auto* score = notation->elements()->msScore();
    const auto* staff = score ? score->staff(index) : nullptr;
    if (!first || !last || !staff || !staff->staffType(first->tick())) return {};
    QString group;
    switch (staff->staffType(first->tick())->group()) {
    case StaffGroup::STANDARD: group = QStringLiteral("standard"); break;
    case StaffGroup::PERCUSSION: group = QStringLiteral("percussion"); break;
    case StaffGroup::TAB: group = QStringLiteral("tablature"); break;
    case StaffGroup::JIANPU: group = QStringLiteral("jianpu"); break;
    }
    const auto clef = TConv::toXml(staff->clef(first->tick()));
    return { { "staffGroup", group }, { "currentClef", QString::fromLatin1(clef.ascii()) } };
}

QString StaffNotationEdits::changeSelectedClef(const QString& code)
{
    const auto type = clefTypeForId(code);
    const auto notation = m_state->resolve();
    if (!notation || !clefMeasureCount()) {
        return QStringLiteral("stale");
    }
    if (!type) {
        return QStringLiteral("unsupported");
    }
    if (!m_state->interval) {
        return apply(QStringLiteral("clef"), code) ? QStringLiteral("applied") : QStringLiteral("unsupported");
    }
    auto* staff = notation->elements()->msScore()->staff(m_state->interval->firstStaff);
    const auto [first, last] = m_state->selectedWholeMeasures(notation);
    return staff && first && last ? changeClefInterval(*notation->undoStack(), *staff, *first, *last, *type)
                                 : QStringLiteral("stale");
}

bool StaffNotationEdits::apply(const QString& kind, const QString& value)
{
    if (kind != QStringLiteral("clef")) {
        return false;
    }
    const auto type = clefTypeForId(value);
    const auto notation = m_state->resolve();
    if (!type || !notation || m_state->ending) {
        return false;
    }

    auto* score = notation->elements()->msScore();
    auto* staff = score ? score->staff(m_state->index) : nullptr;
    auto* measure = score ? score->tick2measure(m_state->tick) : nullptr;
    if (!score || score->readOnly() || !staff || !measure || measure->tick() != m_state->tick
        || score->undoStack()->hasActiveTransaction()) {
        return false;
    }
    const auto linked = staff->staffList();
    if (linked.empty() || !std::all_of(linked.cbegin(), linked.cend(), [&](Staff* entry) {
        return entry && compatibleStaff(*entry, *measure, *type);
    })) {
        return false;
    }
    if (std::all_of(linked.cbegin(), linked.cend(), [&](const Staff* entry) { return entry->clef(measure->tick()) == *type; })) {
        return true;
    }

    auto* existing = explicitClefAt(*staff, *measure);
    if (existing && existing->forInstrumentChange()) {
        return false;
    }
    auto* anchor = existing ? static_cast<EngravingItem*>(existing) : measure;
    const auto undo = notation->undoStack();
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Change clef"));
    auto* transaction = score->transactionManager()->currentTransaction();
    if (!transaction) {
        undo->rollbackChanges();
        return false;
    }
    EditClef::undoChangeClef(*transaction, score, staff, anchor, *type);
    if (!std::all_of(linked.cbegin(), linked.cend(), [&](const Staff* entry) { return entry->clef(measure->tick()) == *type; })) {
        undo->rollbackChanges();
        return false;
    }

    undo->commitChanges();
    m_state->notation.reset();
    return true;
}
}

// SPDX-License-Identifier: GPL-3.0-only
#include "repeatendingedits.h"

#include <algorithm>
#include <functional>
#include <memory>

#include "engraving/dom/barline.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/spannermap.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/volta.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationundostack.h"

using namespace mu::engraving;

namespace reprise {
namespace {
bool boundaryAvailable(const Measure* measure)
{
    return measure && !measure->isMMRest() && measure->coveringMMRestOrThis() == measure;
}

bool canSplitBefore(const Measure& measure)
{
    for (size_t staff = 0; staff < measure.score()->nstaves(); ++staff) {
        if (measure.isMeasureRepeatGroupWithPrevM(staff)) {
            return false;
        }
    }
    return true;
}

bool canSplitAfter(const Measure& measure)
{
    for (size_t staff = 0; staff < measure.score()->nstaves(); ++staff) {
        if (measure.isMeasureRepeatGroupWithNextM(staff)) {
            return false;
        }
    }
    return true;
}
}

namespace {
bool canSetBoundaries(const Measure& first, const Measure& last, RepeatBoundaries requested, bool allowScoreStart)
{
    const auto* score = first.score();
    const auto* previous = first.prevMeasure();
    const auto* next = last.nextMeasure();
    if (!(requested.startBefore || requested.endAfter) || (requested.startAfter && !requested.endAfter)
        || (requested.playCount != 0 && (!requested.endAfter || requested.playCount < 2 || requested.playCount > 99))
        || !score || score != score->masterScore() || last.score() != score || !score->masterScore()->excerpts().empty()
        || score->readOnly() || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || first.tick() > last.tick() || score->tick2measure(first.tick()) != &first || score->tick2measure(last.tick()) != &last) {
        return false;
    }

    auto* current = &first;
    for (int i = 0; current && current != &last; current = current->nextMeasure()) {
        if (++i >= 128 || !boundaryAvailable(current) || current->sectionBreak()) return false;
    }
    const bool startAvailable = (allowScoreStart && !previous && &first == score->firstMeasure())
                                || (boundaryAvailable(previous) && previous->endBarLine());
    return current == &last && boundaryAvailable(&last)
           && (!requested.startBefore || (startAvailable && canSplitBefore(first)))
           && (!requested.endAfter || (last.endBarLine() && canSplitAfter(last)))
           && (!requested.startAfter || (boundaryAvailable(next) && canSplitBefore(*next)));
}

bool setBoundaries(Measure& first, Measure& last, mu::notation::INotationUndoStack& undo,
                   RepeatBoundaries requested, bool allowScoreStart)
{
    if (undo.isLocked() || !canSetBoundaries(first, last, requested, allowScoreStart)) {
        return false;
    }
    auto* score = first.score();
    const auto matches = [&]() {
        return (!requested.startBefore || first.repeatStart())
               && (!requested.endAfter || last.repeatEnd())
               && (!requested.startAfter || last.nextMeasure()->repeatStart());
    };
    if (matches() && (!requested.playCount || last.repeatCount() == requested.playCount)) {
        return true;
    }

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Set repeat barlines"));
    if (!score->undoStack()->hasActiveTransaction()) {
        undo.rollbackChanges();
        return false;
    }
    if (requested.startBefore && !first.repeatStart()) {
        if (const auto* previous = first.prevMeasure()) {
            score->undoChangeBarLineType(const_cast<BarLine*>(previous->endBarLine()), BarLineType::START_REPEAT, true);
        } else {
            // At the start of the score no previous end barline is available.
            first.undoChangeProperty(Pid::REPEAT_START, true);
            score->setUpdateAll();
        }
    }
    if (requested.endAfter && (!last.repeatEnd() || (requested.startAfter && !last.nextMeasure()->repeatStart()))) {
        const auto type = requested.startAfter ? BarLineType::END_START_REPEAT : BarLineType::END_REPEAT;
        score->undoChangeBarLineType(const_cast<BarLine*>(last.endBarLine()), type, true);
    }
    if (!matches()) {
        undo.rollbackChanges();
        return false;
    }
    if (requested.playCount && last.repeatCount() != requested.playCount) {
        last.undoChangeProperty(Pid::REPEAT_COUNT, requested.playCount);
        if (last.repeatCount() != requested.playCount) {
            undo.rollbackChanges();
            return false;
        }
    }
    undo.commitChanges();
    return true;
}
}

bool canSetRepeatBoundaries(const Measure& measure, RepeatBoundaries requested)
{
    return canSetBoundaries(measure, measure, requested, false);
}

bool setRepeatBoundaries(Measure& measure, mu::notation::INotationUndoStack& undo, RepeatBoundaries requested)
{
    return setBoundaries(measure, measure, undo, requested, false);
}

bool setRepeatSpanBoundaries(Measure& first, Measure& last, mu::notation::INotationUndoStack& undo,
                             RepeatBoundaries requested)
{
    return setBoundaries(first, last, undo, requested, true);
}


VoltaPlacement classifyVoltaPlacement(const Measure& first, const Measure& last)
{
    const auto* score = first.score();
    if (!score || last.score() != score || score != score->masterScore() || !score->masterScore()->excerpts().empty()
        || !score->nstaves() || score->readOnly() || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || first.tick() > last.tick() || last.endTick() > score->endTick()
        || score->tick2measure(first.tick()) != &first || score->tick2measure(last.tick()) != &last) {
        return VoltaPlacement::InvalidRange;
    }
    const Measure* measure = &first;
    while (measure && measure != &last) {
        if (!boundaryAvailable(measure) || measure->sectionBreak() || measure->next() != measure->nextMeasure()) {
            return VoltaPlacement::InvalidRange;
        }
        measure = measure->nextMeasure();
    }
    if (measure != &last || !boundaryAvailable(measure)) {
        return VoltaPlacement::InvalidRange;
    }

    const auto& spanners = score->spannerMap().map();
    if (std::any_of(spanners.cbegin(), spanners.cend(), [&](const auto& entry) {
        const auto* spanner = entry.second;
        return spanner && spanner->isVolta() && spanner->tick() < last.endTick() && spanner->tick2() > first.tick();
    })) {
        return VoltaPlacement::Overlap;
    }
    return VoltaPlacement::Available;
}

bool insertVolta(Measure& first, const Measure& last, mu::notation::INotationUndoStack& undo,
                 const std::vector<int>& passes, EndingHook hook, const muse::String& label)
{
    const auto uiLabel = label.toQString();
    if (undo.isLocked() || classifyVoltaPlacement(first, last) != VoltaPlacement::Available
        || passes.empty() || passes.size() > 32 || passes.front() < 1 || passes.back() > 99
        || std::adjacent_find(passes.begin(), passes.end(), std::greater_equal<int>()) != passes.end()
        || uiLabel.isEmpty() || uiLabel.size() > 160 || std::any_of(uiLabel.cbegin(), uiLabel.cend(), [](QChar c) {
        return !c.isPrint() || c == QLatin1Char('<') || c == QLatin1Char('>') || c == QLatin1Char('&');
    })) {
        return false;
    }

    auto* score = first.score();
    const auto beginTick = first.tick();
    const auto endTick = last.endTick();
    auto* volta = Factory::createVolta(score->dummy());
    volta->setTrack(0);
    volta->setTrack2(0);
    volta->setTick(beginTick);
    volta->setTick2(endTick);
    volta->setEndings(passes);
    volta->setEndHookType(hook == EndingHook::Open ? HookType::NONE : HookType::HOOK_90);
    volta->setText(label);

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Add repeat ending"));
    if (!score->undoStack()->hasActiveTransaction()) {
        delete volta;
        undo.rollbackChanges();
        return false;
    }
    score->undoAddElement(volta);
    const auto& spanners = score->spannerMap().map();
    if (!std::any_of(spanners.cbegin(), spanners.cend(), [volta](const auto& entry) { return entry.second == volta; })
        || volta->tick() != beginTick || volta->tick2() != endTick || volta->endings() != passes) {
        undo.rollbackChanges();
        return false;
    }
    score->setUpdateAll();
    undo.commitChanges();
    return true;
}

bool canInsertPairedEndings(const Measure& first, const Measure& last)
{
    const auto* next = last.nextMeasure();
    return next && classifyVoltaPlacement(first, *next) == VoltaPlacement::Available
        && canSetRepeatBoundaries(last, {false, true, false})
        && (!last.repeatEnd() || last.repeatCount() == 2);
}

bool insertPairedEndings(Measure& first, Measure& last, mu::notation::INotationUndoStack& undo)
{
    if (undo.isLocked() || !canInsertPairedEndings(first, last)) return false;
    auto* score = first.score();
    const auto* next = last.nextMeasure();
    const auto make = [&](Fraction begin, Fraction end, int pass, HookType hook, const muse::String& text) {
        auto result = std::unique_ptr<Volta>(Factory::createVolta(score->dummy()));
        result->setTrack(0);
        result->setTrack2(0);
        result->setTick(begin);
        result->setTick2(end);
        result->setEndings({pass});
        result->setEndHookType(hook);
        result->setText(text);
        return result;
    };
    auto one = make(first.tick(), last.endTick(), 1, HookType::HOOK_90, muse::String(u"1."));
    auto two = make(next->tick(), next->endTick(), 2, HookType::NONE, muse::String(u"2."));
    undo.prepareChanges(muse::TranslatableString("undoableAction", "Add repeat endings"));
    if (!score->undoStack()->hasActiveTransaction()) { undo.rollbackChanges(); return false; }
    if (!last.repeatEnd()) {
        score->undoChangeBarLineType(const_cast<BarLine*>(last.endBarLine()), BarLineType::END_REPEAT, true);
    }
    if (!last.repeatEnd() || last.repeatCount() != 2) {
        undo.rollbackChanges();
        return false;
    }
    const auto* firstEnding = one.get();
    const auto* secondEnding = two.get();
    score->undoAddElement(one.release());
    score->undoAddElement(two.release());
    const auto& map = score->spannerMap().map();
    const auto exists = [&](const Volta* ending) {
        return std::any_of(map.cbegin(), map.cend(), [&](const auto& pair) { return pair.second == ending; });
    };
    if (!exists(firstEnding) || !exists(secondEnding)) {
        undo.rollbackChanges();
        return false;
    }
    score->setUpdateAll();
    undo.commitChanges();
    return true;
}

bool editRepeatEnding(Volta& ending, mu::notation::INotationUndoStack& undo,
                      const std::vector<int>& passes, EndingHook hook, const muse::String* label)
{
    auto* score = ending.score();
    if (!score || score->readOnly() || !score->undoStack() || undo.isLocked() || score->undoStack()->hasActiveTransaction()
        || passes.empty() || passes.front() < 1
        || std::adjacent_find(passes.begin(), passes.end(), std::greater_equal<int>()) != passes.end()) {
        return false;
    }

    const auto linked = ending.linkList();
    if (std::any_of(linked.cbegin(), linked.cend(), [](const EngravingObject* item) {
        return !item || !item->score() || item->score()->readOnly();
    })) {
        return false;
    }

    const auto type = hook == EndingHook::Open ? HookType::NONE : HookType::HOOK_90;
    const auto currentType = ending.getProperty(Pid::END_HOOK_TYPE).value<HookType>();
    if (ending.endings() == passes && currentType == type && (!label || ending.text() == *label)) {
        return true;
    }

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Change repeat ending"));
    if (!score->undoStack()->hasActiveTransaction()) {
        undo.rollbackChanges();
        return false;
    }
    if (ending.endings() != passes) {
        ending.undoChangeProperty(Pid::VOLTA_ENDING, PropertyValue::fromValue(passes));
    }
    if (currentType != type) {
        ending.undoChangeProperty(Pid::END_HOOK_TYPE, PropertyValue(type));
    }

    if (label && ending.text() != *label) {
        ending.undoChangeProperty(Pid::BEGIN_TEXT, PropertyValue(*label));
    }
    if ((label && ending.text() != *label) || ending.endings() != passes || ending.getProperty(Pid::END_HOOK_TYPE).value<HookType>() != type) {
        undo.rollbackChanges();
        return false;
    }
    undo.commitChanges();
    return true;
}
}

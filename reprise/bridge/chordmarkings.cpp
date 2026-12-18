// SPDX-License-Identifier: GPL-3.0-only
#include "chordmarkings.h"

#include <memory>
#include <set>
#include <vector>

#include "engraving/dom/articulation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationundostack.h"

using namespace mu::engraving;

namespace reprise {
namespace {
struct DynamicAtChord {
    const Dynamic* item = nullptr;
    bool ambiguous = false;
};

DynamicAtChord dynamicAt(const Chord& chord)
{
    DynamicAtChord result;
    for (const auto* element : chord.segment()->annotations()) {
        if (element && element->isDynamic() && element->track() == chord.track()) {
            if (result.item) {
                return { nullptr, true };
            }
            result.item = toDynamic(element);
        }
    }
    return result;
}
}

size_t copyChordMarkings(const Chord& from, Chord& to, mu::notation::INotationUndoStack& undo, MarkFamilies families)
{
    auto* score = to.score();
    if (&from == &to || !score || from.score() != score || score->readOnly() || !score->undoStack()
        || undo.isLocked() || score->undoStack()->hasActiveTransaction() || !from.staff() || !to.staff()
        || !from.segment() || !to.segment() || from.segment()->element(from.track()) != &from
        || to.segment()->element(to.track()) != &to
        || from.staff()->timeStretch(from.tick()) != to.staff()->timeStretch(to.tick())) {
        return 0;
    }

    std::vector<std::unique_ptr<EngravingItem>> additions;
    if (families == MarkFamilies::Articulations || families == MarkFamilies::Both) {
        std::set<int> present;
        for (const auto* mark : to.articulations()) {
            present.insert(mark->subtype());
        }
        for (const auto* mark : from.articulations()) {
            if (mark->isArticulation() && present.insert(mark->subtype()).second) {
                auto copy = std::unique_ptr<Articulation>(mark->clone());
                copy->setOwnershipParent(&to);
                copy->setTrack(to.track());
                copy->setSelected(false);
                additions.push_back(std::move(copy));
            }
        }
    }
    const Dynamic* replaced = nullptr;
    if (families == MarkFamilies::Dynamics || families == MarkFamilies::Both) {
        const auto source = dynamicAt(from);
        const auto target = dynamicAt(to);
        if (!source.ambiguous && source.item && !target.ambiguous
            && (!target.item || source.item->dynamicType() != target.item->dynamicType()
                || source.item->xmlText() != target.item->xmlText())) {
            auto copy = std::unique_ptr<Dynamic>(source.item->clone());
            copy->setOwnershipParent(to.segment());
            copy->setTrack(to.track());
            copy->setSelected(false);
            additions.push_back(std::move(copy));
            replaced = target.item;
        }
    }
    if (additions.empty()) {
        return 0;
    }

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Copy markings"));
    if (!score->undoStack()->hasActiveTransaction()) {
        undo.rollbackChanges();
        return 0;
    }
    if (replaced) {
        score->undoRemoveElement(const_cast<Dynamic*>(replaced));
    }
    for (auto& mark : additions) {
        score->undoAddElement(mark.release());
    }
    undo.commitChanges();
    return additions.size();
}
}

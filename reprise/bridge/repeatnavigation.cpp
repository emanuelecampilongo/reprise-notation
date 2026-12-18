// SPDX-License-Identifier: GPL-3.0-only
#include "repeatnavigation.h"

#include <algorithm>
#include <memory>

#include "engraving/dom/factory.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/types/typesconv.h"
#include "notation/inotationundostack.h"
#include "translation.h"

using namespace mu::engraving;

namespace reprise {
namespace {
const MarkerTypeTableItem* markerPreset(const QString& preset)
{
    if (preset.size() > 20) {
        return nullptr;
    }
    const auto type = TConv::fromXml(preset.toStdString().c_str(), MarkerType::USER);
    switch (type) {
    case MarkerType::SEGNO:
    case MarkerType::VARSEGNO:
    case MarkerType::CODA:
    case MarkerType::VARCODA:
    case MarkerType::DA_CODA:
    case MarkerType::DA_DBLCODA:
    case MarkerType::FINE:
    case MarkerType::TOCODA:
    case MarkerType::TOCODASYM:
        break;
    default:
        return nullptr;
    }
    const auto it = std::find_if(markerTypeTable.cbegin(), markerTypeTable.cend(),
                                 [type](const auto& entry) { return entry.type == type; });
    return it == markerTypeTable.cend() ? nullptr : &*it;
}

const JumpTypeTableItem* jumpPreset(const QString& preset)
{
    JumpType type = JumpType::USER;
    if (preset == QLatin1String("dc")) type = JumpType::DC;
    else if (preset == QLatin1String("ds")) type = JumpType::DS;
    else if (preset == QLatin1String("dc-fine")) type = JumpType::DC_AL_FINE;
    else if (preset == QLatin1String("ds-fine")) type = JumpType::DS_AL_FINE;
    else if (preset == QLatin1String("dc-coda")) type = JumpType::DC_AL_CODA;
    else if (preset == QLatin1String("ds-coda")) type = JumpType::DS_AL_CODA;
    else if (preset == QLatin1String("dc-dblcoda")) type = JumpType::DC_AL_DBLCODA;
    else if (preset == QLatin1String("ds-dblcoda")) type = JumpType::DS_AL_DBLCODA;
    else if (preset == QLatin1String("dss")) type = JumpType::DSS;
    else if (preset == QLatin1String("dss-coda")) type = JumpType::DSS_AL_CODA;
    else if (preset == QLatin1String("dss-dblcoda")) type = JumpType::DSS_AL_DBLCODA;
    else if (preset == QLatin1String("dss-fine")) type = JumpType::DSS_AL_FINE;
    if (type == JumpType::USER) {
        return nullptr;
    }
    const auto it = std::find_if(jumpTypeTable.cbegin(), jumpTypeTable.cend(),
                                 [type](const auto& entry) { return entry.type == type; });
    return it == jumpTypeTable.cend() ? nullptr : &*it;
}

struct MarkerMatch {
    const Marker* marker = nullptr;
    int count = 0;
};

MarkerMatch matchingMarker(const Score& score, const muse::String& label)
{
    MarkerMatch match;
    for (auto* measure = score.firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (const auto* element : measure->el()) {
            if (element && element->isMarker() && toMarker(element)->label() == label) {
                ++match.count;
                match.marker = toMarker(element);
            }
        }
    }
    return match;
}

NavigationPlacement referencesAvailable(const Measure& measure, const JumpTypeTableItem& spec)
{
    const auto* score = measure.score();
    for (const auto* base = score->first(); base; base = base->next()) {
        if (base->sectionBreak()) {
            return NavigationPlacement::Sections;
        }
    }
    for (auto* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (const auto* element : m->el()) {
            if (element && element->isJump()) {
                return NavigationPlacement::OtherJump;
            }
        }
    }

    auto start = score->firstMeasure()->tick();
    const auto jumpTo = muse::String::fromAscii(spec.jumpTo.ascii());
    if (jumpTo != u"start") {
        const auto match = matchingMarker(*score, jumpTo);
        if (match.count != 1 || !match.marker->isSegno()) {
            return NavigationPlacement::InvalidReferences;
        }
        start = match.marker->measure()->tick();
    }
    if (start >= measure.tick()) {
        return NavigationPlacement::NoBackwardTarget;
    }

    const auto playUntil = muse::String::fromAscii(spec.playUntil.ascii());
    if (playUntil != u"end") {
        const auto match = matchingMarker(*score, playUntil);
        if (match.count != 1) {
            return NavigationPlacement::InvalidReferences;
        }
        // RepeatList resolves these labels. A stock double-Coda jump uses
        // the variant Coda marker as play-until, not a To Coda marker.
        const bool compatible = playUntil == u"fine" ? match.marker->markerType() == MarkerType::FINE
                                : playUntil == u"varcoda" ? match.marker->markerType() == MarkerType::VARCODA
                                : playUntil == u"coda" && match.marker->isToCoda();
        if (!compatible || match.marker->measure()->tick() <= start || match.marker->measure()->tick() >= measure.tick()) {
            return NavigationPlacement::InvalidReferences;
        }
    }
    if (!spec.continueAt.empty()) {
        const auto match = matchingMarker(*score, muse::String::fromAscii(spec.continueAt.ascii()));
        if (match.count != 1 || !match.marker->isCoda() || match.marker->measure()->tick() <= measure.tick()) {
            return NavigationPlacement::InvalidReferences;
        }
    }
    return NavigationPlacement::Available;
}
}

NavigationPlacement classifyNavigationMark(const Measure& measure, const QString& kind, const QString& preset)
{
    const auto* score = measure.score();
    if (!score || score != score->masterScore() || !score->masterScore()->excerpts().empty() || !score->nstaves()
        || score->readOnly() || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || score->tick2measure(measure.tick()) != &measure || measure.isMMRest() || measure.coveringMMRestOrThis() != &measure) {
        return NavigationPlacement::Unsupported;
    }
    if (kind == QLatin1String("marker")) {
        const auto* spec = markerPreset(preset);
        if (!spec) {
            return NavigationPlacement::Unsupported;
        }
        return matchingMarker(*score, muse::String::fromAscii(spec->label.ascii())).count > 0
               ? NavigationPlacement::DuplicateLabel : NavigationPlacement::Available;
    }
    if (kind == QLatin1String("jump")) {
        const auto* spec = jumpPreset(preset);
        return spec ? referencesAvailable(measure, *spec) : NavigationPlacement::Unsupported;
    }
    return NavigationPlacement::Unsupported;
}

NavigationPlacement insertNavigationMark(Measure& measure, mu::notation::INotationUndoStack& undo,
                                         const QString& kind, const QString& preset)
{
    const auto placement = classifyNavigationMark(measure, kind, preset);
    if (placement != NavigationPlacement::Available) {
        return placement;
    }
    if (undo.isLocked()) {
        return NavigationPlacement::Failed;
    }

    auto* score = measure.score();
    std::unique_ptr<EngravingItem> element;
    if (kind == QLatin1String("marker")) {
        const auto* spec = markerPreset(preset);
        auto marker = std::unique_ptr<Marker>(Factory::createMarker(&measure));
        marker->setMarkerType(spec->type);
        if (marker->label() != muse::String::fromAscii(spec->label.ascii())) {
            return NavigationPlacement::Failed;
        }
        element = std::move(marker);
    } else {
        const auto* spec = jumpPreset(preset);
        auto jump = std::unique_ptr<Jump>(Factory::createJump(&measure));
        jump->setJumpType(spec->type);
        if (jump->jumpType() != spec->type) {
            return NavigationPlacement::Failed;
        }
        element = std::move(jump);
    }
    element->setTrack(0);
    element->styleChanged();

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Add repeat navigation mark"));
    if (!score->undoStack()->hasActiveTransaction()) {
        undo.rollbackChanges();
        return NavigationPlacement::Failed;
    }
    const auto* placed = element.get();
    score->undoAddElement(element.release());
    if (std::find(measure.el().cbegin(), measure.el().cend(), placed) == measure.el().cend()) {
        undo.rollbackChanges();
        return NavigationPlacement::Failed;
    }
    score->setUpdateAll();
    undo.commitChanges();
    return NavigationPlacement::Available;
}
}

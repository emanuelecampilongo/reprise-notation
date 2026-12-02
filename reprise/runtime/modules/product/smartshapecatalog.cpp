// SPDX-License-Identifier: GPL-3.0-only
#include "smartshapecatalog.h"

#include "engraving/dom/glissando.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/trill.h"
#include "palette/internal/palettecreator.h"
#include "log.h"

namespace reprise {
using namespace mu::engraving;

Shape classifyShape(const EngravingItem& element)
{
    switch (element.type()) {
    case ElementType::SLUR: {
        const auto* slur = toSlur(&element);
        return slur->isHammerOnPullOff() || slur->isIncoming() || slur->isOutgoing() ? Shape::Count : Shape::Slur;
    }
    case ElementType::HAIRPIN:
        switch (toHairpin(&element)->hairpinType()) {
        case HairpinType::CRESC_HAIRPIN: return Shape::Crescendo;
        case HairpinType::DIM_HAIRPIN: return Shape::Diminuendo;
        case HairpinType::CRESC_LINE: return Shape::CrescendoLine;
        case HairpinType::DIM_LINE: return Shape::DiminuendoLine;
        }
        break;
    case ElementType::OTTAVA:
        switch (toOttava(&element)->ottavaType()) {
        case OttavaType::OTTAVA_8VA: return Shape::OctaveUp;
        case OttavaType::OTTAVA_8VB: return Shape::OctaveDown;
        case OttavaType::OTTAVA_15MA: return Shape::FifteenthUp;
        case OttavaType::OTTAVA_15MB: return Shape::FifteenthDown;
        default: break;
        }
        break;
    case ElementType::GLISSANDO:
        switch (toGlissando(&element)->glissandoType()) {
        case GlissandoType::STRAIGHT: return Shape::StraightGlissando;
        case GlissandoType::WAVY: return Shape::WavyGlissando;
        }
        break;
    case ElementType::TRILL:
        switch (toTrill(&element)->trillType()) {
        case TrillType::TRILL_LINE: return Shape::Trill;
        case TrillType::UPPRALL_LINE: return Shape::UpPrall;
        case TrillType::DOWNPRALL_LINE: return Shape::DownPrall;
        case TrillType::PRALLPRALL_LINE: return Shape::PrallPrall;
        default: break;
        }
        break;
    case ElementType::PEDAL: {
        const auto* pedal = toPedal(&element);
        const auto begin = pedal->beginHookType();
        const auto end = pedal->endHookType();
        if (!pedal->lineVisible()) {
            return begin == HookType::NONE && end == HookType::ROSETTE ? Shape::PedalStar : Shape::Count;
        }
        if (begin == HookType::NONE && end == HookType::HOOK_90) {
            return Shape::PedalLine;
        }
        if (begin == HookType::HOOK_90 && end == HookType::HOOK_90) {
            return Shape::PedalHooks;
        }
        if (begin == HookType::HOOK_90 && end == HookType::HOOK_45) {
            return Shape::PedalEndAngle;
        }
        if (begin == HookType::HOOK_45 && end == HookType::HOOK_45) {
            return Shape::PedalAngles;
        }
        if (begin == HookType::HOOK_45 && end == HookType::HOOK_90) {
            return Shape::PedalStartAngle;
        }
        break;
    }
    case ElementType::TEXTLINE: {
        const auto* line = toTextLine(&element);
        if (!line->lineVisible() || !line->continueText().empty() || !line->endText().empty()) {
            break;
        }
        const auto begin = line->beginHookType();
        const auto end = line->endHookType();
        if (!line->diagonal() && begin == HookType::NONE && end == HookType::HOOK_90) {
            // These are the literal musical texts of the native presets, independent of palette labels.
            if (line->systemFlag() && line->beginText() == u"System") {
                return Shape::SystemLine;
            }
            if (!line->systemFlag() && line->beginText() == u"Staff") {
                return Shape::StaffLine;
            }
        }
        if (line->diagonal() && !line->systemFlag() && line->beginText().empty()) {
            if (begin == HookType::NONE && end == HookType::NONE) {
                return Shape::Line;
            }
            if (begin == HookType::NONE && end == HookType::ARROW) {
                return Shape::RightArrow;
            }
            if (begin == HookType::ARROW && end == HookType::NONE) {
                return Shape::LeftArrow;
            }
        }
        break;
    }
    default:
        break;
    }
    return Shape::Count;
}

std::vector<mu::palette::PaletteCellPtr> smartShapeCatalog(const muse::modularity::ContextPtr& context)
{
    mu::palette::PaletteCreator creator(context);
    auto cells = std::vector<mu::palette::PaletteCellPtr>(static_cast<size_t>(Shape::Count));
    for (const auto& palette : { creator.newLinesPalette(), creator.newArpeggioPalette() }) {
        for (const auto& candidate : palette->cells()) {
            const auto shape = classifyShape(*candidate->element);
            if (shape != Shape::Count && !cells[int(shape)]) {
                cells[int(shape)] = candidate;
            }
        }
    }
    for (size_t index = 0; index < cells.size(); ++index) {
        if (!cells[index]) {
            LOGW() << "Missing native Smart Shape preset " << index;
        }
    }
    return cells;
}
}

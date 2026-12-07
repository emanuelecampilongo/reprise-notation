// SPDX-License-Identifier: GPL-3.0-only
#include "smartshapecatalog.h"

#include "engraving/dom/glissando.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/trill.h"
#include "engraving/dom/vibrato.h"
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
        case OttavaType::OTTAVA_22MA: return Shape::TwentySecondUp;
        case OttavaType::OTTAVA_22MB: return Shape::TwentySecondDown;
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
    case ElementType::VIBRATO:
        switch (toVibrato(&element)->vibratoType()) {
        case VibratoType::GUITAR_VIBRATO: return Shape::GuitarVibrato;
        case VibratoType::GUITAR_VIBRATO_WIDE: return Shape::GuitarVibratoWide;
        case VibratoType::VIBRATO_SAWTOOTH: return Shape::SawtoothVibrato;
        case VibratoType::VIBRATO_SAWTOOTH_WIDE: return Shape::SawtoothVibratoWide;
        default: break;
        }
        break;
    case ElementType::GRADUAL_TEMPO_CHANGE:
        switch (toGradualTempoChange(&element)->tempoChangeType()) {
        case GradualTempoChangeType::Ritardando: return Shape::Ritardando;
        case GradualTempoChangeType::Rallentando: return Shape::Rallentando;
        case GradualTempoChangeType::Accelerando: return Shape::Accelerando;
        case GradualTempoChangeType::Allargando: return Shape::Allargando;
        case GradualTempoChangeType::Calando: return Shape::Calando;
        case GradualTempoChangeType::Lentando: return Shape::Lentando;
        case GradualTempoChangeType::Morendo: return Shape::Morendo;
        case GradualTempoChangeType::Precipitando: return Shape::Precipitando;
        case GradualTempoChangeType::Smorzando: return Shape::Smorzando;
        case GradualTempoChangeType::Sostenuto: return Shape::SostenutoTempo;
        case GradualTempoChangeType::Stringendo: return Shape::Stringendo;
        default: break;
        }
        break;
    case ElementType::LET_RING: return Shape::LetRing;
    case ElementType::PALM_MUTE: return Shape::PalmMute;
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
            if (!line->systemFlag() && line->beginText() == u"VII") {
                return Shape::BarreLine;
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

}

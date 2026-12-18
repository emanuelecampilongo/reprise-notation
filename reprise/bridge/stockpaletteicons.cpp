// SPDX-License-Identifier: GPL-3.0-only
#include "stockpaletteicons.h"
#include "anchoredmark.h"

#include <utility>
#ifdef REPRISE_HAVE_STOCK_PALETTE
#include <QIcon>
#include <algorithm>
#include <cmath>
#include "engraving/ipalettescoreprovider.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/volta.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/trill.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/vibrato.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/fermata.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chordline.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/types/symnames.h"
#include "engraving/types/typesconv.h"
#include "palette/internal/palettecreator.h"
#include "palette/internal/palettecelliconengine.h"
using namespace mu::engraving;
#endif

namespace reprise {
StockPaletteIcons::StockPaletteIcons(muse::modularity::ContextPtr context, QObject* parent, std::function<bool()> allowed)
    : QObject(parent), m_context(std::move(context)), m_allowed(std::move(allowed))
{
}

QVariantMap StockPaletteIcons::icon(const QString& palette, const QString& item, const QVariantMap& appearance) const
{
#ifdef REPRISE_HAVE_STOCK_PALETTE
    if (!m_context || (m_allowed && !m_allowed()) || item.isEmpty() || item.size() > 48 || appearance.size() > 5) {
        return {};
    }
    const bool clefs = palette == QLatin1String("clefs");
    const bool keys = palette == QLatin1String("key-signatures");
    const bool meters = palette == QLatin1String("time-signatures");
    const bool repeats = palette == QLatin1String("repeat-navigation");
    const bool lines = palette == QLatin1String("lines");
    const bool arpeggios = palette == QLatin1String("arpeggios-glissandos");
    const bool tempo = palette == QLatin1String("tempo");
    const bool dynamics = palette == QLatin1String("dynamics");
    const bool articulations = palette == QLatin1String("articulations");
    const bool ornaments = palette == QLatin1String("ornaments");
    const bool fermatas = palette == QLatin1String("breaths-fermatas");
    const bool fingerings = palette == QLatin1String("fingerings");
    const bool guitar = palette == QLatin1String("guitar");
    const bool tremolos = palette == QLatin1String("tremolos");
    const bool handbells = palette == QLatin1String("handbells");
    if (!clefs && !keys && !meters && !repeats && !lines && !arpeggios && !tempo && !dynamics
        && !articulations && !ornaments && !fermatas && !fingerings && !guitar && !tremolos && !handbells) {
        return {};
    }
    if (meters && item == QLatin1String("custom")) {
        const int n = appearance.value("n").toInt();
        const int d = appearance.value("d").toInt();
        const auto top = appearance.value("top").toString();
        const auto bottom = appearance.value("bottom").toString();
        if (n < 1 || n > 128 || d < 1 || d > 64 || (d & (d - 1)) || top.size() > 32 || bottom.size() > 32
            || top.contains('<') || top.contains('>') || bottom.contains('<') || bottom.contains('>')) {
            return {};
        }
        const auto provider = muse::modularity::ioc(m_context)->resolve<IPaletteScoreProvider>("reprise_bridge");
        if (!provider || !provider->paletteScore()) {
            return {};
        }
        auto meter = Factory::makeTimeSig(provider->paletteScore()->dummy());
        meter->setSig(Fraction(n, d));
        meter->setNumeratorString(muse::String::fromQString(top));
        meter->setDenominatorString(muse::String::fromQString(bottom));
        auto preview = std::make_shared<mu::palette::PaletteCell>(m_context, meter, QString());
        preview->drawStaff = true;
        preview->mag = 0.8;
        return {{QStringLiteral("icon"), QVariant::fromValue(QIcon(new mu::palette::PaletteCellIconEngine(preview, 1.0)))}};
    }
    auto& stock = m_catalogs[palette];
    if (!stock) {
        const auto provider = muse::modularity::ioc(m_context)->resolve<IPaletteScoreProvider>("reprise_bridge");
        if (!provider || !provider->paletteScore()) {
            return {};
        }
        mu::palette::PaletteCreator creator(m_context);
        stock = clefs ? creator.newClefsPalette() : keys ? creator.newKeySigPalette()
                : meters ? creator.newTimePalette() : repeats ? creator.newRepeatsPalette() : lines ? creator.newLinesPalette() : arpeggios ? creator.newArpeggioPalette() : tempo ? creator.newTempoPalette()
                : dynamics ? creator.newDynamicsPalette() : articulations ? creator.newArticulationsPalette()
                : ornaments ? creator.newOrnamentsPalette() : fermatas ? creator.newBreathPalette() : guitar ? creator.newGuitarPalette() : tremolos ? creator.newTremoloPalette()
                : handbells ? creator.newHandbellsPalette() : creator.newFingeringPalette();
    }
    for (const auto& cell : stock->cells()) {
        if (!cell || !cell->element) {
            continue;
        }
        const auto* el = cell->element.get();
        bool matches = false;
        if (clefs && el->isClef()) {
            matches = TConv::toXml(toClef(el)->clefType()).ascii() == item.toStdString();
        } else if (keys && el->isKeySig()) {
            const auto& key = toKeySig(el)->keySigEvent();
            matches = (key.isAtonal() ? QStringLiteral("atonal") : QString::number(int(key.concertKey()))) == item;
        } else if (meters && el->isTimeSig()) {
            const auto* meter = toTimeSig(el);
            const auto notation = meter->timeSigType() == TimeSigType::FOUR_FOUR ? QStringLiteral("common")
                                  : meter->timeSigType() == TimeSigType::ALLA_BREVE ? QStringLiteral("cut")
                                  : meter->timeSigType() == TimeSigType::CUT_BACH ? QStringLiteral("cut-bach")
                                  : meter->timeSigType() == TimeSigType::CUT_TRIPLE ? QStringLiteral("cut-triple")
                                  : meter->timeSigType() == TimeSigType::NORMAL ? QStringLiteral("numeric") : QString();
            matches = !notation.isEmpty() &&
                      QStringLiteral("%1/%2:%3").arg(meter->sig().numerator()).arg(meter->sig().denominator()).arg(notation) == item;
        } else if (repeats && el->isBarLine() && item.startsWith(QLatin1String("barline:"))) {
            const auto code = item.mid(8).toStdString();
            matches = TConv::toXml(toBarLine(el)->barLineType()).ascii() == code;
        } else if (repeats && el->isVolta() && item.startsWith(QLatin1String("volta:"))) {
            const auto* volta = toVolta(el);
            const auto endings = volta->endings();
            matches = endings.size() == 1
                      && item == QStringLiteral("volta:%1:%2").arg(endings.front())
                         .arg(volta->voltaType() == Volta::Type::OPEN ? QStringLiteral("open") : QStringLiteral("closed"));
        } else if (repeats && el->isMarker() && item.startsWith(QLatin1String("marker:"))) {
            const auto code = item.mid(7).toStdString();
            matches = TConv::toXml(toMarker(el)->markerType()).ascii() == code;
        } else if (repeats && el->isJump() && item.startsWith(QLatin1String("jump:"))) {
            static const std::pair<JumpType, QLatin1String> ids[] = {
                {JumpType::DC, QLatin1String("dc")}, {JumpType::DS, QLatin1String("ds")},
                {JumpType::DC_AL_FINE, QLatin1String("dcalfine")}, {JumpType::DS_AL_FINE, QLatin1String("dsalfine")},
                {JumpType::DC_AL_CODA, QLatin1String("dcalcoda")}, {JumpType::DS_AL_CODA, QLatin1String("dsalcoda")},
                {JumpType::DC_AL_DBLCODA, QLatin1String("dcaldblcoda")}, {JumpType::DS_AL_DBLCODA, QLatin1String("dsaldblcoda")},
                {JumpType::DSS, QLatin1String("dss")}, {JumpType::DSS_AL_CODA, QLatin1String("dssalcoda")},
                {JumpType::DSS_AL_DBLCODA, QLatin1String("dssaldblcoda")}, {JumpType::DSS_AL_FINE, QLatin1String("dssalfine")}
            };
            const auto typeId = toJump(el)->jumpType();
            matches = std::any_of(std::begin(ids), std::end(ids), [&](const auto& entry) {
                return entry.first == typeId && item.mid(5) == entry.second;
            });
        } else if (lines) {
            switch (el->type()) {
            case ElementType::SLUR:
                matches = item == QLatin1String("slur");
                break;
            case ElementType::HAIRPIN: {
                const auto type = static_cast<const Hairpin*>(el)->hairpinType();
                matches = (item == QLatin1String("hairpin:cresc-wedge") && type == HairpinType::CRESC_HAIRPIN)
                          || (item == QLatin1String("hairpin:dim-wedge") && type == HairpinType::DIM_HAIRPIN)
                          || (item == QLatin1String("hairpin:cresc-line") && type == HairpinType::CRESC_LINE)
                          || (item == QLatin1String("hairpin:dim-line") && type == HairpinType::DIM_LINE);
                break;
            }
            case ElementType::OTTAVA: {
                static const std::pair<OttavaType, QLatin1String> ids[] {
                    {OttavaType::OTTAVA_8VA, QLatin1String("ottava:8va")}, {OttavaType::OTTAVA_8VB, QLatin1String("ottava:8vb")},
                    {OttavaType::OTTAVA_15MA, QLatin1String("ottava:15ma")}, {OttavaType::OTTAVA_15MB, QLatin1String("ottava:15mb")},
                    {OttavaType::OTTAVA_22MA, QLatin1String("ottava:22ma")}, {OttavaType::OTTAVA_22MB, QLatin1String("ottava:22mb")}
                };
                const auto type = static_cast<const Ottava*>(el)->ottavaType();
                matches = std::any_of(std::begin(ids), std::end(ids), [&](const auto& pair) {
                    return pair.first == type && item == pair.second;
                });
                break;
            }
            case ElementType::TRILL:
                matches = item.startsWith(QLatin1String("trill:"))
                          && TConv::toXml(static_cast<const Trill*>(el)->trillType()).ascii() == item.mid(6).toStdString();
                break;
            case ElementType::VIBRATO:
                matches = item.startsWith(QLatin1String("vibrato:"))
                          && TConv::toXml(static_cast<const Vibrato*>(el)->vibratoType()).ascii() == item.mid(8).toStdString();
                break;
            case ElementType::LET_RING:
                matches = item == QLatin1String("let-ring");
                break;
            case ElementType::PALM_MUTE:
                matches = item == QLatin1String("palm-mute");
                break;
            case ElementType::PEDAL: {
                const auto* pedal = static_cast<const Pedal*>(el);
                const auto hook = [](HookType type) {
                    if (type == HookType::HOOK_90) return QStringLiteral("90");
                    if (type == HookType::HOOK_45) return QStringLiteral("45");
                    if (type == HookType::ROSETTE) return QStringLiteral("star");
                    if (type == HookType::NONE) return QStringLiteral("none");
                    return QStringLiteral("unknown");
                };
                const auto key = QStringLiteral("pedal:%1:%2:%3").arg(hook(pedal->beginHookType()), hook(pedal->endHookType()),
                                                                     pedal->lineVisible() ? QStringLiteral("line") : QStringLiteral("text"));
                matches = key == item;
                break;
            }
            case ElementType::TEXTLINE: {
                const auto* line = static_cast<const TextLine*>(el);
                if (line->diagonal()) {
                    matches = (item == QLatin1String("line:arrow-left") && line->beginHookType() == HookType::ARROW)
                              || (item == QLatin1String("line:arrow-right") && line->endHookType() == HookType::ARROW)
                              || (item == QLatin1String("line:plain") && line->beginHookType() == HookType::NONE
                                  && line->endHookType() == HookType::NONE);
                } else if (line->endHookType() == HookType::HOOK_90) {
                    matches = (item == QLatin1String("text-line:system") && line->systemFlag())
                              || (item == QLatin1String("text-line:barre") && !line->systemFlag() && line->beginText() == u"VII")
                              || (item == QLatin1String("text-line:staff") && !line->systemFlag() && line->beginText() == u"Staff");
                }
                break;
            }
            default:
                break;
            }
        } else if (arpeggios && el->type() == ElementType::GLISSANDO) {
            matches = item.startsWith(QLatin1String("glissando:"))
                      && TConv::toXml(static_cast<const Glissando*>(el)->glissandoType()).ascii() == item.mid(10).toStdString();
        } else if (arpeggios && el->type() == ElementType::ARPEGGIO) {
            const auto type = static_cast<const Arpeggio*>(el)->arpeggioType();
            matches = (item == QLatin1String("arpeggio:normal") && type == ArpeggioType::NORMAL)
                      || (item == QLatin1String("arpeggio:up") && type == ArpeggioType::UP)
                      || (item == QLatin1String("arpeggio:down") && type == ArpeggioType::DOWN)
                      || (item == QLatin1String("arpeggio:upStraight") && type == ArpeggioType::UP_STRAIGHT)
                      || (item == QLatin1String("arpeggio:downStraight") && type == ArpeggioType::DOWN_STRAIGHT);
        } else if (arpeggios && el->type() == ElementType::CHORDLINE) {
            const auto* line = static_cast<const ChordLine*>(el);
            const auto type = line->chordLineType();
            const auto code = type == ChordLineType::FALL ? QStringLiteral("fall")
                              : type == ChordLineType::DOIT ? QStringLiteral("doit")
                              : type == ChordLineType::PLOP ? QStringLiteral("plop")
                              : type == ChordLineType::SCOOP ? QStringLiteral("scoop") : QString();
            const auto form = line->isWavy() ? QStringLiteral("Wavy")
                              : line->isStraight() ? QStringLiteral("Straight") : QString();
            matches = !code.isEmpty() && (!line->isWavy() || line->isStraight()) && item == QStringLiteral("chord-line:") + code + form;
        } else if (handbells && el->type() == ElementType::ARTICULATION) {
            const auto* articulation = static_cast<const Articulation*>(el);
            if (item.startsWith(QLatin1String("text:"))) {
                const auto mark = AnchoredMark::parse(QStringLiteral("articulationText"), item.mid(5));
                matches = mark && articulation->textType() == mark->articulationText();
            } else {
                const auto mark = AnchoredMark::parse(QStringLiteral("articulation"), item);
                matches = mark && articulation->symId() == mark->symbol();
            }
        } else if (articulations && el->type() == ElementType::ARTICULATION) {
            matches = SymNames::nameForSymId(static_cast<const Articulation*>(el)->symId()).ascii() == item.toStdString();
        } else if (ornaments && el->type() == ElementType::ORNAMENT) {
            matches = SymNames::nameForSymId(static_cast<const Ornament*>(el)->symId()).ascii() == item.toStdString();
        } else if (fermatas && el->type() == ElementType::FERMATA) {
            matches = SymNames::nameForSymId(static_cast<const Fermata*>(el)->symId()).ascii() == item.toStdString();
        } else if (fingerings && el->type() == ElementType::FINGERING) {
            const auto* finger = static_cast<const Fingering*>(el);
            matches = finger->textStyleType() == TextStyleType::FINGERING && finger->xmlText().toQString() == item;
        } else if (guitar && el->type() == ElementType::FINGERING) {
            const auto* finger = static_cast<const Fingering*>(el);
            const auto colon = item.indexOf(QLatin1Char(':'));
            const auto kind = colon < 0 ? QString() : item.left(colon);
            const auto requested = AnchoredMark::parse(kind, item.mid(colon + 1));
            matches = requested && requested->kind() == AnchoredMark::Kind::Fingering
                      && (kind == QLatin1String("guitarRightFingering") || kind == QLatin1String("guitarLeftFingering")
                          || kind == QLatin1String("stringNumber"))
                      && finger->textStyleType() == requested->fingeringStyle() && finger->xmlText().toQString() == requested->text();
        } else if (tremolos && el->type() == ElementType::TREMOLO_SINGLECHORD) {
            const auto requested = AnchoredMark::parse(QStringLiteral("tremolo"), item);
            matches = requested && static_cast<const TremoloSingleChord*>(el)->tremoloType() == requested->tremolo();
        } else if (tempo && el->type() == ElementType::GRADUAL_TEMPO_CHANGE) {
            matches = TConv::toXml(static_cast<const GradualTempoChange*>(el)->tempoChangeType()).ascii() == item.toStdString();
        } else if (dynamics && el->type() == ElementType::DYNAMIC) {
            matches = TConv::toXml(static_cast<const Dynamic*>(el)->dynamicType()).ascii() == item.toStdString();
        }
        if (!matches) {
            continue;
        }
        const auto clampedValue = [&appearance](const QString& name, qreal fallback, qreal low, qreal high) -> qreal {
            bool valid = false;
            const auto v = appearance.value(name).toDouble(&valid);
            return valid && std::isfinite(v) ? std::clamp(qreal(v), low, high) : fallback;
        };
        auto preview = std::make_shared<mu::palette::PaletteCell>(m_context, cell->element, cell->name);
        preview->mag = clampedValue(QStringLiteral("scale"), cell->mag, 0.1, 10.0);
        preview->xoffset = clampedValue(QStringLiteral("xOffset"), cell->xoffset, -10.0, 10.0);
        preview->yoffset = clampedValue(QStringLiteral("yOffset"), cell->yoffset, -10.0, 10.0);
        preview->drawStaff = appearance.value(QStringLiteral("drawStaff"), cell->drawStaff).toBool();
        return {{QStringLiteral("icon"), QVariant::fromValue(QIcon(new mu::palette::PaletteCellIconEngine(preview, stock->mag())))},
                {QStringLiteral("name"), cell->translatedName()}};
    }
#else
    Q_UNUSED(palette);
    Q_UNUSED(item);
    Q_UNUSED(appearance);
#endif
    return {};
}

}

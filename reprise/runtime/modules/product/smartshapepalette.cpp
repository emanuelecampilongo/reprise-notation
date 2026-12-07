// SPDX-License-Identifier: GPL-3.0-only
#include "smartshapepalette.h"

#include "engraving/dom/engravingitem.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/playtechannotation.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/systemtext.h"
#include "engraving/types/typesconv.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chordline.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/fermata.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/types/symnames.h"
#include "palette/internal/palettetree.h"
#include "palette/internal/palettecreator.h"
#include "productsettings.h"
#include "translation.h"

#include <QTimer>

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <utility>

namespace reprise {
namespace {
using namespace mu::palette;
constexpr auto FORMAT = "application/reprise/smart-shape-cell";
constexpr auto SOURCE_FORMAT = "application/reprise/smart-shape-source";
const auto FAVORITES = QStringLiteral("favorites");
constexpr std::array DEFAULT_FAVORITES = {
    Shape::Slur, Shape::Crescendo, Shape::Diminuendo, Shape::CrescendoLine, Shape::DiminuendoLine,
    Shape::OctaveUp, Shape::OctaveDown, Shape::FifteenthUp, Shape::PedalLine, Shape::PedalStar,
    Shape::Trill, Shape::StraightGlissando, Shape::WavyGlissando
};

using mu::engraving::ElementType;
using mu::engraving::SymId;
using mu::engraving::SymNames;

QString musicalSymbolKey(const char* type, SymId id)
{
    return id == SymId::noSym ? QString() : QString::fromLatin1(type) + QString::fromLatin1(SymNames::nameForSymId(id).ascii());
}

QString shapeKey(Shape shape)
{
    return shape == Shape::Count ? QString() : QString::number(int(shape));
}


QString articulationKey(const mu::engraving::EngravingItem& element)
{
    using namespace mu::engraving;
    switch (element.type()) {
    case ElementType::ARTICULATION: {
        const auto* articulation = toArticulation(&element);
        switch (articulation->textType()) {
        case ArticulationTextType::TD: return QStringLiteral("articulation-text:TD");
        case ArticulationTextType::BD: return QStringLiteral("articulation-text:BD");
        case ArticulationTextType::RT: return QStringLiteral("articulation-text:RT");
        case ArticulationTextType::PL: return QStringLiteral("articulation-text:PL");
        case ArticulationTextType::SB: return QStringLiteral("articulation-text:SB");
        case ArticulationTextType::VIB: return QStringLiteral("articulation-text:VIB");
        default: return musicalSymbolKey("articulation:", articulation->symId());
        }
    }
    case ElementType::ORNAMENT:
        return musicalSymbolKey("ornament:", toOrnament(&element)->symId());
    case ElementType::FERMATA:
        return musicalSymbolKey("fermata:", toFermata(&element)->symId());
    case ElementType::FINGERING: {
        const auto* fingering = toFingering(&element);
        const auto value = fingering->xmlText().toQString();
        if (value.size() != 1) {
            return {};
        }
        const QChar digit = value.at(0);
        const auto key = [&](const char* style, const QString& nativeValues) {
            return nativeValues.contains(digit) ? QString::fromLatin1(style) + value : QString();
        };
        switch (fingering->textStyleType()) {
        case TextStyleType::FINGERING: return key("fingering:standard:", QStringLiteral("012345"));
        case TextStyleType::RH_GUITAR_FINGERING: return key("fingering:guitar-rh:", QStringLiteral("pimac"));
        case TextStyleType::LH_GUITAR_FINGERING: return key("fingering:guitar-lh:", QStringLiteral("012345T"));
        case TextStyleType::STRING_NUMBER: return key("fingering:string:", QStringLiteral("0123456789"));
        default: return {};
        }
    }
    case ElementType::ARPEGGIO: {
        switch (toArpeggio(&element)->arpeggioType()) {
        case ArpeggioType::NORMAL: return QStringLiteral("arpeggio:normal");
        case ArpeggioType::UP: return QStringLiteral("arpeggio:up");
        case ArpeggioType::DOWN: return QStringLiteral("arpeggio:down");
        case ArpeggioType::UP_STRAIGHT: return QStringLiteral("arpeggio:up-straight");
        case ArpeggioType::DOWN_STRAIGHT: return QStringLiteral("arpeggio:down-straight");
        default: return {};
        }
    }
    case ElementType::CHORDLINE: {
        const auto* line = toChordLine(&element);
        if (line->isWavy() && !line->isStraight()) {
            return {};
        }
        QString type;
        switch (line->chordLineType()) {
        case ChordLineType::FALL: type = QStringLiteral("fall"); break;
        case ChordLineType::DOIT: type = QStringLiteral("doit"); break;
        case ChordLineType::PLOP: type = QStringLiteral("plop"); break;
        case ChordLineType::SCOOP: type = QStringLiteral("scoop"); break;
        default: return {};
        }
        const auto form = line->isWavy() ? QStringLiteral("wavy")
                          : line->isStraight() ? QStringLiteral("straight") : QStringLiteral("curved");
        return QStringLiteral("chord-line:") + type + ':' + form;
    }
    case ElementType::TREMOLO_SINGLECHORD: {
        switch (static_cast<const TremoloSingleChord&>(element).tremoloType()) {
        case TremoloType::R8: return QStringLiteral("tremolo:8");
        case TremoloType::R16: return QStringLiteral("tremolo:16");
        case TremoloType::R32: return QStringLiteral("tremolo:32");
        case TremoloType::R64: return QStringLiteral("tremolo:64");
        case TremoloType::R128: return QStringLiteral("tremolo:128");
        case TremoloType::R256: return QStringLiteral("tremolo:256");
        case TremoloType::BUZZ_ROLL: return QStringLiteral("tremolo:buzz-roll");
        default: return {};
        }
    }
    default:
        return {};
    }
}

constexpr std::array CHARACTER_EXPRESSIONS { "dolce", "cantabile", "espressivo", "marcato", "grazioso", "sostenuto",
                                             "agitato", "con brio", "leggiero", "maestoso", "tranquillo", "solo", "tutti" };
const auto QUARTER_80 = QStringLiteral("<sym>metNoteQuarterUp</sym> = 80");
const auto QUARTER_120 = QStringLiteral("<sym>metNoteQuarterUp</sym> = 120");
const std::array DEFAULT_EXPRESSION_DYNAMICS {
    QStringLiteral("dynamic:pp"), QStringLiteral("dynamic:p"), QStringLiteral("dynamic:mp"), QStringLiteral("dynamic:mf"),
    QStringLiteral("dynamic:f"), QStringLiteral("dynamic:ff"), QStringLiteral("dynamic:fp"), QStringLiteral("dynamic:sfz"),
    QStringLiteral("dynamic:sffz"), QStringLiteral("dynamic:sfp")
};

bool expressionTechniqueInMore(const mu::engraving::EngravingItem& element)
{
    using namespace mu::engraving;
    if (element.type() != ElementType::PLAYTECH_ANNOTATION) {
        return false;
    }
    const auto type = static_cast<const PlayTechAnnotation&>(element).techniqueType();
    return type == PlayingTechniqueType::Distortion || type == PlayingTechniqueType::Overdrive || type == PlayingTechniqueType::JazzTone;
}

QString expressionKey(const mu::engraving::EngravingItem& element)
{
    using namespace mu::engraving;
    if (element.type() == ElementType::DYNAMIC) {
        const auto type = toDynamic(&element)->dynamicType();
        if (type != DynamicType::OTHER) {
            const QString text = QString::fromLatin1(TConv::toXml(type).ascii());
            if (!text.isEmpty() && (text.size() > 1 || text == "p" || text == "f")) {
                return QStringLiteral("dynamic:") + text;
            }
        }
    } else if (element.type() == ElementType::TEMPO_TEXT) {
        const auto text = static_cast<const TempoText&>(element).xmlText().toQString();
        if (!text.isEmpty()) {
            return QStringLiteral("tempo:") + text;
        }
    } else if (element.type() == ElementType::SYSTEM_TEXT) {
        const auto& text = static_cast<const SystemText&>(element);
        if (text.swing()) {
            return text.swingParameters().swingUnit != 0 ? QStringLiteral("rhythm:swing") : QStringLiteral("rhythm:straight");
        }
    } else if (element.type() == ElementType::PLAYTECH_ANNOTATION) {
        const auto& technique = static_cast<const PlayTechAnnotation&>(element);
        // Handbell annotations also use this native type but belong in Articolazioni.
        if (!technique.isHandbellsSymbol()) {
            return QStringLiteral("technique:") + technique.xmlText().toQString();
        }
    } else if (element.type() == ElementType::EXPRESSION) {
        const auto text = static_cast<const Expression&>(element).xmlText().toQString();
        for (const auto* preset : CHARACTER_EXPRESSIONS) {
            if (text == QString::fromLatin1(preset)) {
                return QStringLiteral("character:") + text;
            }
        }
    }
    return {};
}

const auto DEFAULT_ARTICULATION = QStringLiteral("fermata:fermataAbove");
const std::array DEFAULT_ARTICULATION_FAVORITES = {
    QStringLiteral("articulation:articStaccatoAbove"),
    QStringLiteral("articulation:articAccentAbove"),
    QStringLiteral("articulation:articAccentStaccatoAbove"),
    QStringLiteral("articulation:articTenutoAbove"),
    QStringLiteral("articulation:articTenutoStaccatoAbove"),
    QStringLiteral("articulation:articTenutoAccentAbove"),
    DEFAULT_ARTICULATION,
    QStringLiteral("articulation:articMarcatoAbove"),
    QStringLiteral("articulation:articStaccatissimoAbove"),
    QStringLiteral("ornament:ornamentTrill"),
    QStringLiteral("ornament:ornamentTurn"),
    QStringLiteral("ornament:ornamentTurnInverted"),
    QStringLiteral("ornament:ornamentShortTrill"),
    QStringLiteral("articulation:stringsHarmonic")
};
const std::array EXPERIMENTAL_ARTICULATION_FAVORITES = {
    DEFAULT_ARTICULATION,
    QStringLiteral("articulation:articStaccatoAbove"),
    QStringLiteral("articulation:articAccentAbove"),
    QStringLiteral("articulation:articTenutoAbove"),
    QStringLiteral("articulation:articMarcatoAbove"),
    QStringLiteral("articulation:articStaccatissimoAbove")
};

class ShapePaletteController final : public UserPaletteController
{
public:
    ShapePaletteController(SmartShapePalette& panel, PaletteTreeModel& model, const muse::modularity::ContextPtr& context)
        : UserPaletteController(&model, &model, context, &panel), m_panel(panel) {}

    bool applyPaletteElement(const QModelIndex& index, Qt::KeyboardModifiers) override
    {
        return m_panel.choose(index);
    }

    bool insert(const QModelIndex& parent, int row, const QVariantMap& data, Qt::DropAction action) override
    {
        if (dropAction(data, action, parent, false) != Qt::MoveAction) {
            return false;
        }
        const auto source = sourceGrid(data);
        const auto cell = PaletteCell::fromMimeData(data.value(FORMAT).toByteArray(), iocContext());
        const auto actual = m_panel.indexFor(m_panel.keyForCell(cell.get()), source);
        auto* model = m_panel.model();
        if (!actual.isValid() || actual.parent() != source) {
            return false;
        }
        const int to = row < 0 ? model->rowCount(parent) : std::min(row, model->rowCount(parent));
        return model->moveRow(source, actual.row(), parent, to);
    }
    void remove(const QModelIndex& index) override { m_panel.moveToMore(index); }

    void removeSelection(const QModelIndexList& indexes, const QModelIndex& parent) override
    {
        QList<QPersistentModelIndex> cells;
        for (const auto& cell : indexes) {
            if (cell.parent() == parent) {
                cells.push_back(QPersistentModelIndex(cell));
            }
        }
        // PaletteTreeModel emits remove + insert and invalidates indexes in the moved row.
        for (auto i = cells.crbegin(); i != cells.crend(); ++i) {
            m_panel.moveToMore(*i);
        }
    }

    bool insertNewItem(const QModelIndex&, int, const QString&) override { return false; }
    bool canEdit(const QModelIndex& index) const override { return m_panel.isPrimary(index) || m_panel.isPrimary(index.parent()); }

    bool move(const QModelIndex& source, int row, const QModelIndex& dest, int to) override
    {
        auto* tree = m_panel.model();
        if (!source.isValid() || source != dest || source.model() != tree) {
            return false;
        }
        const int count = tree->rowCount(source);
        return row >= 0 && row < count && to >= 0 && to < count && row != to && tree->moveRow(source, row, dest, to);
    }

    Qt::DropAction dropAction(const QVariantMap& data, Qt::DropAction action, const QModelIndex& parent, bool internal) const override
    {
        if (action != Qt::MoveAction || !parent.isValid() || parent.model() != m_panel.model() || !data.contains(FORMAT)) {
            return Qt::IgnoreAction;
        }
        const auto source = sourceGrid(data);
        if (!source.isValid()) {
            return Qt::IgnoreAction;
        }
        const bool accepted = internal ? source == parent : m_panel.pairedGrids(source, parent);
        return accepted ? Qt::MoveAction : Qt::IgnoreAction;
    }

private:
    QModelIndex sourceGrid(const QVariantMap& data) const
    {
        return m_panel.dragSourceGrid(data);
    }

    SmartShapePalette& m_panel;
};
}

SmartShapePalette::SmartShapePalette(const muse::modularity::ContextPtr& context, QObject* parent, Mode mode)
    : QObject(parent),
    m_mode(mode),
    m_settingsRoot(mode == Mode::Expression ? QStringLiteral("expressionPalette/")
                   : mode == Mode::Articulation ? QStringLiteral("articulationPalette/") : QStringLiteral("smartShape/")),
    m_groupSettings(m_settingsRoot + "groups/")
{
    using namespace mu::palette;
    using S = Shape;
    auto tree = std::make_shared<PaletteTree>();
    auto settings = productSettings();
    PaletteCreator creator(context);

    const auto defaultPalettes = creator.newDefaultPaletteTree();
    const auto nativePalettes = creator.newMasterPaletteTree();
    if (m_mode == Mode::Expression) {
        // Clone the native expression template to keep its staff anchor, style and placement.
        for (const auto& source : { nativePalettes, defaultPalettes }) {
            for (const auto& palette : source->palettes) {
                if (palette->type() == Palette::Type::Tempo) {
                    // Start from MuseScore's own quarter-note metronome template.
                    PaletteCellPtr metronome;
                    for (const auto& cell : palette->cells()) {
                        if (cell && cell->element && cell->element->type() == ElementType::TEMPO_TEXT) {
                            const auto& native = static_cast<const mu::engraving::TempoText&>(*cell->element);
                            if (native.xmlText().toQString() == QUARTER_80) {
                                auto copy = std::shared_ptr<mu::engraving::TempoText>(native.clone());
                                copy->setXmlText(muse::String::fromQString(QUARTER_120));
                                copy->setTempo(mu::engraving::BeatsPerSecond(2.0));
                                metronome = std::make_shared<PaletteCell>(context, copy, QStringLiteral("120 BPM"));
                                metronome->mag = cell->mag;
                                break;
                            }
                        }
                    }
                    if (metronome) {
                        palette->insertCells(0, { metronome });
                    }
                    continue;
                }
                if (palette->type() != Palette::Type::Text) {
                    continue;
                }
                std::shared_ptr<mu::engraving::Expression> prototype;
                for (const auto& cell : palette->cells()) {
                    if (cell && cell->element && cell->element->type() == ElementType::EXPRESSION) {
                        prototype = std::static_pointer_cast<mu::engraving::Expression>(cell->element);
                        break;
                    }
                }
                if (!prototype) {
                    continue;
                }
                for (const auto* preset : CHARACTER_EXPRESSIONS) {
                    auto expression = std::shared_ptr<mu::engraving::Expression>(prototype->clone());
                    expression->setXmlText(muse::String::fromAscii(preset));
                    palette->insertCells(palette->cells().size(),
                                         { std::make_shared<PaletteCell>(context, expression, QString::fromLatin1(preset)) });
                }
            }
        }
    }
    // Keep dense preset tiles legible without altering the engraving that is placed on the score.
    // Clamp rather than multiply: the cell magnification survives drag-and-drop and saved layouts.
    const auto capCellPreviewSize = [this](const PaletteCellPtr& cell) {
        using namespace mu::engraving;
        if (!cell || !cell->element) {
            return;
        }
        const auto& element = *cell->element;
        if (element.type() == ElementType::GRADUAL_TEMPO_CHANGE) {
            const auto& tempo = static_cast<const GradualTempoChange&>(element);
            const qreal cap = tempo.tempoChangeType() == GradualTempoChangeType::Precipitando ? 0.72 : 0.86;
            cell->mag = std::min(cell->mag, cap);
        } else if (m_mode == Mode::Expression) {
            if (element.type() == ElementType::TEMPO_TEXT) {
                const auto& tempo = static_cast<const TempoText&>(element);
                if (!tempo.xmlText().toQString().contains(QStringLiteral("<sym>"))) {
                    cell->mag = std::min(cell->mag, qreal(1.10));
                }
            } else if (element.type() == ElementType::SYSTEM_TEXT) {
                cell->mag = std::min(cell->mag, qreal(1.10));
            } else if (element.type() == ElementType::PLAYTECH_ANNOTATION) {
                const auto type = static_cast<const PlayTechAnnotation&>(element).techniqueType();
                if (type == PlayingTechniqueType::Overdrive || type == PlayingTechniqueType::JazzTone) {
                    cell->mag = std::min(cell->mag, qreal(0.76));
                }
            }
        }
    };
    int nextRow = 0;
    const auto addGrid = [&](const std::vector<PaletteCellPtr>& cells, Palette::Type type, qreal mag) {
        auto palette = std::make_shared<Palette>(context, type);
        palette->setMag(mag);
        palette->setGridSize(75, 30);
        std::for_each(cells.begin(), cells.end(), capCellPreviewSize);
        palette->insertCells(0, cells);
        tree->append(palette);
        return nextRow++;
    };
    const auto groupId = [](Palette::Type type) -> QString {
        switch (type) {
        case Palette::Type::Line: return "lines";
        case Palette::Type::Dynamic: return "dynamics";
        case Palette::Type::Articulation: return "articulations";
        case Palette::Type::Arpeggio: return "phrasing";
        case Palette::Type::Breath: return "fermatas";
        case Palette::Type::Fingering: return "fingerings";
        case Palette::Type::Tremolo: return "tremolos";
        case Palette::Type::Pitch: return "pitch";
        case Palette::Type::Ornament: return "ornaments";
        case Palette::Type::Keyboard: return "piano";
        case Palette::Type::Guitar: return "guitar";
        case Palette::Type::Tempo: return "tempo";
        case Palette::Type::Repeat: return "repeats";
        default: return QStringLiteral("palette-%1").arg(int(type));
        }
    };
    const auto shapeForCell = [this](const PaletteCellPtr& cell) { return keyForCell(cell.get()); };

    using CellsByShape = std::map<QString, PaletteCellPtr>;
    using CellList = std::vector<PaletteCellPtr>;
    CellsByShape allShapes;
    std::vector<QString> catalogOrder;
    const auto isCatalogGroup = [this](Palette::Type type) {
        return m_mode != Mode::Expression || type == Palette::Type::Dynamic || type == Palette::Type::Text
               || type == Palette::Type::Tempo;
    };
    for (const auto& source : { nativePalettes, defaultPalettes }) {
        for (const auto& palette : source->palettes) {
            if (!isCatalogGroup(palette->type())) {
                continue;
            }
            for (const auto& cell : palette->cells()) {
                const auto shape = shapeForCell(cell);
                if (!shape.isEmpty() && allShapes.emplace(shape, cell).second) {
                    catalogOrder.push_back(shape);
                }
            }
        }
    }

    if (m_mode != Mode::SmartShape) {
        for (const auto& id : catalogOrder) {
            m_catalogKeys.insert(id);
        }
    }

    const auto addGroup = [&](const QString& id, const QString& label, Palette::Type type, qreal mag,
                              const CellList& primary, const CellList& more, bool expanded) {
        const auto key = m_groupSettings + id;
        const int row = addGrid(primary, type, mag);
        const int moreRow = addGrid(more, type, mag);
        m_groups.push_back({ id, label, row, moreRow, settings.value(key + "/visible", m_mode != Mode::SmartShape || id == FAVORITES).toBool(),
                             settings.value(key + "/expanded", expanded).toBool() });
    };
    const auto restore = [&](const QVariantList& saved, const CellsByShape& allowed, std::set<QString>& seen, CellList& output) {
        for (const auto& data : saved) {
            const auto cell = PaletteCell::fromMimeData(data.toByteArray(), context);
            const auto shape = shapeForCell(cell);
            if (allowed.contains(shape) && seen.insert(shape).second) {
                output.push_back(cell);
            }
        }
    };

    if (m_mode != Mode::Expression) {
        // Favorites own independent cells: moving or editing one must not change its native counterpart.
        // The historical favorites are the initial layout, not a limit on the presets the user can add.
        const auto favoritesKey = m_groupSettings + FAVORITES;
        const bool savedFavorites = settings.contains(favoritesKey + "/primary") || settings.contains(favoritesKey + "/more");
        const auto oldPrimary = settings.value("smartShape/grid0").toList();
        const auto oldMore = settings.value("smartShape/grid1").toList();
        const bool legacyFavorites = m_mode == Mode::SmartShape && !savedFavorites && settings.contains("smartShape/grid0");
        std::set<QString> favoriteSeen;
        CellList favorites;
        CellList favoriteMore;
        const auto appendFavorite = [&](const QString& shape, CellList& target) {
            if (const auto native = allShapes.find(shape); native != allShapes.end() && !favoriteSeen.contains(shape)) {
                const auto copy = PaletteCell::fromMimeData(native->second->toMimeData(), context);
                if (shapeForCell(copy) == shape) {
                    favoriteSeen.insert(shape);
                    target.push_back(copy);
                }
            }
        };

        bool experimentalFavorites = false;
        if (m_mode == Mode::Articulation && savedFavorites && !settings.contains(m_settingsRoot + "favoritesVersion")) {
            // Old builds persisted every group's layout even on unrelated moves. Replace the old
            // seed only if both grids still exactly match its unmodified cells and ordering.
            const auto serialized = [&](const QString& id) -> QByteArray {
                const auto native = allShapes.find(id);
                if (native == allShapes.end()) {
                    return {};
                }
                const auto copy = PaletteCell::fromMimeData(native->second->toMimeData(), context);
                return copy ? copy->toMimeData() : QByteArray();
            };
            QVariantList experimentalPrimary;
            for (const auto& id : EXPERIMENTAL_ARTICULATION_FAVORITES) {
                experimentalPrimary.push_back(serialized(id));
            }
            QVariantList experimentalMore;
            for (const auto& id : catalogOrder) {
                const auto type = allShapes.at(id)->element->type();
                if ((type == ElementType::ARTICULATION || type == ElementType::ORNAMENT || type == ElementType::FERMATA)
                    && std::find(EXPERIMENTAL_ARTICULATION_FAVORITES.begin(), EXPERIMENTAL_ARTICULATION_FAVORITES.end(), id)
                       == EXPERIMENTAL_ARTICULATION_FAVORITES.end()) {
                    experimentalMore.push_back(serialized(id));
                }
            }
            experimentalFavorites = settings.value(favoritesKey + "/primary").toList() == experimentalPrimary
                                    && settings.value(favoritesKey + "/more").toList() == experimentalMore;
        }
        if ((savedFavorites && !experimentalFavorites) || legacyFavorites) {
            restore(savedFavorites ? settings.value(favoritesKey + "/primary").toList() : oldPrimary, allShapes, favoriteSeen, favorites);
            restore(savedFavorites ? settings.value(favoritesKey + "/more").toList() : oldMore, allShapes, favoriteSeen, favoriteMore);
        } else if (m_mode == Mode::Articulation) {
            for (const auto& shape : DEFAULT_ARTICULATION_FAVORITES) {
                appendFavorite(shape, favorites);
            }
        } else {
            for (const auto shape : DEFAULT_FAVORITES) {
                appendFavorite(shapeKey(shape), favorites);
            }
        }
        for (const auto& shape : catalogOrder) {
            appendFavorite(shape, favoriteMore);
        }
        addGroup(FAVORITES, muse::qtrc("reprise/smartshape", "Favorites"),
                 m_mode == Mode::Articulation ? Palette::Type::Articulation : Palette::Type::Line, 0.8, favorites, favoriteMore, true);
    }

    // In Reprise 1.2.1, moving one item saved every Smart Shape
    // group, including untouched copies of a hard-coded primary/More split. Migrate those copies
    // to the native defaults, but leave any changed order, cell metadata or partition intact.
    const auto wasInLegacyMore = [](S shape) {
        switch (shape) {
        case S::FifteenthUp:
        case S::FifteenthDown:
        case S::TwentySecondUp:
        case S::TwentySecondDown:
        case S::UpPrall:
        case S::DownPrall:
        case S::PrallPrall:
        case S::PedalHooks:
        case S::PedalEndAngle:
        case S::PedalAngles:
        case S::PedalStartAngle:
            return true;
        default:
            return false;
        }
    };
    const bool migrateExpressionLayout = m_mode == Mode::Expression && !settings.contains(m_settingsRoot + "layoutVersion");
    const bool migrateNativeGroups = m_mode == Mode::SmartShape && !settings.contains(m_settingsRoot + "nativeDefaultsVersion");
    for (const auto& native : nativePalettes->palettes) {
        if (!isCatalogGroup(native->type())) {
            continue;
        }
        CellsByShape allowed;
        std::vector<QString> nativeOrder;
        QVariantList legacyPrimary;
        QVariantList legacyMore;
        for (const auto& cell : native->cells()) {
            const auto shape = shapeForCell(cell);
            if (!shape.isEmpty() && allowed.emplace(shape, cell).second) {
                nativeOrder.push_back(shape);
                if (migrateNativeGroups) {
                    (wasInLegacyMore(classifyShape(*cell->element)) ? legacyMore : legacyPrimary).push_back(cell->toMimeData());
                }
            }
        }

        // Match by native palette type and musical identity, not translated tooltip text.
        // Entries in the default tree are primary; entries only in the master tree stay in More.
        std::vector<QString> defaultOrder;
        std::set<QString> defaultSeen;
        const auto primary = std::find_if(defaultPalettes->palettes.begin(), defaultPalettes->palettes.end(),
                                          [&native](const auto& palette) { return palette->type() == native->type(); });
        if (primary != defaultPalettes->palettes.end()) {
            for (const auto& cell : (*primary)->cells()) {
                const auto shape = shapeForCell(cell);
                if (!shape.isEmpty() && cell->visible
                    && (m_mode != Mode::Expression || !expressionTechniqueInMore(*cell->element))
                    && defaultSeen.insert(shape).second) {
                    defaultOrder.push_back(shape);
                    allowed.emplace(shape, cell);
                }
            }
        }
        if (allowed.empty()) {
            continue;
        }

        const bool character = m_mode == Mode::Expression && native->type() == Palette::Type::Text;
        const auto id = character ? QStringLiteral("character") : groupId(native->type());
        const auto key = m_groupSettings + id;
        if (m_mode == Mode::Expression && native->type() == Palette::Type::Dynamic) {
            defaultOrder.assign(DEFAULT_EXPRESSION_DYNAMICS.begin(), DEFAULT_EXPRESSION_DYNAMICS.end());
            std::erase_if(defaultOrder, [&](const auto& shape) { return !allowed.contains(shape); });
        }
        const auto savedPrimary = settings.value(key + "/primary").toList();
        const auto savedMore = settings.value(key + "/more").toList();
        const bool legacyDefaults = migrateNativeGroups && savedPrimary == legacyPrimary && savedMore == legacyMore;
        std::set<QString> seen;
        CellList primaryCells;
        CellList extraCells;
        if (!legacyDefaults && !(migrateExpressionLayout && (id == "dynamics" || character))) {
            restore(savedPrimary, allowed, seen, primaryCells);
            restore(savedMore, allowed, seen, extraCells);
        }
        for (const auto& shape : defaultOrder) {
            if (seen.insert(shape).second) {
                primaryCells.push_back(allowed.at(shape));
            }
        }
        for (const auto& shape : nativeOrder) {
            if (seen.insert(shape).second) {
                extraCells.push_back(allowed.at(shape));
            }
        }
        addGroup(id, character ? muse::qtrc("reprise/expression", "Text Directions") : native->translatedName(),
                 native->type(), native->mag(), primaryCells, extraCells, id == "dynamics");
    }

    const auto savedOrder = settings.value(m_groupSettings + "order").toStringList();
    const auto position = [this, &savedOrder](const Group& group) {
        if (group.id == FAVORITES) {
            return qsizetype(-1);
        }
        const auto index = savedOrder.indexOf(group.id);
        if (index >= 0) {
            return index;
        }
        if (m_mode == Mode::Expression) {
            // Respect existing custom group order and put the new Tempo group after text by default.
            return savedOrder.size() + (group.id == "dynamics" ? 0 : group.id == "character" ? 1 : 2);
        }
        return savedOrder.size();
    };
    std::stable_sort(m_groups.begin(), m_groups.end(), [&](const Group& left, const Group& right) {
        return position(left) < position(right);
    });
    m_model = new PaletteTreeModel(tree, context, this);
    m_controller = new ShapePaletteController(*this, *m_model, context);
    const auto defaultActive = m_mode == Mode::Expression ? QStringLiteral("dynamic:mf")
                               : m_mode == Mode::Articulation ? DEFAULT_ARTICULATION : shapeKey(Shape::Crescendo);
    m_active = settings.value(m_settingsRoot + "selected", defaultActive).toString();
    m_activeGroup = settings.value(m_groupSettings + "selected", m_mode == Mode::Expression ? QStringLiteral("dynamics") : FAVORITES).toString();
    if (m_mode == Mode::Expression && m_activeGroup == FAVORITES) {
        m_activeGroup.clear();
    }
    m_activeInMore = settings.value(m_groupSettings + "selectedInMore", false).toBool();
    if (migrateExpressionLayout) {
        saveOrder();
        settings.setValue(m_settingsRoot + "layoutVersion", 1);
    }
    if (!activeIndex().isValid()) {
        m_active.clear();
        for (int row = 0; row < m_model->rowCount() && m_active.isEmpty(); ++row) {
            m_active = toolId(m_model->index(0, 0, m_model->index(row, 0)));
        }
    }
    connect(m_model, &PaletteTreeModel::treeChanged, this, [this]() {
        if (!m_saveQueued) {
            m_saveQueued = true;
            QTimer::singleShot(0, this, [this]() {
                m_saveQueued = false;
                saveOrder();
                emit activeChanged();
            });
        }
    });
}

QVariantList SmartShapePalette::groups() const
{
    QVariantList result;
    for (const auto& group : m_groups) {
        result.push_back(QVariantMap { { "id", group.id }, { "label", group.label },  { "hasExtra", group.moreRow >= 0 } });
    }
    return result;
}

QVariantMap SmartShapePalette::groupFlags() const
{
    QVariantMap result;
    for (const auto& group : m_groups) {
        result.insert(group.id, QVariantMap { { "visible", group.visible }, { "expanded", group.expanded } });
    }
    return result;
}

QVariantMap SmartShapePalette::dragData(const QVariantMap& data, const QModelIndex& grid) const
{
    if (!grid.isValid() || grid.model() != m_model || grid.parent().isValid()) {
        return {};
    }
    // Never expose the score's native element MIME type from Smart Shape.
    return { { FORMAT, data.value(mu::palette::PaletteCell::mimeDataFormat) },
             { SOURCE_FORMAT, m_settingsRoot.toLatin1() + QByteArray::number(grid.row()) } };
}

QModelIndex SmartShapePalette::groupIndex(const QString& id, bool extra) const
{
    for (const auto& group : m_groups) {
        if (group.id == id) {
            return m_model->index(extra ? group.moreRow : group.row, 0);
        }
    }
    return {};
}

void SmartShapePalette::setGroupFlag(const QString& id, const QString& key, bool Group::* flag, bool value)
{
    for (auto& group : m_groups) {
        if (group.id == id && group.*flag != value) {
            group.*flag = value;
            productSettings().setValue(m_groupSettings + id + key, value);
            emit groupsChanged();
            return;
        }
    }
}

void SmartShapePalette::setGroupVisible(const QString& id, bool visible)
{
    setGroupFlag(id, "/visible", &Group::visible, visible);
}

void SmartShapePalette::setGroupExpanded(const QString& id, bool expanded)
{
    setGroupFlag(id, "/expanded", &Group::expanded, expanded);
}

QModelIndex SmartShapePalette::indexFor(const QString& tool, const QModelIndex& grid) const
{
    if (tool.isEmpty()) {
        return {};
    }
    if (grid.isValid()) {
        for (int i = 0; i < m_model->rowCount(grid); ++i) {
            const auto index = m_model->index(i, 0, grid);
            if (toolId(index) == tool) {
                return index;
            }
        }
        return {};
    }
    for (const auto& group : m_groups) {
        for (const int row : { group.row, group.moreRow }) {
            const auto index = indexFor(tool, m_model->index(row, 0));
            if (index.isValid()) {
                return index;
            }
        }
    }
    return {};
}

bool SmartShapePalette::supportsArticulation(const mu::engraving::EngravingItem& element)
{
    return !articulationKey(element).isEmpty();
}

bool SmartShapePalette::containsArticulation(const mu::engraving::EngravingItem& element) const
{
    return m_mode == Mode::Articulation && m_catalogKeys.contains(articulationKey(element));
}

bool SmartShapePalette::containsExpression(const mu::engraving::EngravingItem& element) const
{
    if (element.type() == ElementType::DYNAMIC && toDynamic(&element)->hasCustomText()) {
        return false;
    }
    return m_mode == Mode::Expression && m_catalogKeys.contains(expressionKey(element));
}

QString SmartShapePalette::keyForCell(const PaletteCell* cell) const
{
    if (!cell || !cell->element) {
        return {};
    }
    const auto& element = *cell->element;
    return m_mode == Mode::Expression ? expressionKey(element)
           : m_mode == Mode::Articulation ? articulationKey(element) : shapeKey(classifyShape(element));
}

QString SmartShapePalette::toolId(const QModelIndex& index) const
{
    if (index.model() != m_model || !index.parent().isValid()) {
        return {};
    }
    return keyForCell(index.data(PaletteTreeModel::PaletteCellRole).value<const PaletteCell*>());
}

QString SmartShapePalette::groupId(const QModelIndex& index) const
{
    if (toolId(index).isEmpty()) {
        return {};
    }
    const int row = index.parent().row();
    for (const auto& group : m_groups) {
        if (row == group.row || row == group.moreRow) {
            return group.id;
        }
    }
    return {};
}

PaletteCellPtr SmartShapePalette::cell(const QString& group, const QString& tool) const
{
    for (const bool more : { false, true }) {
        const auto grid = groupIndex(group, more);
        if (grid.isValid()) {
            const auto idx = indexFor(tool, grid);
            if (idx.isValid()) {
                return m_model->findCell(idx);
            }
        }
    }
    return {};
}

QModelIndex SmartShapePalette::dragSourceGrid(const QVariantMap& data) const
{
    // Reject cross-tool drags, even when both catalogs have a grid at the same row.
    const auto token = data.value(SOURCE_FORMAT).toByteArray();
    const auto prefix = m_settingsRoot.toLatin1();
    if (!token.startsWith(prefix)) {
        return {};
    }
    bool ok = false;
    const int row = token.mid(prefix.size()).toInt(&ok);
    return ok ? m_model->index(row, 0) : QModelIndex {};
}

QModelIndex SmartShapePalette::activeIndex() const
{
    if (m_activeGroup.isEmpty()) {
        return indexFor(m_active);
    }
    const auto preferred = groupIndex(m_activeGroup, m_activeInMore);
    const auto alternate = groupIndex(m_activeGroup, !m_activeInMore);
    if (preferred.isValid()) {
        if (const auto index = indexFor(m_active, preferred); index.isValid()) {
            return index;
        }
    }
    if (alternate.isValid()) {
        if (const auto index = indexFor(m_active, alternate); index.isValid()) {
            return index;
        }
    }
    return indexFor(m_active);
}

mu::palette::PaletteCellPtr SmartShapePalette::preset() const
{
    return m_model->findCell(activeIndex());
}

bool SmartShapePalette::isPrimary(const QModelIndex& index) const
{
    return index.isValid() && index.model() == m_model && !index.parent().isValid()
           && std::any_of(m_groups.begin(), m_groups.end(), [index](const Group& group) { return group.row == index.row(); });
}

bool SmartShapePalette::pairedGrids(const QModelIndex& first, const QModelIndex& second) const
{
    if (!first.isValid() || !second.isValid() || first.model() != m_model || second.model() != m_model
        || first.parent().isValid() || second.parent().isValid()) {
        return false;
    }
    for (const auto& group : m_groups) {
        if ((first.row() == group.row && second.row() == group.moreRow)
            || (first.row() == group.moreRow && second.row() == group.row)) {
            return true;
        }
    }
    return false;
}

void SmartShapePalette::moveToMore(const QModelIndex& index)
{
    const auto source = index.parent();
    if (!isPrimary(source)) {
        return;
    }
    for (const auto& group : m_groups) {
        if (group.row == source.row()) {
            const auto destination = m_model->index(group.moreRow, 0);
            m_model->moveRow(source, index.row(), destination, m_model->rowCount(destination));
            return;
        }
    }
}

void SmartShapePalette::addToPrimary(const QString& id, const QModelIndexList& indexes)
{
    const auto source = groupIndex(id, true);
    const auto destination = groupIndex(id, false);
    if (!source.isValid() || !destination.isValid()) {
        return;
    }

    // Remember tools rather than rows: each move changes indexes in the source grid.
    std::vector<QString> selected;
    for (int row = 0; row < m_model->rowCount(source); ++row) {
        const auto cell = m_model->index(row, 0, source);
        if (indexes.contains(cell)) {
            selected.push_back(toolId(cell));
        }
    }
    for (const auto& shape : selected) {
        const auto cell = indexFor(shape, source);
        if (cell.parent() == source) {
            m_model->moveRow(source, cell.row(), destination, m_model->rowCount(destination));
        }
    }
}

void SmartShapePalette::moveGroup(const QString& sourceId, const QString& targetId, bool after)
{
    if (sourceId == FAVORITES || sourceId == targetId || (targetId == FAVORITES && !after)) {
        return;
    }
    const auto find = [this](const QString& id) {
        return std::find_if(m_groups.begin(), m_groups.end(), [&id](const Group& group) { return group.id == id; });
    };
    const auto from = find(sourceId);
    const auto target = find(targetId);
    if (from == m_groups.end() || target == m_groups.end()) {
        return;
    }
    auto moved = *from;
    m_groups.erase(from);
    auto dest = find(targetId);
    if (after) {
        ++dest;
    }
    m_groups.insert(dest, std::move(moved));

    QStringList order;
    for (const auto& group : m_groups) {
        order.push_back(group.id);
    }
    productSettings().setValue(m_groupSettings + "order", order);
    emit groupOrderChanged();
}

void SmartShapePalette::saveOrder()
{
    auto settings = productSettings();
    for (const auto& group : m_groups) {
        const auto save = [&](int row, const QString& name) {
            const auto parent = m_model->index(row, 0);
            QVariantList data;
            for (int i = 0; i < m_model->rowCount(parent); ++i) {
                const auto* cell = m_model->index(i, 0, parent).data(mu::palette::PaletteTreeModel::PaletteCellRole)
                                   .value<const mu::palette::PaletteCell*>();
                if (cell) {
                    data.push_back(cell->toMimeData());
                }
            }
            settings.setValue(m_groupSettings + group.id + name, data);
        };
        save(group.row, "/primary");
        save(group.moreRow, "/more");
    }
    settings.setValue(m_settingsRoot + "nativeDefaultsVersion", 1);
    if (m_mode == Mode::Articulation) {
        settings.setValue(m_settingsRoot + "favoritesVersion", 1);
    }
}

bool SmartShapePalette::choose(const QModelIndex& index)
{
    const auto tool = toolId(index);
    const auto id = groupId(index);
    if (tool.isEmpty() || id.isEmpty()) {
        return false;
    }
    const bool inMore = index.parent() == groupIndex(id, true);
    if (m_active != tool || m_activeGroup != id || m_activeInMore != inMore) {
        m_active = tool;
        m_activeGroup = id;
        m_activeInMore = inMore;
        auto settings = productSettings();
        settings.setValue(m_settingsRoot + "selected", m_mode == Mode::SmartShape ? QVariant(m_active.toInt()) : QVariant(m_active));
        settings.setValue(m_groupSettings + "selected", m_activeGroup);
        settings.setValue(m_groupSettings + "selectedInMore", m_activeInMore);
        emit activeChanged();
    }
    emit presetActivated();
    return true;
}
}

// SPDX-License-Identifier: GPL-3.0-only

#include "cleftool.h"

#include <algorithm>
#include <utility>

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QDropEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QMimeData>
#include <QJsonArray>
#include <QJsonDocument>
#include <QWindow>

#include "engraving/dom/clef.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/timesig.h"
#include "engraving/types/typesconv.h"
#include "global/iglobalconfiguration.h"
#include "log.h"
#include "extensions/iextensionsregister.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"
#include "palette/internal/palettecelliconengine.h"
#include "palette/internal/palettecreator.h"
#include "palette/internal/ipaletteprovider.h"
#include "playback/iplaybackcontroller.h"
#include "translation.h"

#include "clefedit.h"
#include "productsettings.h"
#include "smartshapegesture.h"
#include "smartshapepalette.h"
#include "timeedit.h"

namespace reprise {
namespace {
using namespace mu::engraving;
using namespace mu::notation;

constexpr auto CLEF_MODULE = "reprise_product";
const muse::extensions::ExtensionUri CLEF_PLUGIN("extension://reprise/product");

constexpr auto ADDED_CLEFS = "clefPicker/addedClefs";
constexpr auto HIDDEN_CLEFS = "clefPicker/hiddenClefs";
constexpr auto CLEF_PROPERTIES = "clefPicker/properties";
constexpr auto CUSTOM_TIMES = "timePicker/customSignatures";

QString clefKey(ClefType type)
{
    return QString(TConv::toXml(type).toQLatin1String());
}

class PickerModel : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    virtual int selected() const = 0;
    Q_INVOKABLE void confirm() { m_confirmed = selected() >= 0; }
    void cancel() { m_confirmed = false; }
    bool confirmed() const { return m_confirmed; }

private:
    bool m_confirmed = false;
};

class GridPickerModel : public PickerModel, public muse::async::Asyncable
{
    Q_OBJECT
    Q_PROPERTY(QVariantList primary READ primary NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList additional READ additional NOTIFY catalogChanged)
    Q_PROPERTY(int selected READ selected WRITE setSelected NOTIFY selectionChanged)
    Q_PROPERTY(bool isAdditionalSelected READ isAdditionalSelected NOTIFY selectionChanged)

public:
    GridPickerModel(const QString& settingsRoot, std::shared_ptr<muse::IInteractive> interactive, QObject* parent)
        : PickerModel(parent), m_settingsRoot(settingsRoot), m_interactive(std::move(interactive)),
        m_properties(productSettings().value(settingsRoot + "/properties").toMap()) {}

    QVariantList primary() const { return entries(m_primary); }
    QVariantList additional() const { return entries(m_additional); }
    int selected() const override { return m_selected; }
    bool isAdditionalSelected() const { return m_additional.contains(m_selected); }

    void setSelected(int index)
    {
        if (index >= -1 && index < int(m_cells.size()) && index != m_selected) {
            m_selected = index;
            emit selectionChanged();
        }
    }

    Q_INVOKABLE void moveClef(bool primary, int from, int to)
    {
        auto& grid = primary ? m_primary : m_additional;
        if (from < 0 || to < 0 || from >= grid.size() || to >= grid.size() || from == to) {
            return;
        }
        grid.move(from, to);
        saveOrder();
        emit catalogChanged();
    }

    Q_INVOKABLE void editProperties(int index)
    {
        if (index < 0 || index >= int(m_cells.size())) {
            return;
        }
        const auto configuration = muse::modularity::globalIoc()->resolve<mu::palette::IPaletteConfiguration>(CLEF_MODULE);
        if (!configuration) {
            return;
        }

        const auto& cell = m_cells.at(size_t(index));
        const auto key = cell.key;
        const auto cellId = QStringLiteral("reprise/") + m_settingsRoot + "/" + key;
        QVariantMap properties = m_properties.value(key).toMap();
        if (properties.isEmpty()) {
            const auto& original = cell.value;
            properties = { { "name", original->translatedName() }, { "scale", original->mag }, { "drawStaff", original->drawStaff },
                           { "xOffset", original->xoffset }, { "yOffset", original->yoffset } };
        }
        properties["cellId"] = cellId;
        configuration->paletteCellConfig(cellId).ch.onReceive(this, [this, key](const auto& config) {
            m_properties[key] = QVariantMap { { "name", config.name }, { "scale", config.scale }, { "drawStaff", config.drawStaff },
                                              { "xOffset", config.xOffset }, { "yOffset", config.yOffset } };
            productSettings().setValue(m_settingsRoot + "/properties", m_properties);
            emit catalogChanged();
        }, muse::async::Asyncable::Mode::SetReplace);

        muse::UriQuery uri("musescore://palette/cellproperties");
        uri.addParam("properties", muse::Val(QString::fromUtf8(QJsonDocument::fromVariant(properties).toJson(QJsonDocument::Compact))));
        m_interactive->open(uri);
    }

signals:
    void catalogChanged();
    void selectionChanged();

protected:
    struct Cell {
        QString key;
        mu::palette::PaletteCellPtr value;
        qreal mag;
    };

    int indexOf(const QString& key) const
    {
        const auto it = std::find_if(m_cells.begin(), m_cells.end(), [&key](const auto& cell) { return cell.key == key; });
        return it == m_cells.end() ? -1 : int(it - m_cells.begin());
    }

    int append(const QString& key, const mu::palette::PaletteCellPtr& cell, qreal mag, bool primary)
    {
        const int index = int(m_cells.size());
        m_cells.push_back({ key, cell, mag });
        (primary ? m_primary : m_additional).append(index);
        return index;
    }

    void restoreOrder()
    {
        const auto settings = productSettings();
        const auto restore = [this, &settings](QList<int>& grid, const QString& suffix) {
            const auto order = settings.value(m_settingsRoot + suffix).toStringList();
            const auto rank = [this, &order](int index) {
                const auto position = order.indexOf(m_cells.at(size_t(index)).key);
                return position < 0 ? order.size() : position;
            };
            std::stable_sort(grid.begin(), grid.end(), [&rank](int a, int b) { return rank(a) < rank(b); });
        };
        restore(m_primary, QStringLiteral("/primaryOrder"));
        restore(m_additional, QStringLiteral("/additionalOrder"));
    }

    void saveOrder() const
    {
        auto settings = productSettings();
        const auto order = [this](const QList<int>& grid) {
            QStringList keys;
            for (const int index : grid) {
                keys.append(m_cells.at(size_t(index)).key);
            }
            return keys;
        };
        settings.setValue(m_settingsRoot + "/primaryOrder", order(m_primary));
        settings.setValue(m_settingsRoot + "/additionalOrder", order(m_additional));
    }

    QList<int> m_primary;
    QList<int> m_additional;
    std::vector<Cell> m_cells;
    const QString m_settingsRoot;
    const std::shared_ptr<muse::IInteractive> m_interactive;

private:
    QVariantList entries(const QList<int>& grid) const
    {
        QVariantList result;
        for (const int index : grid) {
            const auto& cell = m_cells.at(size_t(index));
            const auto props = m_properties.value(cell.key).toMap();
            auto preview = cell.value;
            if (!props.isEmpty()) {
                preview = std::make_shared<mu::palette::PaletteCell>(cell.value->iocContext(), cell.value->element, cell.value->translatedName());
                preview->mag = props.value("scale").toDouble();
                preview->drawStaff = props.value("drawStaff").toBool();
                preview->xoffset = props.value("xOffset").toDouble();
                preview->yoffset = props.value("yOffset").toDouble();
            }
            result.append(QVariantMap {
                { "clef", index },
                { "name", props.value("name", cell.value->translatedName()) },
                { "icon", QVariant::fromValue(QIcon(new mu::palette::PaletteCellIconEngine(preview, cell.mag))) },
            });
        }
        return result;
    }

    QVariantMap m_properties;
    int m_selected = -1;
};

class KeyPickerModel final : public GridPickerModel
{
    Q_OBJECT
    Q_PROPERTY(bool keySignature READ keySignature CONSTANT)
    Q_PROPERTY(bool canTranspose READ canTranspose NOTIFY selectionChanged)

public:
    KeyPickerModel(const muse::modularity::ContextPtr& context, const KeySigEvent& current, bool transposable,
                   std::shared_ptr<muse::IInteractive> interactive, QObject* parent)
        : GridPickerModel(QStringLiteral("keyPicker"), std::move(interactive), parent), m_hasTransposableStaff(transposable)
    {
        const auto palette = mu::palette::PaletteCreator(context).newKeySigPalette();
        for (const auto& cell : palette->cells()) {
            const auto& key = toKeySig(cell->element.get())->keySigEvent();
            const auto id = key.isAtonal() ? QStringLiteral("atonal") : QString::number(int(key.concertKey()));
            const int index = append(id, cell, palette->mag(), true);
            if (key.concertKey() == current.concertKey() && key.isAtonal() == current.isAtonal()) {
                setSelected(index);
            }
        }
        restoreOrder();
    }

    bool keySignature() const { return true; }
    const KeySigEvent& key() const { return toKeySig(m_cells.at(size_t(selected())).value->element.get())->keySigEvent(); }
    bool canTranspose() const { return m_hasTransposableStaff && selected() >= 0 && !key().isAtonal(); }
    bool transposeRequested() const { return m_transposeRequested; }
    Q_INVOKABLE void setTransposeRequested(bool enabled) { m_transposeRequested = enabled; }

private:
    const bool m_hasTransposableStaff;
    bool m_transposeRequested = false;
};

class TimePickerModel final : public GridPickerModel
{
    Q_OBJECT
    Q_PROPERTY(bool timeSignature READ timeSignature CONSTANT)

public:
    TimePickerModel(const muse::modularity::ContextPtr& context, const TimeSig* current,
                    std::shared_ptr<muse::IInteractive> interactive, QObject* parent)
        : GridPickerModel(QStringLiteral("timePicker"), std::move(interactive), parent), m_context(context),
        m_provider(muse::modularity::ioc(context)->resolve<mu::palette::IPaletteProvider>(CLEF_MODULE)),
        m_hidden(productSettings().value(m_settingsRoot + "/hidden").toStringList()),
        m_custom(productSettings().value(CUSTOM_TIMES).toList())
    {
        const auto master = mu::palette::PaletteCreator(context).newTimePalette();
        struct Meter {
            int numerator;
            int denominator;
            TimeSigType type = TimeSigType::NORMAL;
        };
        constexpr Meter preferred[] {
            { 2, 4 }, { 3, 4 }, { 4, 4 }, { 4, 4, TimeSigType::FOUR_FOUR }, { 3, 8 }, { 6, 8 },
            { 9, 8 }, { 12, 8 }, { 2, 2 }, { 2, 2, TimeSigType::ALLA_BREVE }, { 3, 2 },
        };
        for (const auto& meter : preferred) {
            const auto cell = std::find_if(master->cells().begin(), master->cells().end(), [&meter](const auto& entry) {
                const auto* time = toTimeSig(entry->element.get());
                return time->timeSigType() == meter.type && time->sig().identical(Fraction(meter.numerator, meter.denominator));
            });
            if (cell != master->cells().end()) {
                addMeter(*cell, master->mag(), true);
            }
        }
        for (const auto& item : m_custom) {
            addMeter(mu::palette::PaletteCell::fromMimeData(item.toByteArray(), context), master->mag(), true);
        }
        for (const auto& cell : master->cells()) {
            addMeter(cell, master->mag(), false);
        }
        if (const auto tree = m_provider ? m_provider->userPaletteTree() : nullptr) {
            for (const auto& palette : tree->palettes) {
                if (palette->type() == mu::palette::Palette::Type::TimeSig) {
                    for (const auto& cell : palette->cells()) {
                        addMeter(cell, palette->mag(), false);
                    }
                }
            }
        }

        restoreOrder();
        if (current) {
            setSelected(indexOf(meterId(*current)));
        }
    }

    bool timeSignature() const { return true; }
    const TimeSig& signature() const { return *toTimeSig(m_cells.at(size_t(selected())).value->element.get()); }

    static const muse::Uri& editorUri()
    {
        static const muse::Uri uri("musescore://notation/timesignatures");
        return uri;
    }

    Q_INVOKABLE void addSelected()
    {
        const int index = selected();
        if (m_additional.removeOne(index)) {
            m_primary.append(index);
            const auto& cell = m_cells.at(size_t(index));
            m_hidden.removeAll(cell.key);
            saveCell(cell.value);
            saveMembership();
        }
    }

    Q_INVOKABLE void removeFromPrimary(int index)
    {
        if (m_primary.removeOne(index)) {
            m_additional.append(index);
            m_hidden.append(m_cells.at(size_t(index)).key);
            if (selected() == index) {
                setSelected(-1);
            }
            saveMembership();
        }
    }

    Q_INVOKABLE void createSignature()
    {
        if (!m_provider || m_interactive->isOpened(editorUri()).val) {
            return;
        }
        m_provider->addCustomItemRequested().onReceive(this, [this](const ElementPtr& item) {
            if (!item || !item->isTimeSig()) {
                return;
            }
            const auto* signature = toTimeSig(item.get());
            const auto cell = std::make_shared<mu::palette::PaletteCell>(m_context, item, signature->ssig().toQString());
            const int index = addMeter(cell, 0.8, true);
            setSelected(index);
            if (isAdditionalSelected()) {
                addSelected();
            } else {
                saveCell(m_cells.at(size_t(index)).value);
                saveMembership();
            }
        }, muse::async::Asyncable::Mode::SetReplace);

        muse::UriQuery uri(editorUri());
        uri.addParam("showTimePalette", muse::Val(false));
        uri.addParam("sync", muse::Val(false));
        auto dialog = m_interactive->open(uri);
        dialog.onResolve(this, [this](const muse::Val&) { m_provider->addCustomItemRequested().disconnect(this); });
        dialog.onReject(this, [this](int, const std::string&) { m_provider->addCustomItemRequested().disconnect(this); });
    }

private:
    static QString meterId(const TimeSig& time)
    {
        const auto sig = time.sig();
        const auto stretch = time.stretch();
        QJsonArray fields { sig.numerator(), sig.denominator(), int(time.timeSigType()), stretch.numerator(), stretch.denominator(),
                            time.numeratorString().toQString(), time.denominatorString().toQString() };
        for (const auto& group : time.groups().nodes()) {
            fields.append(group.pos);
            fields.append(group.action);
        }
        return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(fields).toJson(QJsonDocument::Compact),
                                                         QCryptographicHash::Sha256).toHex());
    }

    int addMeter(const mu::palette::PaletteCellPtr& cell, qreal mag, bool primary)
    {
        if (!cell || !cell->element || !cell->element->isTimeSig()) {
            return -1;
        }
        const auto key = meterId(*toTimeSig(cell->element.get()));
        const int index = indexOf(key);
        return index >= 0 ? index : append(key, cell, mag, primary && !m_hidden.contains(key));
    }

    void saveCell(const mu::palette::PaletteCellPtr& cell)
    {
        const QByteArray data = cell->toMimeData();
        if (!m_custom.contains(QVariant(data))) {
            m_custom.append(data);
            productSettings().setValue(CUSTOM_TIMES, m_custom);
        }
    }

    void saveMembership()
    {
        productSettings().setValue(m_settingsRoot + "/hidden", m_hidden);
        saveOrder();
        emit catalogChanged();
        emit selectionChanged();
    }

    muse::modularity::ContextPtr m_context;
    std::shared_ptr<mu::palette::IPaletteProvider> m_provider;
    QStringList m_hidden;
    QVariantList m_custom;
};

class ClefPickerModel : public PickerModel, public muse::async::Asyncable
{
    Q_OBJECT
    Q_PROPERTY(QVariantList primary READ primary NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList additional READ additional NOTIFY catalogChanged)
    Q_PROPERTY(int selected READ selected WRITE setSelected NOTIFY selectionChanged)
    Q_PROPERTY(bool isAdditionalSelected READ isAdditionalSelected NOTIFY selectionChanged)

public:
    ClefPickerModel(const muse::modularity::ContextPtr& context, StaffGroup staffGroup, ClefType current, std::shared_ptr<muse::IInteractive> interactive, QObject* parent)
        : PickerModel(parent), m_orderKey(QStringLiteral("clefPicker/order/%1").arg(int(staffGroup))),
        m_interactive(std::move(interactive))
    {
        mu::palette::PaletteCreator creator(context);
        const auto defaults = creator.newClefsPalette(true);
        const auto master = creator.newClefsPalette();
        auto settings = productSettings();
        m_added = settings.value(ADDED_CLEFS).toStringList();
        m_hidden = settings.value(HIDDEN_CLEFS).toStringList();
        m_properties = settings.value(CLEF_PROPERTIES).toMap();
        m_mag = master->mag();
        for (const auto& cell : defaults->cells()) {
            if (compatible(cell, staffGroup)) {
                const int type = int(cellType(cell));
                if (!m_hidden.contains(clefKey(ClefType(type)))) {
                    m_cells.insert(type, cell);
                    m_primary.push_back(entry(cell));
                }
            }
        }

        for (const auto& cell : master->cells()) {
            if (!compatible(cell, staffGroup)) {
                continue;
            }

            const auto type = cellType(cell);
            if (hasClef(m_primary, int(type))) {
                continue;
            }
            auto& target = m_added.contains(clefKey(type)) && !m_hidden.contains(clefKey(type)) ? m_primary : m_additional;
            m_cells.insert(int(type), cell);
            target.push_back(entry(cell));
        }

        restoreOrder(m_primary, settings.value(m_orderKey).toStringList());
        restoreOrder(m_additional, settings.value(m_orderKey + "/additional").toStringList());
        setSelected(int(current));
    }

    QVariantList primary() const { return m_primary; }
    QVariantList additional() const { return m_additional; }
    bool hasChoices() const { return !m_primary.empty() || !m_additional.empty(); }

    int selected() const override { return m_selected; }
    void setSelected(int clef)
    {
        if (m_selected != clef && (hasClef(m_primary, clef) || hasClef(m_additional, clef))) {
            m_selected = clef;
            emit selectionChanged();
        }
    }

    bool isAdditionalSelected() const { return hasClef(m_additional, m_selected); }

    Q_INVOKABLE void moveClef(bool primary, int source, int destination)
    {
        auto& cells = primary ? m_primary : m_additional;
        if (source < 0 || destination < 0 || source >= cells.size() || destination >= cells.size() || source == destination) {
            return;
        }

        cells.move(source, destination);
        productSettings().setValue(primary ? m_orderKey : m_orderKey + "/additional", cellOrder(cells));
        emit catalogChanged();
    }

    Q_INVOKABLE void addSelected()
    {
        for (qsizetype i = 0; i < m_additional.size(); ++i) {
            if (m_additional.at(i).toMap().value("clef").toInt() != m_selected) {
                continue;
            }
            m_primary.push_back(m_additional.takeAt(i));
            const auto key = clefKey(ClefType(m_selected));
            m_added.append(key);
            m_added.removeDuplicates();
            m_hidden.removeAll(key);
            saveMembership();
            emit catalogChanged();
            emit selectionChanged();
            return;
        }
    }

    Q_INVOKABLE void removeFromPrimary(int type)
    {
        for (qsizetype i = 0; i < m_primary.size(); ++i) {
            if (m_primary.at(i).toMap().value("clef").toInt() != type) {
                continue;
            }
            m_additional.push_back(m_primary.takeAt(i));
            const auto key = clefKey(ClefType(type));
            m_added.removeAll(key);
            m_hidden.append(key);
            m_hidden.removeDuplicates();
            if (m_selected == type) {
                m_selected = int(ClefType::INVALID);
            }
            saveMembership();
            emit catalogChanged();
            emit selectionChanged();
            return;
        }
    }

    Q_INVOKABLE void editProperties(int type)
    {
        const auto cell = m_cells.value(type);
        auto configuration = muse::modularity::globalIoc()->resolve<mu::palette::IPaletteConfiguration>(CLEF_MODULE);
        if (!cell || !configuration || !m_interactive) {
            return;
        }

        const auto key = clefKey(ClefType(type));
        const auto cellId = QStringLiteral("reprise/clef/") + key;
        QVariantMap properties = m_properties.value(key).toMap();
        if (properties.isEmpty()) {
            properties = { { "name", cell->translatedName() }, { "scale", cell->mag }, { "drawStaff", cell->drawStaff },
                           { "xOffset", cell->xoffset }, { "yOffset", cell->yoffset } };
        }
        properties["cellId"] = cellId;
        configuration->paletteCellConfig(cellId).ch.onReceive(this, [this, type, key, cell](const auto& config) {
            m_properties[key] = QVariantMap { { "name", config.name }, { "scale", config.scale }, { "drawStaff", config.drawStaff },
                                              { "xOffset", config.xOffset }, { "yOffset", config.yOffset } };
            productSettings().setValue(CLEF_PROPERTIES, m_properties);
            auto update = [this, type, &cell](QVariantList& list) {
                for (auto& item : list) {
                    if (item.toMap().value("clef").toInt() == type) {
                        item = entry(cell);
                    }
                }
            };
            update(m_primary);
            update(m_additional);
            emit catalogChanged();
        });

        muse::UriQuery uri("musescore://palette/cellproperties");
        uri.addParam("properties", muse::Val(QString::fromUtf8(QJsonDocument::fromVariant(properties).toJson(QJsonDocument::Compact))));
        m_interactive->open(uri);
    }

signals:
    void catalogChanged();
    void selectionChanged();

private:
    static QStringList cellOrder(const QVariantList& cells)
    {
        QStringList order;
        for (const auto& cell : cells) {
            order.append(clefKey(ClefType(cell.toMap().value("clef").toInt())));
        }
        return order;
    }

    static void restoreOrder(QVariantList& cells, const QStringList& order)
    {
        const auto rank = [&order](const QVariant& item) {
            const auto index = order.indexOf(clefKey(ClefType(item.toMap().value("clef").toInt())));
            return index < 0 ? order.size() : index;
        };
        std::stable_sort(cells.begin(), cells.end(), [&rank](const QVariant& a, const QVariant& b) {
            return rank(a) < rank(b);
        });
    }

    void saveMembership() const
    {
        auto settings = productSettings();
        settings.setValue(ADDED_CLEFS, m_added);
        settings.setValue(HIDDEN_CLEFS, m_hidden);
        settings.setValue(m_orderKey, cellOrder(m_primary));
        settings.setValue(m_orderKey + "/additional", cellOrder(m_additional));
    }

    static ClefType cellType(const mu::palette::PaletteCellPtr& cell)
    {
        return toClef(cell->element.get())->clefType();
    }

    static bool compatible(const mu::palette::PaletteCellPtr& cell, StaffGroup group)
    {
        const auto clefGroup = ClefInfo::staffGroup(cellType(cell));
        return group == clefGroup || (group == StaffGroup::JIANPU && clefGroup == StaffGroup::STANDARD);
    }

    QVariantMap entry(const mu::palette::PaletteCellPtr& cell) const
    {
        const auto type = cellType(cell);
        const auto props = m_properties.value(clefKey(type)).toMap();
        auto preview = cell;
        if (!props.isEmpty()) {
            preview = std::make_shared<mu::palette::PaletteCell>(cell->iocContext(), cell->element, cell->translatedName());
            preview->mag = props.value("scale").toDouble();
            preview->drawStaff = props.value("drawStaff").toBool();
            preview->xoffset = props.value("xOffset").toDouble();
            preview->yoffset = props.value("yOffset").toDouble();
        }
        return {
            { "clef", int(type) },
            { "name", props.value("name", cell->translatedName()) },
            { "icon", QVariant::fromValue(QIcon(new mu::palette::PaletteCellIconEngine(preview, m_mag))) },
        };
    }

    static bool hasClef(const QVariantList& list, int type)
    {
        return std::any_of(list.cbegin(), list.cend(), [type](const QVariant& item) {
            return item.toMap().value("clef").toInt() == type;
        });
    }

    QVariantList m_primary;
    QVariantList m_additional;
    int m_selected = int(ClefType::INVALID);
    QStringList m_added;
    QStringList m_hidden;
    const QString m_orderKey;
    QVariantMap m_properties;
    QHash<int, mu::palette::PaletteCellPtr> m_cells;
    qreal m_mag = 1.0;
    std::shared_ptr<muse::IInteractive> m_interactive;
};
}

class ClefInputHook final : public INotationViewInputHook
{
public:
    ClefInputHook(ClefTool& tool, IControlledView& view)
        : m_tool(&tool), m_view(view) {}
    ~ClefInputHook() override { cancelGesture(); }

    bool handleEvent(QEvent& event, bool eligible) override
    {
        if (m_tool) {
            const auto* palette = m_tool->m_smartPalette.data();
            if (m_tool->m_smartGesture->handle(m_view, m_tool->project()->currentNotation(), event,
                                               m_tool->smartActive() && palette ? palette->preset() : nullptr,
                                               eligible, m_tool->m_magnetic)) {
                return true;
            }
            if (m_tool->smartActive()) {
                if (event.type() == QEvent::Drop
                    && static_cast<QDropEvent&>(event).mimeData()->hasFormat(mimeSymbolFormat)) {
                    m_tool->disarm();
                }
                return false;
            }
        }
        if (event.type() == QEvent::MouseButtonRelease && m_release
            && static_cast<QMouseEvent&>(event).button() == Qt::LeftButton) {
            m_release = false;
            return true;
        }
        if (event.type() != QEvent::MouseButtonPress && event.type() != QEvent::MouseButtonDblClick) {
            return false;
        }
        const auto& mouse = static_cast<QMouseEvent&>(event);
        const auto range = std::exchange(m_range, std::nullopt);
        if (!eligible || !m_tool || !m_tool->active() || mouse.button() != Qt::LeftButton || mouse.modifiers() != Qt::NoModifier) {
            return false;
        }
        if (event.type() == QEvent::MouseButtonPress) {
            // Remember the interval for a possible double click and let the view select normally.
            m_range = m_tool->captureRange(m_view);
            return false;
        }
        m_release = m_tool->openPicker(m_view, mouse, range);
        return m_release;
    }

    void cancelGesture() override
    {
        m_range.reset();
        if (m_tool) {
            m_tool->m_smartGesture->forget(m_view);
        }
    }
    void mouseUngrabbed() override { m_release = false; cancelGesture(); }

private:
    QPointer<ClefTool> m_tool;
    IControlledView& m_view;
    std::optional<ClefTool::RangeSnapshot> m_range;
    bool m_release = false;
};

ClefTool::ClefTool(const muse::modularity::ContextPtr& context)
    : Contextable(context), m_smartGesture(std::make_unique<SmartShapeGesture>())
{
}

ClefTool::~ClefTool() = default;

SmartShapePalette* ClefTool::smartPalette()
{
    if (!m_smartPalette) {
        m_smartPalette = new SmartShapePalette(iocContext(), this);
        connect(m_smartPalette, &SmartShapePalette::activeChanged, this, [this]() { m_smartGesture->cancel(); });
    }
    return m_smartPalette;
}

void ClefTool::init()
{
    reload();
    productSettingsChanged().onNotify(this, [this]() { reload(); });
    project()->currentNotationChanged().onNotify(this, [this]() { watchNotation(); });
    watchNotation();
    QCoreApplication::instance()->installEventFilter(this);
    const auto playback = muse::modularity::ioc(iocContext())->resolve<mu::playback::IPlaybackController>(CLEF_MODULE);
    if (playback) {
        playback->isPlayingChanged().onReceive(this, [this](bool playing) {
            if (playing && smartActive()) {
                disarm();
            }
        });
    }
    const auto extensions = muse::modularity::globalIoc()->resolve<muse::extensions::IExtensionsRegister>(CLEF_MODULE);
    if (extensions) {
        extensions->enabledChanged().onReceive(this, [this](const muse::Uri& uri) {
            if (uri == CLEF_PLUGIN) {
                reload();
            }
        });
        extensions->manifestListChanged().onNotify(this, [this]() { reload(); });
    }
}

void ClefTool::watchNotation()
{
    if (const auto previous = m_watchedNotation.lock()) {
        const auto interaction = previous->interaction();
        interaction->noteInput()->noteInputStarted().disconnect(this);
        interaction->isEditingElementChanged().disconnect(this);
    }
    disarm();

    const auto notation = project()->currentNotation();
    m_watchedNotation = notation;
    if (notation) {
        const auto interaction = notation->interaction();
        interaction->noteInput()->noteInputStarted().onReceive(this, [this](bool) { disarm(); });
        interaction->isEditingElementChanged().onNotify(this, [this]() {
            if (const auto current = m_watchedNotation.lock(); current && current->interaction()->isEditingElement()) {
                disarm();
            }
        });
    }
}

bool ClefTool::eventFilter(QObject* watched, QEvent* event)
{
    if (active() && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
        && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape
        && !(timeActive() && m_picker && interactive()->isOpened(TimePickerModel::editorUri()).val)) {
        auto* window = QGuiApplication::focusWindow();
        const auto* main = mainWindow()->qWindow();
        while (window) {
            if (window == main) {
                if (smartActive()) {
                    event->accept();
                    if (event->type() == QEvent::KeyPress && !m_smartGesture->cancel()) {
                        disarm();
                    }
                    return true;
                }
                // Let the native window handle Escape before closing any remaining picker.
                QMetaObject::invokeMethod(this, [this]() { disarm(); }, Qt::QueuedConnection);
                break;
            }
            window = window->transientParent();
        }
    }
    return QObject::eventFilter(watched, event);
}

void ClefTool::reload()
{
    const bool previouslyHidden = hides(mu::palette::Palette::Type::Clef);
    const bool keyWasHidden = hides(mu::palette::Palette::Type::KeySig);
    const bool timeWasHidden = hides(mu::palette::Palette::Type::TimeSig);
    const bool shapesWereHidden = smartButtonEnabled() && m_hideShapes;
    const bool toolbarWasVisible = m_panelEnabled;
    QSettings settings = productSettings();
    const auto extensions = muse::modularity::globalIoc()->resolve<muse::extensions::IExtensionsRegister>(CLEF_MODULE);
    m_panelEnabled = extensions && extensions->exists(CLEF_PLUGIN) && extensions->isEnabled(CLEF_PLUGIN)
                     && settings.value(PANEL, true).toBool();
    m_buttonEnabled = settings.value(BUTTON, true).toBool();
    m_hidePalette = settings.value(HIDE_PALETTE, false).toBool();
    m_finale = settings.value(FINALE, false).toBool();
    m_keyButtonEnabled = settings.value(KEY_BUTTON, true).toBool();
    m_hideKeyPalette = settings.value(KEY_HIDE_PALETTE, false).toBool();
    m_timeButtonEnabled = settings.value(TIME_BUTTON, true).toBool();
    m_hideTimePalette = settings.value(TIME_HIDE_PALETTE, false).toBool();
    m_timeFinale = settings.value(TIME_FINALE, false).toBool();
    m_smartEnabled = settings.value(SHAPE_BUTTON, true).toBool();
    m_hideShapes = settings.value(SHAPE_HIDE_PALETTE, true).toBool();
    m_magnetic = settings.value(SHAPE_MAGNETIC, true).toBool();
    m_keyOptions = { settings.value(KEY_FINALE, false).toBool(), settings.value(KEY_NATURALS, false).toBool(),
                     settings.value(KEY_DOUBLE_BARLINE, false).toBool(), false };
    if ((clefActive() && !buttonEnabled()) || (keyActive() && !keyButtonEnabled()) || (timeActive() && !timeButtonEnabled())) {
        m_armed = Tool::None;
        cancelPicker();
    }
    if (smartActive() && !smartButtonEnabled()) {
        disarm();
    }
    emit stateChanged();
    if (toolbarWasVisible != m_panelEnabled) {
        m_toolbarVisibilityChanged.notify();
    }
    if (previouslyHidden != hides(mu::palette::Palette::Type::Clef) || keyWasHidden != hides(mu::palette::Palette::Type::KeySig)
        || timeWasHidden != hides(mu::palette::Palette::Type::TimeSig) || shapesWereHidden != (smartButtonEnabled() && m_hideShapes)) {
        m_paletteChanged.notify();
    }
}

void ClefTool::toggle(Tool tool)
{
    if (m_armed == tool) {
        disarm();
        return;
    }

    const auto notation = project()->currentNotation();
    if (!notation || (tool == Tool::Clef && !buttonEnabled()) || (tool == Tool::KeySignature && !keyButtonEnabled())
        || (tool == Tool::TimeSignature && !timeButtonEnabled()) || (tool == Tool::SmartShape && !smartButtonEnabled())) {
        return;
    }
    if (tool == Tool::SmartShape) {
        const auto playback = muse::modularity::ioc(iocContext())->resolve<mu::playback::IPlaybackController>(CLEF_MODULE);
        if (playback && playback->isPlaying()) {
            return;
        }
    }
    cancelPicker();
    const auto interaction = notation->interaction();
    interaction->noteInput()->endNoteInput();
    interaction->endEditElement();
    const bool shapeWasActive = smartActive();
    m_smartGesture->cancel();
    m_armed = tool;
    if (shapeWasActive || smartActive()) {
        m_toolbarVisibilityChanged.notify();
    }
    emit stateChanged();
}

void ClefTool::disarm()
{
    if (!active()) {
        return;
    }

    const bool shapeWasActive = smartActive();
    m_armed = Tool::None;
    if (shapeWasActive) {
        m_smartGesture->cancel();
        m_toolbarVisibilityChanged.notify();
    }
    cancelPicker();
    emit stateChanged();
}

const muse::Uri& ClefTool::pickerUri()
{
    static const muse::Uri uri("musescore://reprise/clefpicker");
    return uri;
}

void ClefTool::cancelPicker()
{
    if (m_picker) {
        static_cast<PickerModel*>(m_picker.data())->cancel();
        interactive()->close(pickerUri());
    }
}

bool ClefTool::hides(mu::palette::Palette::Type type) const
{
    return (type == mu::palette::Palette::Type::Clef && buttonEnabled() && m_hidePalette)
           || (type == mu::palette::Palette::Type::KeySig && keyButtonEnabled() && m_hideKeyPalette)
           || (type == mu::palette::Palette::Type::TimeSig && timeButtonEnabled() && m_hideTimePalette);
}

bool ClefTool::hides(const EngravingItem& element) const
{
    return smartButtonEnabled() && m_hideShapes && classifyShape(element) != Shape::Count;
}

void ClefTool::nativeElementApplied()
{
    if (smartActive()) {
        disarm();
    }
}

QUrl ClefTool::sidePanelSource() const
{
    const auto toolbar = source();
    if (toolbar.isEmpty()) {
        return {};
    }
    const QFileInfo panel(toolbar.resolved(QUrl("SmartShapePanel.qml")).toLocalFile());
    if (!panel.isFile() || QFileInfo(panel.canonicalFilePath()).absolutePath() != QFileInfo(toolbar.toLocalFile()).absolutePath()) {
        return {};
    }
    return QUrl::fromLocalFile(panel.canonicalFilePath());
}

QUrl ClefTool::source() const
{
    const auto config = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>(CLEF_MODULE);
    const QDir bundle(QDir(config->appDataPath().toQString()).filePath("extensions/reprise-product"));
    const QFileInfo panel(bundle.filePath("ToolPanel.qml"));
    if (!panel.isFile() || QFileInfo(panel.canonicalFilePath()).absolutePath() != bundle.canonicalPath()) {
        return {};
    }
    return QUrl::fromLocalFile(panel.canonicalFilePath());
}

QUrl ClefTool::pickerSource() const
{
    const auto toolbar = source();
    if (toolbar.isEmpty()) {
        return {};
    }
    const QFileInfo picker(toolbar.resolved(QUrl("ClefPicker.qml")).toLocalFile());
    if (!picker.isFile() || QFileInfo(picker.canonicalFilePath()).absolutePath() != QFileInfo(toolbar.toLocalFile()).absolutePath()) {
        return {};
    }
    return QUrl::fromLocalFile(picker.canonicalFilePath());
}

std::unique_ptr<INotationViewInputHook> ClefTool::create(IControlledView& view)
{
    return std::make_unique<ClefInputHook>(*this, view);
}

std::optional<ClefTool::RangeSnapshot> ClefTool::captureRange(IControlledView& view) const
{
    const auto notation = project()->currentNotation();
    if (!finaleActive() || !notation || notation->interaction() != view.notationInteraction()) {
        return std::nullopt;
    }
    const auto selection = notation->interaction()->selection();
    if (!selection->isRange()) {
        return std::nullopt;
    }

    const auto range = selection->range()->measureBaseRange();
    if (!range.startMeasureBase || !range.endMeasureBase || !range.startMeasureBase->isMeasure() || !range.endMeasureBase->isMeasure()) {
        return std::nullopt;
    }
    const Measure* first = toMeasure(range.startMeasureBase);
    const Measure* last = toMeasure(range.endMeasureBase);
    if (keyActive() || timeActive()) {
        first = first->isMMRest() ? first->mmRestFirst() : first;
        last = last->isMMRest() ? last->mmRestLast() : last;
    }
    if (!first || !last || first == last) {
        return std::nullopt;
    }
    return RangeSnapshot { notation, notation->undoStack()->currentStateIndex(), first->tick(), last->tick() };
}

bool ClefTool::finaleActive() const
{
    return (clefActive() && m_finale) || (keyActive() && m_keyOptions.finale) || (timeActive() && m_timeFinale);
}

bool ClefTool::openPicker(IControlledView& view, const QMouseEvent& event, const std::optional<RangeSnapshot>& range)
{
    const auto notation = project()->currentNotation();
    if (!notation || notation->interaction() != view.notationInteraction()) {
        return false;
    }

    Score* score = notation->elements()->msScore();
    staff_idx_t staffIndex = muse::nidx;
    Measure* clicked = score ? score->pos2measure(view.toLogical(event.position()), &staffIndex, nullptr, nullptr, nullptr) : nullptr;
    if (!clicked || staffIndex >= score->nstaves() || score->readOnly()) {
        return false;
    }
    if (m_picker) {
        return true;
    }

    Staff* staff = score->staff(staffIndex);
    Measure* first = clicked;
    Measure* last = nullptr;
    const Tool tool = m_armed;
    const bool keySignature = tool == Tool::KeySignature;
    if (finaleActive() && range && range->notation.lock() == notation
        && range->undoIndex == notation->undoStack()->currentStateIndex()) {
        auto* start = score->tick2measure(range->first);
        auto* end = score->tick2measure(range->last);
        if (start && end && start != end && start->tick() == range->first && end->tick() == range->last) {
            first = start;
            last = end;
        }
    }

    if (!interactive() || pickerSource().isEmpty()) {
        LOGW() << "Reprise notation picker QML is unavailable";
        return false;
    }
    PickerModel* model;
    if (keySignature) {
        first = score->tick2measure(first->tick());
        if (!first) {
            return false;
        }
        const auto& staves = score->staves();
        const auto pitched = std::find_if(staves.begin(), staves.end(), [first](const Staff* entry) {
            return entry->isPitchedStaff(first->tick());
        });
        const auto current = (pitched != staves.end() ? *pitched : staff)->keySigEvent(first->tick());
        const bool transposable = std::any_of(staves.begin(), staves.end(), [first](const Staff* entry) {
            return !entry->isDrumStaff(first->tick());
        });
        model = new KeyPickerModel(iocContext(), current, transposable, interactive(), this);
    } else if (tool == Tool::TimeSignature) {
        first = first->isMMRest() ? first->mmRestFirst() : first;
        if (!first) {
            return false;
        }
        model = new TimePickerModel(iocContext(), staff->timeSig(first->tick()), interactive(), this);
    } else {
        const auto group = staff->staffType(first->tick())->group();
        auto* clefs = new ClefPickerModel(iocContext(), group, staff->clef(first->tick()), interactive(), this);
        if (!clefs->hasChoices()) {
            delete clefs;
            return false;
        }
        model = clefs;
    }

    const auto undo = notation->undoStack();
    const size_t undoIndex = undo->currentStateIndex();
    const Fraction startTick = first->tick();
    const Fraction lastTick = last ? last->tick() : Fraction(-1, 1);
    m_picker = model;
    const auto discard = [this, model]() {
        if (m_picker == model) {
            m_picker.clear();
        }
        model->deleteLater();
    };
    undo->changesChannel().onReceive(this, [this](const ScoreChanges&) { cancelPicker(); });
    auto opened = interactive()->open(pickerUri());
    opened.onResolve(this, [this, model, discard, weak = std::weak_ptr(notation), undoIndex, staffIndex,
                            startTick, lastTick, first, last, staff, tool](const muse::Val&) {
        if (m_picker == model) {
            m_picker.clear();
        }
        QMetaObject::invokeMethod(this, [this, model, discard, weak, undoIndex, staffIndex, startTick, lastTick, first, last, staff, tool]() {
            const auto current = weak.lock();
            if (model->confirmed() && m_armed == tool && current && project()->currentNotation() == current
                && current->undoStack()->currentStateIndex() == undoIndex) {
                Score* activeScore = current->elements()->msScore();
                if (activeScore && staffIndex < activeScore->nstaves() && activeScore->staff(staffIndex) == staff
                    && activeScore->tick2measure(startTick) == first && (!last || activeScore->tick2measure(lastTick) == last)) {
                    if (tool == Tool::KeySignature) {
                        auto* keys = static_cast<KeyPickerModel*>(model);
                        KeyEditOptions options = m_keyOptions;
                        options.transpose = keys->transposeRequested();
                        if ((options.transpose && !keys->canTranspose())
                            || !applyKeySignature(*current->undoStack(), *first, last, keys->key(), options)) {
                            QMessageBox::information(nullptr, muse::qtrc("reprise/key", "Cambia tonalità"),
                                                     muse::qtrc("reprise/key", "Impossibile applicare il cambio di tonalità mantenendo i confini o l’altezza delle note."));
                        }
                    } else if (tool == Tool::TimeSignature) {
                        const auto* times = static_cast<TimePickerModel*>(model);
                        if (!applyTimeSignature(*current->undoStack(), *first, last, times->signature())) {
                            QMessageBox::information(nullptr, muse::qtrc("reprise/time", "Cambia indicazione metrica"),
                                                     muse::qtrc("reprise/time", "L’indicazione metrica non è stata applicata. Controlla che l’intervallo possa essere suddiviso in battute intere senza spostare la musica successiva."));
                        }
                    } else if (!applyClef(*current->undoStack(), *staff, *first, last, ClefType(model->selected()))) {
                        QMessageBox::information(nullptr, muse::qtrc("reprise/clef", "Cambia chiave"),
                                                 muse::qtrc("reprise/clef", "Impossibile applicare la chiave mantenendo i confini della partitura."));
                    }
                }
            }
            discard();
        }, Qt::QueuedConnection);
    });
    opened.onReject(this, [discard](int code, const std::string& error) {
        LOGW() << "Reprise notation picker closed or rejected: " << code << " " << error;
        discard();
    });
    return true;
}
}

#include "cleftool.moc"

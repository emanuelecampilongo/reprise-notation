// SPDX-License-Identifier: GPL-3.0-only
#include "smartshapepalette.h"

#include "engraving/dom/engravingitem.h"
#include "palette/internal/palettetree.h"
#include "productsettings.h"
#include "translation.h"

#include <bitset>

namespace reprise {
namespace {
using namespace mu::palette;
constexpr auto FORMAT = "application/reprise/smart-shape-cell";
constexpr auto LAST_SHAPE = "smartShape/selected";

Shape shapeAt(const QModelIndex& index)
{
    const auto* cell = index.data(PaletteTreeModel::PaletteCellRole).value<const PaletteCell*>();
    return cell && cell->element ? classifyShape(*cell->element) : Shape::Count;
}

class ShapePaletteController final : public UserPaletteController
{
public:
    ShapePaletteController(SmartShapePalette& panel, PaletteTreeModel& model, const muse::modularity::ContextPtr& context)
        : UserPaletteController(&model, &model, context, &panel), m_panel(panel), m_model(model) {}

    bool applyPaletteElement(const QModelIndex& index, Qt::KeyboardModifiers) override
    {
        m_panel.choose(index);
        return index.isValid();
    }

    Qt::DropAction dropAction(const QVariantMap& data, Qt::DropAction action, const QModelIndex& parent, bool) const override
    {
        return action == Qt::MoveAction && parent.model() == &m_model && data.contains(FORMAT)
               ? Qt::MoveAction : Qt::IgnoreAction;
    }

    bool insert(const QModelIndex& parent, int row, const QVariantMap& data, Qt::DropAction action) override
    {
        if (dropAction(data, action, parent, false) == Qt::IgnoreAction) {
            return false;
        }
        const auto cell = PaletteCell::fromMimeData(data.value(FORMAT).toByteArray(), iocContext());
        if (!cell || !cell->element) {
            return false;
        }
        const auto shape = classifyShape(*cell->element);
        const auto other = m_model.index(1 - parent.row(), 0);
        for (int i = 0; i < m_model.rowCount(other); ++i) {
            if (shapeAt(m_model.index(i, 0, other)) == shape) {
                const int to = row < 0 ? m_model.rowCount(parent) : row;
                return m_model.moveRow(other, i, parent, to);
            }
        }
        return false;
    }

    void remove(const QModelIndex& index) override
    {
        if (index.parent() == m_panel.primary()) {
            m_model.moveRow(index.parent(), index.row(), m_panel.additional(), m_model.rowCount(m_panel.additional()));
        }
    }

    void removeSelection(const QModelIndexList& indexes, const QModelIndex& parent) override
    {
        for (auto it = indexes.crbegin(); it != indexes.crend(); ++it) {
            if (it->parent() == parent) {
                remove(*it);
            }
        }
    }

    bool insertNewItem(const QModelIndex&, int, const QString&) override { return false; }

private:
    SmartShapePalette& m_panel;
    PaletteTreeModel& m_model;
};
}

SmartShapePalette::SmartShapePalette(const muse::modularity::ContextPtr& context, QObject* parent)
    : QObject(parent), m_catalog(smartShapeCatalog(context))
{
    using namespace mu::palette;
    auto tree = std::make_shared<PaletteTree>();
    auto settings = productSettings();
    std::bitset<int(Shape::Count)> available;
    for (int grid = 0; grid < 2; ++grid) {
        auto palette = std::make_shared<Palette>(context, Palette::Type::Line);
        palette->setMag(0.8);
        palette->setGridSize(75, 28);
        const auto key = QStringLiteral("smartShape/grid%1").arg(grid);
        if (settings.contains(key)) {
            for (const auto& data : settings.value(key).toList()) {
                const auto cell = PaletteCell::fromMimeData(data.toByteArray(), context);
                const auto shape = cell && cell->element ? classifyShape(*cell->element) : Shape::Count;
                if (shape != Shape::Count) {
                    palette->insertCells(palette->cellsCount(), { cell });
                    available.set(int(shape));
                }
            }
        } else {
            for (int i = grid == 0 ? 0 : PRIMARY_SHAPES; i < (grid == 0 ? PRIMARY_SHAPES : int(Shape::Count)); ++i) {
                if (m_catalog[i]) {
                    palette->insertCells(palette->cellsCount(), { m_catalog[i] });
                    available.set(i);
                }
            }
        }
        if (grid == 1) {
            // Older versions allowed removing cells from Altro. Restore missing tools there.
            for (int i = 0; i < int(Shape::Count); ++i) {
                if (!available.test(i) && m_catalog[i]) {
                    palette->insertCells(palette->cellsCount(), { m_catalog[i] });
                }
            }
        }
        tree->append(palette);
    }
    m_model = new PaletteTreeModel(tree, context, this);
    m_controller = new ShapePaletteController(*this, *m_model, context);
    m_active = Shape(settings.value(LAST_SHAPE, int(Shape::Slur)).toInt());
    if (!activeIndex().isValid()) {
        m_active = shapeAt(m_model->index(0, 0, m_model->rowCount(primary()) ? primary() : additional()));
    }
    connect(m_model, &PaletteTreeModel::treeChanged, this, [this]() {
        if (!activeIndex().isValid()) {
            m_active = shapeAt(m_model->index(0, 0, m_model->rowCount(primary()) ? primary() : additional()));
        }
        save();
        emit activeChanged();
    });
}

QModelIndex SmartShapePalette::indexFor(Shape shape) const
{
    for (const auto& root : { primary(), additional() }) {
        for (int i = 0; i < m_model->rowCount(root); ++i) {
            const auto index = m_model->index(i, 0, root);
            if (shapeAt(index) == shape) {
                return index;
            }
        }
    }
    return {};
}

QModelIndex SmartShapePalette::activeIndex() const
{
    return indexFor(m_active);
}

mu::palette::PaletteCellPtr SmartShapePalette::preset() const
{
    const auto index = int(m_active);
    return index >= 0 && index < int(m_catalog.size()) ? m_catalog[index] : nullptr;
}

QVariantMap SmartShapePalette::dragData(const QVariantMap& data) const
{
    return { { FORMAT, data.value(mu::palette::PaletteCell::mimeDataFormat) } };
}

void SmartShapePalette::addToPrimary(const QModelIndexList& indexes)
{
    const auto source = additional();
    const auto destination = primary();
    std::vector<Shape> shapes;
    for (int row = 0; row < m_model->rowCount(source); ++row) {
        const auto index = m_model->index(row, 0, source);
        if (indexes.contains(index)) {
            shapes.push_back(shapeAt(index));
        }
    }

    for (const auto shape : shapes) {
        const auto index = indexFor(shape);
        if (index.parent() == source) {
            m_model->moveRow(source, index.row(), destination, m_model->rowCount(destination));
        }
    }
}

void SmartShapePalette::choose(const QModelIndex& index)
{
    const auto shape = shapeAt(index);
    if (shape != Shape::Count && m_active != shape) {
        m_active = shape;
        productSettings().setValue(LAST_SHAPE, int(m_active));
        emit activeChanged();
    }
}

void SmartShapePalette::save()
{
    auto settings = productSettings();
    for (int grid = 0; grid < 2; ++grid) {
        const auto root = m_model->index(grid, 0);
        QVariantList cells;
        for (int i = 0; i < m_model->rowCount(root); ++i) {
            const auto* cell = m_model->index(i, 0, root).data(mu::palette::PaletteTreeModel::PaletteCellRole)
                               .value<const mu::palette::PaletteCell*>();
            if (cell) {
                cells.append(cell->toMimeData());
            }
        }
        settings.setValue(QStringLiteral("smartShape/grid%1").arg(grid), cells);
    }
    settings.setValue(LAST_SHAPE, int(m_active));
}
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "smartshapecatalog.h"
#include "palette/internal/palettemodel.h"
#include "palette/internal/paletteprovider.h"

namespace reprise {
class SmartShapePalette final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* model READ model CONSTANT)
    Q_PROPERTY(mu::palette::AbstractPaletteController* controller READ controller CONSTANT)
    Q_PROPERTY(QModelIndex primary READ primary CONSTANT)
    Q_PROPERTY(QModelIndex additional READ additional CONSTANT)
    Q_PROPERTY(QModelIndex activeIndex READ activeIndex NOTIFY activeChanged)

public:
    SmartShapePalette(const muse::modularity::ContextPtr& context, QObject* parent);
    QAbstractItemModel* model() const { return m_model; }
    mu::palette::AbstractPaletteController* controller() const { return m_controller; }
    QModelIndex primary() const { return m_model->index(0, 0); }
    QModelIndex additional() const { return m_model->index(1, 0); }
    QModelIndex activeIndex() const;
    mu::palette::PaletteCellPtr preset() const;
    Q_INVOKABLE QVariantMap dragData(const QVariantMap& data) const;
    Q_INVOKABLE void addToPrimary(const QModelIndexList& indexes);
    void choose(const QModelIndex& index);

signals:
    void activeChanged();

private:
    void save();
    QModelIndex indexFor(Shape shape) const;

    std::vector<mu::palette::PaletteCellPtr> m_catalog;
    mu::palette::PaletteTreeModel* m_model = nullptr;
    mu::palette::AbstractPaletteController* m_controller = nullptr;
    Shape m_active = Shape::Slur;
};
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QSet>
#include <QVariantList>

#include "smartshapecatalog.h"
#include "palette/internal/palettemodel.h"
#include "palette/internal/paletteprovider.h"

namespace reprise {
class SmartShapePalette final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* model READ model CONSTANT)
    Q_PROPERTY(mu::palette::AbstractPaletteController* controller READ controller CONSTANT)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupOrderChanged)
    Q_PROPERTY(QVariantMap groupFlags READ groupFlags NOTIFY groupsChanged)
    Q_PROPERTY(QModelIndex activeIndex READ activeIndex NOTIFY activeChanged)

public:
    enum class Mode { SmartShape, Articulation, Expression };
    SmartShapePalette(const muse::modularity::ContextPtr& context, QObject* parent, Mode mode = Mode::SmartShape);
    QAbstractItemModel* model() const { return m_model; }
    mu::palette::AbstractPaletteController* controller() const { return m_controller; }
    QVariantList groups() const;
    QVariantMap groupFlags() const;
    QModelIndex activeIndex() const;
    mu::palette::PaletteCellPtr preset() const;
    static bool supportsArticulation(const mu::engraving::EngravingItem& element);
    bool containsArticulation(const mu::engraving::EngravingItem& element) const;
    bool containsExpression(const mu::engraving::EngravingItem& element) const;
    mu::palette::PaletteCellPtr cell(const QString& group, const QString& tool) const;
    Q_INVOKABLE QString toolId(const QModelIndex& index) const;
    Q_INVOKABLE QString groupId(const QModelIndex& index) const;
    Q_INVOKABLE QModelIndex groupIndex(const QString& group, bool extra = false) const;
    Q_INVOKABLE void setGroupVisible(const QString& group, bool visible);
    Q_INVOKABLE void setGroupExpanded(const QString& group, bool expanded);
    Q_INVOKABLE QVariantMap dragData(const QVariantMap& data, const QModelIndex& grid) const;
    Q_INVOKABLE void addToPrimary(const QString& group, const QModelIndexList& indexes);
    Q_INVOKABLE void moveGroup(const QString& sourceId, const QString& targetId, bool after);
    Q_INVOKABLE void moveToMore(const QModelIndex& index);
    bool isPrimary(const QModelIndex& index) const;
    bool pairedGrids(const QModelIndex& first, const QModelIndex& second) const;
    QModelIndex indexFor(const QString& tool, const QModelIndex& grid = {}) const;
    bool choose(const QModelIndex& index);
    QString keyForCell(const mu::palette::PaletteCell* cell) const;
    QModelIndex dragSourceGrid(const QVariantMap& data) const;

signals:
    void activeChanged();
    void presetActivated();
    void groupsChanged();
    void groupOrderChanged();

private:
    struct Group {
        QString id;
        QString label;
        int row;
        int moreRow;
        bool visible;
        bool expanded;
    };
    void setGroupFlag(const QString& id, const QString& key, bool Group::* flag, bool value);
    void saveOrder();

    std::vector<Group> m_groups;
    mu::palette::PaletteTreeModel* m_model = nullptr;
    mu::palette::AbstractPaletteController* m_controller = nullptr;
    const Mode m_mode;
    const QString m_settingsRoot;
    const QString m_groupSettings;
    QSet<QString> m_catalogKeys;
    QString m_active;
    QString m_activeGroup;
    bool m_activeInMore = false;
    bool m_saveQueued = false;
};
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <memory>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include "modularity/ioc.h"

namespace mu::palette { class Palette; }

namespace reprise {
// A read-only view over the engine's stock palette score. No project or
// score pointers are accepted, retained, or returned.
class StockPaletteIcons final : public QObject
{
    Q_OBJECT
public:
    explicit StockPaletteIcons(muse::modularity::ContextPtr context, QObject* parent = nullptr,
                              std::function<bool()> allowed = {});
    Q_INVOKABLE QVariantMap icon(const QString& palette, const QString& item, const QVariantMap& appearance) const;

private:
    muse::modularity::ContextPtr m_context;
    std::function<bool()> m_allowed;
    mutable QHash<QString, std::shared_ptr<mu::palette::Palette>> m_catalogs;
};
}


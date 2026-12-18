// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>
#include <utility>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include "async/asyncable.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/dynamic.h"
#include "engraving/types/symnames.h"
#include "engraving/types/typesconv.h"
#include "extensions/iextensionsprovider.h"
#include "palette/ipaletteviewfilter.h"
#include "scopedbundlesettings.h"
#include "trustedbundlepaths.h"

namespace reprise {
class InstalledPaletteViewFilter final : public mu::palette::IPaletteViewFilter, public muse::async::Asyncable
{
public:
    using Palette = mu::palette::Palette;
    using Registry = muse::extensions::IExtensionsProvider;

    void init(const std::shared_ptr<Registry>& registry, const muse::Uri& owner, QStringList approved)
    {
        if (!registry) return;
        m_registry = registry;
        m_owner = owner;
        m_approved = std::move(approved);
        registry->enabledChanged().onReceive(this, [this](const muse::extensions::ExtensionUri& uri) {
            if (uri == m_owner) reload();
        });
        registry->manifestListChanged().onNotify(this, [this]() { reload(); });
        scopedBundleSettingsChanged().onNotify(this, [this]() { reload(); });
        reload();
    }

    bool hides(Palette::Type type) const override { return m_groups.contains(int(type)); }

    bool hides(const mu::engraving::EngravingItem& item) const override
    {
        using namespace mu::engraving;
        if (m_symbols.isEmpty()) return false;
        const auto matches = [this](const QString& family, auto name) {
            return m_symbols.contains(family + QLatin1Char(':') + QString::fromLatin1(name.ascii()));
        };
        if (item.isDynamic() && matches(QStringLiteral("dynamic"), TConv::toXml(toDynamic(&item)->dynamicType()))) return true;
        if (item.type() == ElementType::ARTICULATION
            && matches(QStringLiteral("articulation"), SymNames::nameForSymId(toArticulation(&item)->symId()))) return true;
        if (item.type() == ElementType::BAR_LINE
            && matches(QStringLiteral("barline"), TConv::toXml(toBarLine(&item)->barLineType()))) return true;
        return matches(QStringLiteral("element"), TConv::toXml(item.type()));
    }

    muse::async::Notification changed() const override { return m_changed; }

private:
    void reload()
    {
        QSet<int> groups;
        QSet<QString> symbols;
        if (const auto registry = m_registry.lock(); registry && registry->isEnabled(m_owner)) {
            const auto manifest = registry->manifest(m_owner);
            const auto root = canonicalManifestBundle(manifest.path.toQString(), m_approved);
            if (manifest.isValid() && !root.isEmpty()) {
                const auto asset = containedBundleFile(root, QStringLiteral("palette-visibility.json"), QStringLiteral("json"));
                QFile file(asset);
                if (!asset.isEmpty() && file.open(QIODevice::ReadOnly) && file.size() > 0 && file.size() <= 4096) {
                    const auto list = QJsonDocument::fromJson(file.read(4097));
                    const auto settings = ScopedBundleSettings(scopedBundleSettingsPath(m_owner.toString())).read();
                    if (list.isArray() && list.array().size() <= 12) {
                        readRules(list.array(), settings.value(QStringLiteral("value")).toMap(), groups, symbols);
                    }
                }
            }
        }
        if (groups != m_groups || symbols != m_symbols) {
            m_groups = std::move(groups);
            m_symbols = std::move(symbols);
            m_changed.notify();
        }
    }

    static void readRules(const QJsonArray& rows, const QVariantMap& settings, QSet<int>& groups, QSet<QString>& symbols)
    {
        static const QRegularExpression safeKey(QStringLiteral("^[a-zA-Z][a-zA-Z0-9]{0,47}$"));
        static const QRegularExpression safeSymbol(QStringLiteral("^[a-zA-Z0-9-]{1,48}$"));
        for (const auto& value : rows) {
            const auto rule = value.toObject();
            const auto option = rule.value(QStringLiteral("option")).toString();
            if (!safeKey.match(option).hasMatch() || !settings.value(option).toBool()) continue;
            const auto group = rule.value(QStringLiteral("palette")).toString();
            if (group == QStringLiteral("clef")) groups.insert(int(Palette::Type::Clef));
            else if (group == QStringLiteral("key-signature")) groups.insert(int(Palette::Type::KeySig));
            else if (group == QStringLiteral("time-signature")) groups.insert(int(Palette::Type::TimeSig));
            else {
                for (const auto& family : { QStringLiteral("dynamic"), QStringLiteral("articulation"),
                                           QStringLiteral("barline"), QStringLiteral("element") }) {
                    const auto ids = rule.value(family).toArray();
                    if (ids.size() > 48) continue;
                    for (const auto& item : ids) {
                        const auto id = item.toString();
                        if (safeSymbol.match(id).hasMatch()) symbols.insert(family + QLatin1Char(':') + id);
                    }
                }
            }
        }
    }
    std::weak_ptr<Registry> m_registry;
    muse::Uri m_owner;
    QStringList m_approved;
    QSet<int> m_groups;
    QSet<QString> m_symbols;
    muse::async::Notification m_changed;
};
}

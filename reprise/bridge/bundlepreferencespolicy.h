// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

#include "trustedbundlepaths.h"

namespace reprise {
struct BundlePreferencesContribution {
    QUrl source;
    QString title;
    bool shortcutsNavigation = false;
};

// Pure discovery/validation: returns inert data; does not load the QML,
// create storage, dispatch navigation, or approve any extension. The caller
// supplies the enabled registry winner and authoritative approved installed
// roots; never populate this list from manifest, URI prefix or a dev override.
inline std::optional<BundlePreferencesContribution> describeBundlePreferences(
    const QString& registryUri, const QString& registryManifest, bool enabled,
    const QStringList& approvedInstalledRoots, bool hasShortcutsPage)
{
    if (!enabled || registryUri.isEmpty()) {
        return {};
    }
    const auto root = canonicalManifestBundle(registryManifest, approvedInstalledRoots);
    if (root.isEmpty()) {
        return {};
    }
    constexpr qint64 limit = 64 * 1024;
    QFile file(QDir(root).filePath(QStringLiteral("manifest.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray bytes = file.read(limit + 1);
    if (bytes.size() > limit || file.error() != QFileDevice::NoError) {
        return {};
    }
    const auto manifest = QJsonDocument::fromJson(bytes).object();
    const auto declared = manifest.value(QStringLiteral("preferences"));
    if (manifest.value(QStringLiteral("uri")).toString() != registryUri
        || manifest.value(QStringLiteral("apiversion")).toDouble() != 2 || !declared.isObject()) {
        return {};
    }

    const auto page = declared.toObject();
    const auto title = page.value(QStringLiteral("title")).toString();
    const auto component = page.value(QStringLiteral("component")).toString();
    const auto shortcuts = page.value(QStringLiteral("shortcutsNavigation"));
    if (title.trimmed().isEmpty() || title.size() > 80 || title.contains(QLatin1Char('<'))
        || title.contains(QLatin1Char('>')) || title.contains(QLatin1Char('\n'))
        || (page.contains(QStringLiteral("shortcutsNavigation")) && !shortcuts.isBool())) {
        return {};
    }
    for (auto it = page.begin(); it != page.end(); ++it) {
        if (it.key() != QStringLiteral("component") && it.key() != QStringLiteral("title")
            && it.key() != QStringLiteral("shortcutsNavigation")) {
            return {};
        }
    }
    const auto qml = containedBundleFile(root, component, QStringLiteral("qml"));
    if (qml.isEmpty()) {
        return {};
    }
    return BundlePreferencesContribution{ QUrl::fromLocalFile(qml), title, hasShortcutsPage && shortcuts.toBool() };
}
}

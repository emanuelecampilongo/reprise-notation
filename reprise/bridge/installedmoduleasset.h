// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <span>

#include <QRegularExpression>
#include "trustedbundlepaths.h"

namespace reprise {
// Supplied by trusted installation composition, not by an extension manifest.
// Active bundle identity and module storage identity are deliberately distinct:
// the latter is stable across grouping, and does not authorize an extension.
struct InstalledModuleScope {
    const char* directory;
    const char* storageId;
};
struct InstalledModuleAsset {
    QString canonicalPath;
    QString storageId;
};

inline std::optional<InstalledModuleAsset> containedInstalledModuleAsset(
    const QString& canonicalBundle, const QString& relative,
    const QString& suffix, std::span<const InstalledModuleScope> registeredModules)
{
    static const QRegularExpression form(QStringLiteral(
        R"(\A([a-z0-9][a-z0-9-]{0,47})/([A-Za-z0-9][A-Za-z0-9_.-]{0,95})\z)"));
    const auto parts = form.match(relative);
    if (canonicalBundle.isEmpty() || !parts.hasMatch()) {
        return {};
    }
    const auto moduleName = parts.captured(1);
    QString storageId;
    for (const auto& module : registeredModules) {
        if (moduleName != QString::fromLatin1(module.directory)) {
            continue;
        }
        // Ambiguous installed mappings are never resolved by declaration order.
        if (!storageId.isEmpty() || !module.storageId || !*module.storageId) {
            return {};
        }
        storageId = QString::fromLatin1(module.storageId);
    }
    if (storageId.isEmpty()) {
        return {};
    }
    const auto expected = QDir(canonicalBundle).filePath(moduleName);
    if (QDir(expected).canonicalPath() != expected) {
        return {};
    }
    const auto file = containedBundleFile(expected, parts.captured(2), suffix);
    if (file.isEmpty()) {
        return {};
    }
    return InstalledModuleAsset { file, storageId };
}


// Manifest action paths are resolved by the framework before reaching the
// dispatcher. Accept only the exact path of a registered installed module.
inline std::optional<InstalledModuleAsset> containedInstalledAction(
    const QString& canonicalBundle, const QString& resolvedAction,
    std::span<const InstalledModuleScope> registeredModules)
{
    if (canonicalBundle.isEmpty() || !QDir::isAbsolutePath(resolvedAction)) {
        return {};
    }
    const auto path = QDir::fromNativeSeparators(resolvedAction);
    const auto parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.contains(QStringLiteral(".")) || parts.contains(QStringLiteral(".."))) {
        return {};
    }
    // Resource directory APIs can supply a trailing separator before the
    // loader appends /extensions. Fold redundant separators, not aliases.
    const auto cleanPath = QDir::cleanPath(path);
    const auto relative = QDir(canonicalBundle).relativeFilePath(cleanPath);
    const auto asset = containedInstalledModuleAsset(canonicalBundle, relative, QStringLiteral("js"), registeredModules);
    return asset && asset->canonicalPath == cleanPath ? asset : std::nullopt;
}

// The entry path is engine-owned metadata, not a string supplied by the
// extension. A basename requested by that entry can only resolve beside it.
inline std::optional<InstalledModuleAsset> containedAssetForInstalledEntry(
    const QString& canonicalBundle, const QString& entryFromEngine, const QString& basename,
    const QString& suffix, std::span<const InstalledModuleScope> registeredModules)
{
    if (canonicalBundle.isEmpty() || !QDir::isAbsolutePath(entryFromEngine)
        || basename.contains(QLatin1Char('/')) || basename.contains(QLatin1Char('\\'))) {
        return {};
    }
    const auto entry = QFileInfo(entryFromEngine).canonicalFilePath();
    if (entry.isEmpty()) {
        return {};
    }
    const auto relative = QDir(canonicalBundle).relativeFilePath(entry);
    const auto source = containedInstalledModuleAsset(canonicalBundle, relative, QStringLiteral("js"), registeredModules);
    if (!source || source->canonicalPath != entry || QDir::fromNativeSeparators(entryFromEngine) != entry) {
        return {};
    }
    return containedInstalledModuleAsset(canonicalBundle, relative.section(QLatin1Char('/'), 0, 0)
                                        + QLatin1Char('/') + basename, suffix, registeredModules);
}
}

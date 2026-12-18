// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDir>
#include <QFileInfo>
#include <QStringList>

namespace reprise {
// Framework Manifest::path is the actual manifest.json file, whereas
// ApiContext::bundlePath is the containing directory.
inline QString canonicalManifestBundle(const QString& manifestPath, const QStringList& trustedBundles)
{
    const QFileInfo manifest(manifestPath);
    if (!manifest.isFile() || manifest.fileName() != QStringLiteral("manifest.json")) {
        return {};
    }
    const QString bundle = manifest.dir().canonicalPath();
    if (bundle.isEmpty() || !trustedBundles.contains(bundle)
        || manifest.canonicalFilePath() != QDir(bundle).filePath(QStringLiteral("manifest.json"))) {
        return {};
    }
    return bundle;
}

inline QString authorizedBundle(const QString& callerDirectory, const QString& manifestPath,
                                const QStringList& trustedBundles)
{
    if (callerDirectory.isEmpty() || !QDir::isAbsolutePath(callerDirectory)) {
        return {};
    }
    const QString bundle = canonicalManifestBundle(manifestPath, trustedBundles);
    return !bundle.isEmpty() && QDir(callerDirectory).canonicalPath() == bundle ? bundle : QString();
}

inline QString containedBundleFile(const QString& canonicalBundle, const QString& name, const QString& suffix)
{
    if (canonicalBundle.isEmpty() || name.isEmpty() || name.contains(QLatin1Char('/'))
        || name.contains(QLatin1Char('\\')) || QDir::isAbsolutePath(name)) {
        return {};
    }
    const QString expected = QDir(canonicalBundle).filePath(name);
    const QFileInfo file(expected);
    const QString canonical = file.canonicalFilePath();
    return file.fileName() == name && file.suffix() == suffix && file.isFile()
           && canonical == expected ? canonical : QString();
}
}

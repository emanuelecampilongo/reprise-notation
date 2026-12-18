// SPDX-License-Identifier: GPL-3.0-only
#include "bundledformatreader.h"
#include "trustedformatreader.h"
#include "scopedbundlesettings.h"

#include <utility>

#ifdef REPRISE_INSTALL_TRUSTED_FORMAT_READER_PILOT
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>

#include "iglobalconfiguration.h"
#include "modularity/ioc.h"

#include "trustedreader-package.h"
#endif

namespace {
#ifdef REPRISE_INSTALL_TRUSTED_FORMAT_READER_PILOT
QString readerOwner;
QVariantMap readerPreference;
#endif
}

QVariantMap reprise::bundledReaderPreference(const QString& ownerUri)
{
#ifdef REPRISE_INSTALL_TRUSTED_FORMAT_READER_PILOT
    if (!ownerUri.isEmpty() && ownerUri == readerOwner) {
        return readerPreference;
    }
#else
    Q_UNUSED(ownerUri)
#endif
    return {};
}

std::unique_ptr<reprise::TrustedFormatRegistration> reprise::installBundledReader()
{
#ifdef REPRISE_INSTALL_TRUSTED_FORMAT_READER_PILOT
    readerOwner.clear();
    readerPreference.clear();
    using Registry = mu::project::INotationReadersRegister;
    auto* global = muse::modularity::globalIoc();
    const auto config = global->resolve<muse::IGlobalConfiguration>("reprise_bridge");
    const auto registry = global->resolve<Registry>("reprise_bridge");
    const auto extensions = global->resolve<muse::extensions::IExtensionsRegister>("reprise_bridge");
    if (!config || !registry || !extensions) {
        return {};
    }
    const QString root = QDir(config->appDataPath().toQString()).canonicalPath();
    if (root.isEmpty()) {
        return {};
    }
    const QString dir = QDir(root).filePath(QStringLiteral("extensions/" REPRISE_PILOT_BUNDLE_DIRECTORY));
    if (QDir(dir).canonicalPath() != dir) {
        return {};
    }
    const QFileInfo manifestFile(QDir(dir).filePath(QStringLiteral("manifest.json")));
    if (!manifestFile.isFile() || manifestFile.isSymLink() || manifestFile.canonicalFilePath() != manifestFile.absoluteFilePath()
        || manifestFile.size() <= 0 || manifestFile.size() > 16384) {
        return {};
    }
    const QByteArray manifestHash = QByteArray::fromHex(REPRISE_PILOT_MANIFEST_SHA);
    QFile file(manifestFile.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray bytes = file.read(16385);
    if (bytes.size() > 16384 || QCryptographicHash::hash(bytes, QCryptographicHash::Sha256) != manifestHash) {
        return {};
    }
    const auto manifest = QJsonDocument::fromJson(bytes).object();
    const auto contributions = manifest.value("contributes").toObject().value("reprise.reader.v1").toArray();
    if (contributions.size() != 1) {
        return {};
    }
    const auto reader = contributions.at(0).toObject();
    TrustedFormatReaderSpec spec;
    spec.bundleDirectory = dir;
    spec.manifestSha256 = manifestHash;
    const auto ownerUri = manifest.value("uri").toString();
    spec.uri = muse::Uri(ownerUri.toStdString());
    QVariantMap preferenceInfo;
    if (reader.contains(QStringLiteral("preference"))) {
        const auto preference = reader.value(QStringLiteral("preference")).toObject();
        const auto key = preference.value(QStringLiteral("key")).toString();
        const auto defaultEnabled = preference.value(QStringLiteral("defaultEnabled"));
        static const QRegularExpression keyPattern(QStringLiteral(R"(\A[a-z][A-Za-z0-9]{0,62}\z)"));
        const auto path = scopedBundleSettingsPath(ownerUri.toStdString());
        if (preference.size() != 2 || !keyPattern.match(key).hasMatch() || !defaultEnabled.isBool() || path.isEmpty()) {
            return {};
        }
        preferenceInfo = {{QStringLiteral("key"), key}, {QStringLiteral("defaultEnabled"), defaultEnabled.toBool()}};
        spec.userEnabled = [path, key, initial = defaultEnabled.toBool()]() {
            const auto snapshot = ScopedBundleSettings(path).read();
            if (!snapshot.contains(QStringLiteral("revision"))) {
                return false;
            }
            const auto values = snapshot.value(QStringLiteral("value")).toMap();
            if (!values.contains(key)) {
                return initial;
            }
            const auto value = values.value(key);
            return value.metaType().id() == QMetaType::Bool && value.toBool();
        };
    }
    spec.executableName = reader.value("helper").toString();
    if (spec.executableName != QStringLiteral(REPRISE_PILOT_HELPER_FILENAME)) {
        return {};
    }
    spec.executableSha256 = QByteArray::fromHex(REPRISE_PILOT_HELPER_SHA);
    const auto labels = reader.value("labels").toObject();
    const QString locale = QLocale().name();
    QString label = labels.value(locale).toString();
    if (label.isEmpty()) {
        label = labels.value(locale.section('_', 0, 0)).toString();
    }
    if (label.isEmpty()) {
        label = labels.value("en").toString();
    }
    spec.format.label = label.toStdString();
    const auto suffixes = reader.value("suffixes").toArray();
    for (const auto& suffix : suffixes) {
        if (!suffix.isString()) {
            return {};
        }
        spec.format.suffixes.push_back(suffix.toString().toStdString());
    }
    auto registration = TrustedFormatRegistration::install(registry, extensions, std::move(spec));
    if (registration && !preferenceInfo.isEmpty()) {
        readerOwner = ownerUri;
        readerPreference = std::move(preferenceInfo);
    }
    return registration;
#else
    return {};
#endif
}

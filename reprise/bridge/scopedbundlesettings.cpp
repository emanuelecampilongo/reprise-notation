// SPDX-License-Identifier: GPL-3.0-only
#include "scopedbundlesettings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLockFile>
#include <QSettings>
#include <QRegularExpression>
#include <QUuid>

#include "iglobalconfiguration.h"
#include "log.h"

namespace reprise {
muse::async::Notification scopedBundleSettingsChanged()
{
    static muse::async::Notification changed;
    return changed;
}

QString scopedBundleSettingsPath(const std::string& uri)
{
    const auto config = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>("reprise_bridge");
    if (!config || uri.empty()) {
        return {};
    }
    const auto digest = QCryptographicHash::hash(QByteArray::fromStdString(uri), QCryptographicHash::Sha256).toHex();
    return QDir(config->userAppDataPath().toQString()).filePath(QStringLiteral("extension-preferences/")
                                                               + QString::fromLatin1(digest) + QStringLiteral(".ini"));
}

bool validScopedBooleanPreference(const QString& setting)
{
    static const QRegularExpression nested(QStringLiteral(R"(\A[A-Za-z][A-Za-z0-9]{0,47}(?:\.[A-Za-z][A-Za-z0-9]{0,47})?\z)"));
    return nested.match(setting).hasMatch();
}

bool scopedBooleanPreferenceEnabled(const QString& path, const QString& setting)
{
    if (!validScopedBooleanPreference(setting)) return false;
    const auto parts = setting.split(QLatin1Char('.'));
    const auto stored = ScopedBundleSettings(path).read().value(QStringLiteral("value")).toMap();
    const auto value = parts.size() == 2 ? stored.value(parts.at(0)).toMap().value(parts.at(1)) : stored.value(parts.at(0));
    // The preference opts out explicitly. Legacy profiles have no entry.
    return value.metaType().id() != QMetaType::Bool || value.toBool();
}

ScopedBundleSettings::ScopedBundleSettings(QString path, QObject* parent)
    : QObject(parent), m_path(std::move(path))
{}

void ScopedBundleSettings::guard(AccessCheck check)
{
    m_accessCheck = std::move(check);
    if (!m_accessCheck) {
        m_revoked = true;
    }
}

bool ScopedBundleSettings::accessible() const
{
    if (!m_revoked && m_accessCheck && !m_accessCheck()) {
        m_revoked = true;
    }
    return !m_revoked && !m_path.isEmpty();
}

QVariantMap ScopedBundleSettings::read() const
{
    if (!accessible()) {
        return {};
    }
    QSettings settings(m_path, QSettings::IniFormat);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        return {};
    }
    return { { "revision", settings.value(QStringLiteral("revision"), QString()).toString() },
             { "value", settings.value(QStringLiteral("value"), QVariantMap()).toMap() } };
}

bool ScopedBundleSettings::compareAndSet(const QString& revision, const QVariantMap& value)
{
    return !compareAndSetRevision(revision, value).isEmpty();
}

QString ScopedBundleSettings::compareAndSetRevision(const QString& revision, const QVariantMap& value)
{
    if (!accessible() || QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact).size() > 16384
        || !QDir().mkpath(QFileInfo(m_path).absolutePath())) {
        LOGW() << "Scoped settings save rejected: unavailable storage, oversized payload, or inaccessible directory";
        return {};
    }
    QLockFile lock(m_path + QStringLiteral(".cas.lock"));
    if (!lock.tryLock(0)) {
        LOGW() << "Scoped settings could not acquire the writer lock:" << int(lock.error());
        return {};
    }
    QSettings settings(m_path, QSettings::IniFormat);
    settings.sync();
    if (settings.status() != QSettings::NoError || settings.value(QStringLiteral("revision"), QString()).toString() != revision) {
        LOGW() << "Scoped settings write rejected before commit; read status:" << int(settings.status());
        return {};
    }
    settings.setValue(QStringLiteral("value"), value);
    const auto committedRevision = QUuid::createUuid().toString(QUuid::WithoutBraces);
    settings.setValue(QStringLiteral("revision"), committedRevision);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        LOGW() << "Scoped settings could not commit:" << int(settings.status());
        return {};
    }
    lock.unlock();
    scopedBundleSettingsChanged().notify();
    return committedRevision;
}
}

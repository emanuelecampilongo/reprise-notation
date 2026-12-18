// SPDX-License-Identifier: GPL-3.0-only
#include "scopedbundlesettings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLockFile>
#include <QSettings>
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

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <QObject>
#include <QVariantMap>

#include "modularity/ioc.h"
#include "async/notification.h"

namespace reprise {
// Bundles never receive this filename, only the read / compare-and-set port.
muse::async::Notification scopedBundleSettingsChanged();
QString scopedBundleSettingsPath(const std::string& uri);
bool validScopedBooleanPreference(const QString& setting);
bool scopedBooleanPreferenceEnabled(const QString& path, const QString& setting);

class ScopedBundleSettings : public QObject
{
    Q_OBJECT

public:
    explicit ScopedBundleSettings(QString path, QObject* parent = nullptr);

    using AccessCheck = std::function<bool()>;
    void guard(AccessCheck check);

    Q_INVOKABLE QVariantMap read() const;
    Q_INVOKABLE bool compareAndSet(const QString& revision, const QVariantMap& value);
    Q_INVOKABLE QString compareAndSetRevision(const QString& revision, const QVariantMap& value);

private:
    bool accessible() const;
    QString m_path;
    AccessCheck m_accessCheck;
    mutable bool m_revoked = false;
};
}

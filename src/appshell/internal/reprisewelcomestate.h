// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QSettings>
#include <QString>

namespace mu::appshell {
// Owned by Reprise branding, not by normal MuseScore settings or extensions.
class RepriseWelcomeState
{
public:
    explicit RepriseWelcomeState(const QString& path) : m_path(path) {}

    bool showOnStartup() const
    {
        if (m_path.isEmpty()) {
            return true;
        }
        QSettings settings(m_path, QSettings::IniFormat);
        settings.setFallbacksEnabled(false);
        return settings.value(key(), true).toBool();
    }

    bool setShowOnStartup(bool show)
    {
        if (m_path.isEmpty()) {
            return false;
        }
        QSettings settings(m_path, QSettings::IniFormat);
        settings.setFallbacksEnabled(false);
        settings.setAtomicSyncRequired(true);
        if (show) {
            if (!settings.contains(key())) {
                return settings.status() == QSettings::NoError;
            }
            settings.remove(key());
        } else {
            settings.setValue(key(), false);
        }
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

    bool restoreScheduled() const
    {
        if (m_path.isEmpty()) return false;
        QSettings settings(m_path, QSettings::IniFormat);
        settings.setFallbacksEnabled(false);
        return settings.value(restoreKey(), false).toBool();
    }

    bool scheduleRestore(bool pending)
    {
        if (m_path.isEmpty()) return false;
        QSettings settings(m_path, QSettings::IniFormat);
        settings.setFallbacksEnabled(false);
        settings.setAtomicSyncRequired(true);
        if (pending) settings.setValue(restoreKey(), true);
        else settings.remove(restoreKey());
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

    // Explicit allowlist of one owned setting; no section, directory or
    // other settings file is removed. Cancel never calls this method.
    bool restoreDefaultsIfConfirmed(bool confirmed) { return !confirmed || setShowOnStartup(true); }

private:
    static QString key() { return QStringLiteral("welcome/showOnStartup"); }
    static QString restoreKey() { return QStringLiteral("reprise/restoreOnNextStart"); }
    const QString m_path;
};
}

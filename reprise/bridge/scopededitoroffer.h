// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <utility>
#include <QList>
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <QStringList>
#include "modularity/ioc.h"

namespace reprise {
// This port exposes an immutable preview and records an explicit choice.
// The editor must also close with acceptance; it cannot edit the score itself.
class ScopedEditPreview final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap summary READ summary CONSTANT)
public:
    explicit ScopedEditPreview(QVariantMap summary) : m_summary(std::move(summary)) {}
    QVariantMap summary() const { return m_summary; }
    QString choice() const { return m_choice; }
    Q_INVOKABLE bool approve(const QString& choice)
    {
        if (!m_choice.isEmpty() || !m_summary.contains(choice)) return false;
        m_choice = choice;
        return true;
    }
private:
    const QVariantMap m_summary;
    QString m_choice;
};

class ScopedEditorOffer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool repriseDesktopShortcutAvailable READ repriseDesktopShortcutAvailable NOTIFY repriseDesktopShortcutAvailableChanged)

public:
    using QObject::QObject;

    // Only the authorized native bridge calls issue(), never arbitrary QML.
    static QString issue(const QUrl& source, const QString& storagePath, const QString& title, QObject* scoreEdits = nullptr,
                         bool shortcutsNavigation = false);
    struct Binding {
        QString property;
        QString storagePath;
        std::function<bool()> authorize;
    };
    // Native callers supply registry checks and paths. QML receives only the ports.
    using ShortcutLookup = std::function<QVariantMap(const QString&)>;
    static QString issueBound(const QUrl& source, const QString& title, QList<Binding> bindings,
                              std::function<bool()> authorizeEditor, bool shortcutsNavigation = false,
                              muse::modularity::ContextPtr stockPaletteContext = {}, bool desktopShortcut = false,
                              ShortcutLookup shortcutLookup = {});
    static void revoke(const QString& ticket);
    Q_INVOKABLE QVariantMap take(const QString& ticket);
    bool repriseDesktopShortcutAvailable() const;
    Q_INVOKABLE QString createRepriseDesktopShortcut() const;
    Q_INVOKABLE QString portableShortcut(int key, int modifiers) const;
    Q_INVOKABLE QVariantMap effectiveShortcutConflicts(const QString& sequence) const;

signals:
    void repriseDesktopShortcutAvailableChanged();

private:
    std::function<bool()> m_allowDesktopShortcut;
    ShortcutLookup m_shortcutLookup;
};
}

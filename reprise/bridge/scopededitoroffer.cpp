// SPDX-License-Identifier: GPL-3.0-only
#include "scopededitoroffer.h"

#include <QHash>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <memory>
#include <QUuid>

#include "scopedbundlesettings.h"
#include "scopedkeyevent.h"
#include "stockpaletteicons.h"
#include "translation.h"

#ifdef Q_OS_WIN
#include "windowsdesktopshortcut.h"
#endif

namespace reprise {
namespace {
struct Offer {
    QUrl source;
    QString storagePath;
    QString title;
    QPointer<QObject> scoreEdits;
    bool shortcutsNavigation = false;
    QList<ScopedEditorOffer::Binding> bindings;
    std::function<bool()> authorizeEditor;
    std::shared_ptr<bool> live;
    muse::modularity::ContextPtr stockPaletteContext;
    bool desktopShortcut = false;
    ScopedEditorOffer::ShortcutLookup shortcutLookup;
};

QHash<QString, Offer>& offers()
{
    static QHash<QString, Offer> value;
    return value;
}

QHash<QString, std::weak_ptr<bool>>& liveOffers()
{
    static QHash<QString, std::weak_ptr<bool>> value;
    return value;
}
}

QString ScopedEditorOffer::issue(const QUrl& source, const QString& storagePath, const QString& title, QObject* scoreEdits, bool shortcutsNavigation)
{
    if (!source.isLocalFile() || storagePath.isEmpty() || title.isEmpty() || title.size() > 160) {
        return {};
    }
    const auto ticket = QUuid::createUuid().toString(QUuid::WithoutBraces);
    offers().insert(ticket, { source, storagePath, title, scoreEdits, shortcutsNavigation, {}, {}, {}, {} });
    return ticket;
}

QString ScopedEditorOffer::issueBound(const QUrl& source, const QString& title, QList<Binding> bindings,
                                      std::function<bool()> authorizeEditor, bool shortcutsNavigation,
                                      muse::modularity::ContextPtr stockPaletteContext, bool desktopShortcut, ShortcutLookup shortcutLookup)
{
    if (!source.isLocalFile() || title.trimmed().isEmpty() || title.size() > 160
        || bindings.isEmpty() || bindings.size() > 8 || !authorizeEditor || !authorizeEditor()) {
        return {};
    }
    static const QRegularExpression name(QStringLiteral(R"(\A[a-z][A-Za-z0-9]{0,40}Storage\z)"));
    QSet<QString> properties;
    QSet<QString> paths;
    for (const auto& binding : bindings) {
        if (!name.match(binding.property).hasMatch() || properties.contains(binding.property)
            || binding.storagePath.isEmpty() || paths.contains(binding.storagePath)
            || !binding.authorize || !binding.authorize()) {
            return {};
        }
        properties.insert(binding.property);
        paths.insert(binding.storagePath);
    }
    const auto ticket = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto live = std::make_shared<bool>(true);
    offers().insert(ticket, { source, {}, title, {}, shortcutsNavigation, std::move(bindings), std::move(authorizeEditor), live,
                              std::move(stockPaletteContext), desktopShortcut, std::move(shortcutLookup) });
    liveOffers().insert(ticket, live);
    return ticket;
}

void ScopedEditorOffer::revoke(const QString& ticket)
{
    if (auto live = liveOffers().take(ticket).lock()) {
        *live = false;
    }
    offers().remove(ticket);
}

bool ScopedEditorOffer::repriseDesktopShortcutAvailable() const
{
    return m_allowDesktopShortcut && m_allowDesktopShortcut();
}

QString ScopedEditorOffer::createRepriseDesktopShortcut() const
{
#ifdef Q_OS_WIN
    if (!m_allowDesktopShortcut || !m_allowDesktopShortcut()) {
        return muse::qtrc("reprise/desktop-shortcut", "Could not save the Reprise Notation shortcut on your desktop.");
    }
    using reprise::DesktopShortcutStatus;
    switch (reprise::createDesktopShortcut()) {
    case DesktopShortcutStatus::Created:
        return muse::qtrc("reprise/desktop-shortcut", "Reprise Notation shortcut created on your desktop.");
    case DesktopShortcutStatus::Updated:
        return muse::qtrc("reprise/desktop-shortcut", "Reprise Notation shortcut updated on your desktop.");
    case DesktopShortcutStatus::NoRepairNeeded:
    case DesktopShortcutStatus::AlreadyPresent:
        return muse::qtrc("reprise/desktop-shortcut", "The Reprise Notation shortcut is already on your desktop.");
    case DesktopShortcutStatus::NameConflict:
        return muse::qtrc("reprise/desktop-shortcut", "A different shortcut or file with the same name is already on your desktop. It was not changed.");
    case DesktopShortcutStatus::DesktopUnavailable:
        return muse::qtrc("reprise/desktop-shortcut", "Could not access your desktop folder.");
    case DesktopShortcutStatus::TargetUnavailable:
        return muse::qtrc("reprise/desktop-shortcut", "Could not identify this installation of Reprise Notation.");
    case DesktopShortcutStatus::Failed:
        return muse::qtrc("reprise/desktop-shortcut", "Could not save the Reprise Notation shortcut on your desktop.");
    }
#endif
    return {};
}

QString ScopedEditorOffer::portableShortcut(int key, int modifiers) const
{
    return m_shortcutLookup ? portableScopedShortcut(key, Qt::KeyboardModifiers::fromInt(modifiers)) : QString();
}

QVariantMap ScopedEditorOffer::effectiveShortcutConflicts(const QString& sequence) const
{
    if (!m_shortcutLookup || sequence.isEmpty() || sequence.size() > 64) return {};
    return m_shortcutLookup(sequence);
}

QVariantMap ScopedEditorOffer::take(const QString& ticket)
{
    m_shortcutLookup = {};
    if (m_allowDesktopShortcut) {
        m_allowDesktopShortcut = {};
        emit repriseDesktopShortcutAvailableChanged();
    }
    const auto offer = offers().take(ticket);
    if (!offer.source.isValid()) {
        return {};
    }
    QVariantMap initial { { "source", offer.source }, { "title", offer.title } };
    if (!offer.bindings.isEmpty()) {
        if (!offer.live || !*offer.live || !offer.authorizeEditor()) {
            revoke(ticket);
            return {};
        }
        for (const auto& binding : offer.bindings) {
            if (!binding.authorize()) {
                revoke(ticket);
                return {};
            }
        }
        QVariantMap ports;
        for (const auto& binding : offer.bindings) {
            auto* port = new ScopedBundleSettings(binding.storagePath, this);
            port->guard([live = offer.live, editor = offer.authorizeEditor, owner = binding.authorize]() {
                if (!*live || !editor()) {
                    *live = false;
                    return false;
                }
                return owner();
            });
            ports.insert(binding.property, QVariant::fromValue(static_cast<QObject*>(port)));
        }
        if (offer.stockPaletteContext) {
            auto* stock = new StockPaletteIcons(offer.stockPaletteContext, this, [live = offer.live, editor = offer.authorizeEditor]() {
                if (!*live || !editor()) {
                    *live = false;
                    return false;
                }
                return true;
            });
            ports.insert(QStringLiteral("stockPalettes"), QVariant::fromValue(static_cast<QObject*>(stock)));
        }
        connect(this, &QObject::destroyed, [ticket]() { revoke(ticket); });
        initial.insert(QStringLiteral("ports"), ports);
        if (offer.shortcutLookup) {
            m_shortcutLookup = [live = offer.live, editor = offer.authorizeEditor, lookup = offer.shortcutLookup](const QString& sequence) {
                if (!*live || !editor()) {
                    *live = false;
                    return QVariantMap();
                }
                return lookup(sequence);
            };
            initial.insert(QStringLiteral("shortcutLookupAvailable"), true);
        }
#ifdef Q_OS_WIN
        if (offer.desktopShortcut) {
            m_allowDesktopShortcut = [live = offer.live, editor = offer.authorizeEditor]() {
                if (!*live || !editor()) {
                    *live = false;
                    return false;
                }
                return true;
            };
            emit repriseDesktopShortcutAvailableChanged();
        }
#endif
    } else {
        auto* storage = new ScopedBundleSettings(offer.storagePath, this);
        initial.insert(QStringLiteral("storage"), QVariant::fromValue(static_cast<QObject*>(storage)));
    }
    if (offer.shortcutsNavigation) {
        initial.insert(QStringLiteral("shortcutNavigationAvailable"), true);
    }
    if (offer.scoreEdits) {
        initial.insert(QStringLiteral("scoreEdits"), QVariant::fromValue(offer.scoreEdits.data()));
    }
    return initial;
}
}

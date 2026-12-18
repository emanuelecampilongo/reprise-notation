// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <iterator>
#include <map>
#include <utility>
#include <memory>
#include <QCryptographicHash>
#include <QDir>
#include "global/async/asyncable.h"
#include "extensions/iextensionsprovider.h"
#include "shortcuts_v2/iexternalshortcutpresets.h"
#include "namedpresetnativeoverlay.h"
#include "namedpresetoverrides.h"
#include "scopedbundlesettings.h"

namespace reprise {
class InstalledShortcutProfiles final : public muse::shortcuts::IExternalShortcutPresets,
                                        public muse::async::Asyncable
{
public:
    using Registry = muse::extensions::IExtensionsProvider;
    using Descriptor = muse::shortcuts::ExternalPresetDescriptor;
    using View = muse::shortcuts::ExternalPresetView;
    using Rows = muse::shortcuts::ShortcutList;

    bool claimFirstProfileInitialization() { return !std::exchange(m_firstProfileInitialized, true); }

    void bind(const void* contextMarker, const std::shared_ptr<Registry>& registry, const QString& installedRoot)
    {
        if (!contextMarker || !registry || installedRoot.isEmpty()) return;
        m_registries[contextMarker] = {registry, installedRoot};
        registry->enabledChanged().onReceive(this, [this](const muse::extensions::ExtensionUri&) { m_changed.notify(); });
        registry->manifestListChanged().onNotify(this, [this]() { m_changed.notify(); });
        m_changed.notify();
    }

    void unbind(const void* contextMarker)
    {
        if (m_registries.erase(contextMarker)) m_changed.notify();
    }

    std::vector<Descriptor> availablePresets() const override
    {
        std::vector<Descriptor> offers;
        for (const auto& candidate : catalog()) {
            offers.push_back({ token(candidate.id), candidate.title.toStdString() });
        }
        return offers;
    }

    // A display title is not authority. Require the exact provider-owned
    // token and a currently enabled, installed offer in the trusted catalog.
    bool isActiveOffer(const NamedPresetId& id, const std::string& effectivePreset) const
    {
        if (effectivePreset.empty() || effectivePreset != token(id)) return false;
        const auto offers = catalog();
        return std::any_of(offers.cbegin(), offers.cend(), [&](const auto& offer) { return offer.id == id; });
    }

    std::string initialDefaultToken() const override
    {
        std::string result;
        for (const auto& candidate : catalog()) {
            if (!candidate.initialDefault) continue;
            if (!result.empty()) return {}; // No implicit winner between providers.
            result = token(candidate.id);
        }
        return result;
    }

    std::optional<View> preview(const std::string& id, const Rows& platformDefaults) const override
    {
        const auto snapshot = read(id, platformDefaults);
        return snapshot ? std::optional<View>(snapshot->view) : std::nullopt;
    }

    muse::Ret updateOverrides(const std::string& id, const std::string& expectedRevision,
                              const Rows& platformDefaults, const Rows& changedRows) override
    {
        const auto snapshot = read(id, platformDefaults);
        if (!snapshot || snapshot->view.revision != expectedRevision) return muse::make_ret(muse::Ret::Code::NotAllowed);
        auto proposed = snapshot->view.effective;
        std::vector<std::pair<std::string,std::string>> changes;
        for (const auto& change : changedRows) {
            const auto signature = std::pair{ change.scope, change.command.toString() };
            if (std::find(changes.cbegin(), changes.cend(), signature) != changes.cend()) {
                return muse::make_ret(muse::Ret::Code::BadData);
            }
            changes.push_back(signature);
            const auto target = std::find_if(proposed.begin(), proposed.end(), [&](const auto& row) {
                return row.command == change.command && row.scope == change.scope;
            });
            if (target == proposed.end() || change.autoRepeat != target->autoRepeat
                || change.standardKey != target->standardKey) return muse::make_ret(muse::Ret::Code::BadData);
            target->sequences = change.sequences;
        }
        NamedPresetOverrides delta { snapshot->selected, {} };
        for (size_t i = 0; i < proposed.size(); ++i) {
            if (proposed[i].sequences == snapshot->view.defaults[i].sequences) continue;
            const auto& item = proposed[i];
            PresetShortcutRow row { QString::fromStdString(item.scope), QString::fromStdString(item.command.toString()), {} };
            for (const auto& text : item.sequences) {
                const auto portable = QString::fromStdString(text);
                const auto sequence = QKeySequence::fromString(portable, QKeySequence::PortableText);
                if (sequence.isEmpty() || sequence.toString(QKeySequence::PortableText) != portable) {
                    return muse::make_ret(muse::Ret::Code::BadData);
                }
                row.shortcuts.push_back(sequence);
            }
            delta.rows.push_back(std::move(row));
        }
        const auto next = overlayNativeShortcutRows(platformDefaults,
            [](const auto& row) { return row.command.toString(); }, snapshot->entries, snapshot->selected, delta);
        if (!next || *next != proposed) return muse::make_ret(muse::Ret::Code::BadData);
        return save(*snapshot, id, delta);
    }

    muse::Ret resetOverrides(const std::string& id, const std::string& expectedRevision,
                             const Rows& platformDefaults) override
    {
        const auto snapshot = read(id, platformDefaults);
        if (!snapshot || snapshot->view.revision != expectedRevision) return muse::make_ret(muse::Ret::Code::NotAllowed);
        return save(*snapshot, id, {snapshot->selected, {}});
    }

    muse::async::Notification availabilityChanged() const override { return m_changed; }

private:
    struct Bound {
        std::weak_ptr<Registry> registry;
        QString installedRoot;
    };

    struct Snapshot {
        View view;
        NamedPresetId selected;
        std::vector<NamedPresetCandidate> entries;
        QString storageRevision;
    };

    static QString settingsPath(const std::string& id)
    {
        // This is a separate, hashed namespace, not commandShortcutsUserAppDataPath.
        return scopedBundleSettingsPath("external-shortcuts-profile/" + id);
    }

    std::optional<Snapshot> read(const std::string& id, const Rows& platformDefaults) const
    {
        auto entries = catalog();
        const auto it = std::find_if(entries.cbegin(), entries.cend(), [&](const auto& row) { return token(row.id) == id; });
        if (it == entries.cend()) return {};
        const auto selected = it->id;
        ScopedBundleSettings store(settingsPath(id));
        const auto data = store.read();
        if (!data.contains(QStringLiteral("revision"))) return {};
        const auto storeRevision = data.value(QStringLiteral("revision")).toString();
        const auto value = data.value(QStringLiteral("value")).toMap();
        const auto overrides = value.isEmpty() ? std::nullopt : decodeNamedPresetOverrides(selected, value);
        if (!value.isEmpty() && !overrides) return {};
        const auto command = [](const auto& row) { return row.command.toString(); };
        auto defaults = overlayNativeShortcutRows(platformDefaults, command, entries, selected);
        auto effective = overrides ? overlayNativeShortcutRows(platformDefaults, command, entries, selected, overrides) : defaults;
        if (!defaults || !effective) return {};

        QCryptographicHash digest(QCryptographicHash::Sha256);
        digest.addData(storeRevision.toUtf8());
        const auto addRows = [&digest](const Rows& rows) {
            for (const auto& row : rows) {
                digest.addData(QByteArray::fromStdString(row.command.toString()));
                digest.addData(QByteArray(1, '\0'));
                digest.addData(QByteArray::fromStdString(row.scope));
                digest.addData(QByteArray(1, '\0'));
                for (const auto& key : row.sequences) {
                    digest.addData(QByteArray::fromStdString(key));
                    digest.addData(QByteArray(1, '\0'));
                }
                digest.addData(QByteArray(1, '\n'));
            }
        };
        addRows(*defaults);
        addRows(*effective);
        return Snapshot{ {std::move(*defaults), std::move(*effective), digest.result().toHex().toStdString(), true},
                         selected, std::move(entries), storeRevision };
    }

    muse::Ret save(const Snapshot& snapshot, const std::string& id, const NamedPresetOverrides& delta)
    {
        const auto payload = encodeNamedPresetOverrides(delta);
        if (!payload || !equalCatalogs(snapshot.entries, catalog())) return muse::make_ret(muse::Ret::Code::NotAllowed);
        ScopedBundleSettings store(settingsPath(id));
        if (!store.compareAndSet(snapshot.storageRevision, *payload)) return muse::make_ret(muse::Ret::Code::NotAllowed);
        m_changed.notify();
        return muse::make_ok();
    }
    static std::string token(const NamedPresetId& id)
    {
        const auto key = id.ownerUri.toUtf8() + QByteArray(1, '\0') + id.localId.toUtf8();
        return "extension:" + QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().toStdString();
    }

    static bool equalCatalogs(const std::vector<NamedPresetCandidate>& a, const std::vector<NamedPresetCandidate>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) {
            const auto& left = a[i];
            const auto& right = b[i];
            if (left.id != right.id || left.title != right.title || left.initialDefault != right.initialDefault
                || left.delta.size() != right.delta.size()) return false;
            for (size_t j = 0; j < left.delta.size(); ++j) {
                const auto& x = left.delta[j];
                const auto& y = right.delta[j];
                if (x.command != y.command || x.scope != y.scope || x.shortcuts != y.shortcuts) return false;
            }
        }
        return true;
    }

    std::vector<NamedPresetCandidate> catalog() const
    {
        std::optional<std::vector<NamedPresetCandidate>> agreed;
        for (const auto& [marker, bound] : m_registries) {
            const auto source = bound.registry.lock();
            if (!source) continue;
            std::vector<NamedPresetCandidate> fresh;
            for (const auto& manifest : source->manifestList(muse::extensions::Filter::Enabled)) {
                if (!source->isEnabled(manifest.uri)) continue;
                auto local = discoverNamedPresets(QString::fromStdString(manifest.uri.toString()),
                                                   manifest.path.toQString(), true, {bound.installedRoot});
                fresh.insert(fresh.end(), std::make_move_iterator(local.begin()), std::make_move_iterator(local.end()));
            }
            std::sort(fresh.begin(), fresh.end(), [](const auto& left, const auto& right) { return token(left.id) < token(right.id); });
            // A disagreement during another window's reload temporarily reverts to stock.
            if (agreed && !equalCatalogs(*agreed, fresh)) return {};
            agreed = std::move(fresh);
        }
        return agreed.value_or(std::vector<NamedPresetCandidate>{});
    }

    std::map<const void*, Bound> m_registries;
    bool m_firstProfileInitialized = false;
    muse::async::Notification m_changed;
};
}

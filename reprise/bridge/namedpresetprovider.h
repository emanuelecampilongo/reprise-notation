// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <vector>
#include <QKeySequence>
#include <QStringList>

namespace reprise {
struct NamedPresetId {
    QString ownerUri;
    QString localId;
    bool operator==(const NamedPresetId&) const = default;
};

struct PresetShortcutRow {
    QString scope;
    QString command;
    std::vector<QKeySequence> shortcuts;
};

struct NamedPresetCandidate {
    NamedPresetId id;
    QString title;
    std::vector<PresetShortcutRow> delta;
    bool initialDefault = false;
};

struct NamedPresetOverrides {
    NamedPresetId id;
    std::vector<PresetShortcutRow> rows;
};

// Inert discovery. Authoritative registry winner/enable state and the list of
// approved installed roots are host inputs; never derive trust from this ABI.
std::vector<NamedPresetCandidate> discoverNamedPresets(const QString& registryUri, const QString& registryManifest,
                                                     bool enabled, const QStringList& approvedInstalledRoots);

// Preflight only: make an independent list from the authoritative current
// catalog and stock bindings. An empty result means keep native handling; it
// does not mean select the stock preset or persist anything. Overrides must
// already belong to this exact selected provider id, not the native profile.
std::optional<std::vector<PresetShortcutRow>> previewNamedPreset(
    const std::vector<NamedPresetCandidate>& currentCatalog, const std::optional<NamedPresetId>& explicitSelection,
    const std::vector<PresetShortcutRow>& stock, const std::optional<NamedPresetOverrides>& savedOverrides = {});
}
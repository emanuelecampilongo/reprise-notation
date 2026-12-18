// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <string>
#include <vector>
#include "namedpresetprovider.h"

namespace reprise {
// ShortcutsRegister retains its own row and command types. Only extract
// their semantic key/sequences for validation, preserving metadata on copy.
template<class NativeRows, class ReadCommand>
std::optional<NativeRows> overlayNativeShortcutRows(
    const NativeRows& nativeDefaults, ReadCommand commandString,
    const std::vector<NamedPresetCandidate>& currentCatalog,
    const std::optional<NamedPresetId>& selected,
    const std::optional<NamedPresetOverrides>& overrides = {})
{
    std::vector<PresetShortcutRow> stock;
    stock.reserve(nativeDefaults.size());
    for (const auto& native : nativeDefaults) {
        PresetShortcutRow row{QString::fromStdString(native.scope),
                              QString::fromStdString(commandString(native)), {}};
        for (const auto& sequence : native.sequences) {
            const auto portable = QString::fromStdString(sequence);
            auto key = QKeySequence::fromString(portable, QKeySequence::PortableText);
            if (key.isEmpty() || key.toString(QKeySequence::PortableText) != portable) return {};
            row.shortcuts.push_back(std::move(key));
        }
        stock.push_back(std::move(row));
    }
    const auto overlay = previewNamedPreset(currentCatalog, selected, stock, overrides);
    if (!overlay || overlay->size() != nativeDefaults.size()) return {};

    NativeRows result = nativeDefaults;
    for (std::size_t i = 0; i < result.size(); ++i) {
        const auto& row = (*overlay)[i];
        if (row.scope != stock[i].scope || row.command != stock[i].command) return {};
        if (row.shortcuts == stock[i].shortcuts) continue;

        result[i].sequences.clear();
        result[i].sequences.reserve(row.shortcuts.size());
        for (const auto& key : row.shortcuts) {
            result[i].sequences.push_back(key.toString(QKeySequence::PortableText).toStdString());
        }
    }
    return result;
}
}

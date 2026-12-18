// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>

#include <QRegularExpression>
#include <QVariantMap>

namespace reprise {
struct ToolbarVisibilityKeys {
    QString hideAll;
    QString visibilityOverrides;
    QString moduleHiddenActions;
};

inline std::optional<ToolbarVisibilityKeys> toolbarVisibilityKeys(const QString& hideAll,
                                                                  const QString& overrides, const QString& moduleHidden)
{
    static const QRegularExpression key(QStringLiteral(R"(\A[A-Za-z][A-Za-z0-9]{0,47}\z)"));
    if (!key.match(hideAll).hasMatch() || !key.match(overrides).hasMatch() || !key.match(moduleHidden).hasMatch()
        || hideAll == overrides || hideAll == moduleHidden || overrides == moduleHidden) return {};
    return ToolbarVisibilityKeys { hideAll, overrides, moduleHidden };
}

inline std::optional<bool> toolbarVisibilityOverride(const QVariantMap& preferences, const QString& action,
                                                      const ToolbarVisibilityKeys& keys)
{
    if (preferences.value(keys.hideAll).toBool()) return true; // Preserve historic hide-all value handling.
    const auto value = preferences.value(keys.visibilityOverrides).toMap().value(action);
    if (value.metaType().id() == QMetaType::Bool) return !value.toBool();
    return {};
}

inline bool toolbarButtonHidden(const QVariantMap& preferences, const QString& action,
                                const QString& key = QStringLiteral("hiddenToolbarActions"))
{
    const QVariant overrides = preferences.value(key);
    if (overrides.metaType().id() != QMetaType::QVariantMap || action.isEmpty()) {
        return false;
    }
    const QVariant hidden = overrides.toMap().value(action);
    return hidden.metaType().id() == QMetaType::Bool && hidden.toBool();
}
}
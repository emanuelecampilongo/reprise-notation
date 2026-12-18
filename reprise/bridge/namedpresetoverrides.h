// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <QVariantMap>
#include "namedpresetprovider.h"

namespace reprise {
// A versioned codec for a preset-specific store, not a profile selector.
// Never read the default shortcuts file through this API.
std::optional<QVariantMap> encodeNamedPresetOverrides(const NamedPresetOverrides& overrides);
std::optional<NamedPresetOverrides> decodeNamedPresetOverrides(const NamedPresetId& expected, const QVariantMap& value);
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QSettings>
#include "async/notification.h"

namespace reprise {
inline constexpr auto PANEL = "panel/enabled";
inline constexpr auto BUTTON = "panel/changeClef/enabled";
inline constexpr auto HIDE_PALETTE = "panel/changeClef/hidePalette";
inline constexpr auto FINALE = "panel/changeClef/finale";
inline constexpr auto KEY_BUTTON = "panel/changeKey/enabled";
inline constexpr auto KEY_HIDE_PALETTE = "panel/changeKey/hidePalette";
inline constexpr auto KEY_FINALE = "panel/changeKey/finale";
inline constexpr auto KEY_NATURALS = "panel/changeKey/naturals";
inline constexpr auto KEY_DOUBLE_BARLINE = "panel/changeKey/doubleBarline";
inline constexpr auto TIME_BUTTON = "panel/changeTime/enabled";
inline constexpr auto TIME_HIDE_PALETTE = "panel/changeTime/hidePalette";
inline constexpr auto TIME_FINALE = "panel/changeTime/finale";
inline constexpr auto SHAPE_BUTTON = "panel/smartShape/enabled";
inline constexpr auto SHAPE_HIDE_PALETTE = "panel/smartShape/hidePalette";
inline constexpr auto SHAPE_MAGNETIC = "panel/smartShape/magnetic";

QSettings productSettings();
muse::async::Notification productSettingsChanged();
}

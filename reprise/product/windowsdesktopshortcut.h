// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

namespace reprise {
enum class DesktopShortcutStatus {
    Created,
    Updated,
    AlreadyPresent,
    NameConflict,
    DesktopUnavailable,
    TargetUnavailable,
    Failed
};

// The only app entry point: use the current user's Desktop and the current application identity.
DesktopShortcutStatus createDesktopShortcut();

namespace desktopshortcut {
// Internal Windows implementation seam for tests with an isolated fake Desktop.
// An empty executable denotes an AppsFolder (package identity) target.
bool isLegacyPackageTarget(const QString& path, const QString& packageRoot, const QString& packageFamily);
DesktopShortcutStatus save(const QString& desktop, const QString& shellTarget, const QString& executable,
                           const QString& packageRoot = {});
}
}

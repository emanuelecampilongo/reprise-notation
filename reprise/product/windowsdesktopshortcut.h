// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

namespace reprise {
enum class DesktopShortcutStatus {
    Created,
    Updated,
    AlreadyPresent,
    NoRepairNeeded,
    NameConflict,
    DesktopUnavailable,
    TargetUnavailable,
    Failed
};

// The only app entry point: use the current user's Desktop and the current application identity.
DesktopShortcutStatus createDesktopShortcut();
// Repairs only a recognized Store-generated link; never creates a missing Desktop shortcut.
void repairPackagedDesktopShortcut();

namespace desktopshortcut {
// Internal Windows implementation seam for tests with an isolated fake Desktop.
// An empty executable denotes an AppsFolder (package identity) target.
bool isLegacyPackageTarget(const QString& path, const QString& packageRoot, const QString& packageFamily);
bool isLegacyInstallerShortcut(const QString& path, const QString& packageRoot, const QString& packageFamily,
                               const QString& icon, int iconIndex, const QString& description, const QString& workingDirectory);
DesktopShortcutStatus save(const QString& desktop, const QString& shellTarget, const QString& executable,
                           const QString& packageRoot = {}, bool repairOnly = false);
}
}

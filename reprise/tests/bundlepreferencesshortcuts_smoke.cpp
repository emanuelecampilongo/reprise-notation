// SPDX-License-Identifier: GPL-3.0-only
// Standalone host dispatch smoke. No app, profile, extension or QML loaded.
#include "bundlepreferencesshortcuts.h"

using namespace reprise;

class MockDialogScope final : public IPreferencesShortcutsScope
{
public:
    bool isActiveContribution() const override { return alive && current && enabledWinner; }
    bool mayLeaveWithoutApplyingDraft() const override { return !editorOpen; }
    bool showExistingShortcutsInSameDialog() override
    {
        if (!existingShortcuts) {
            return false;
        }
        ++switches;
        keyboardFocused = true;
        current = false;
        return true;
    }

    bool alive = true;
    bool enabledWinner = true;
    bool current = true;
    bool editorOpen = false;
    bool existingShortcuts = true;
    bool keyboardFocused = false;
    int switches = 0;
};

int main()
{
    auto dialog = std::make_shared<MockDialogScope>();
    BundlePreferencesShortcutsLease noCapability(dialog, false);
    if (noCapability.requestShortcuts() != PreferencesShortcutsResult::Unavailable || dialog->switches) {
        return 9;
    }
    BundlePreferencesShortcutsLease navigation(dialog, true);
    dialog->editorOpen = true;
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::EditorOpen || dialog->switches) {
        return 1;
    }
    dialog->editorOpen = false;
    dialog->enabledWinner = false;
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::StaleContribution || dialog->switches) {
        return 2;
    }
    dialog->enabledWinner = true;
    dialog->alive = false;
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::StaleContribution || dialog->switches) {
        return 3;
    }
    dialog->alive = true;
    dialog->existingShortcuts = false;
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::Unavailable || dialog->switches) {
        return 4;
    }
    dialog->existingShortcuts = true;
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::Shown
        || dialog->switches != 1 || !dialog->keyboardFocused) {
        return 5;
    }
    // A cached signal from a page that is no longer current cannot navigate.
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::StaleContribution || dialog->switches != 1) {
        return 6;
    }
    dialog->current = true;
    navigation.revoke();
    if (navigation.requestShortcuts() != PreferencesShortcutsResult::Unavailable || dialog->switches != 1) {
        return 7;
    }
    BundlePreferencesShortcutsLease secondLease(dialog, true);
    dialog.reset();
    return secondLease.requestShortcuts() == PreferencesShortcutsResult::Unavailable ? 0 : 8;
}

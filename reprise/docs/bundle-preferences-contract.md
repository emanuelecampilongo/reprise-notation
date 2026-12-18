# Generic opt-in bundle preferences: discovery contract

This is an isolated design and tested, inert C++ policy. It is not connected
to boot, the Preferences dialog, extension installation or the extension
registry. It does not change standard Preferences pages or load any QML.

A registered, enabled API2 bundle can declare this optional object:

    "preferences": {
        "title": "Tool settings",
        "component": "Settings.qml",
        "shortcutsNavigation": true
    }

Receive *the registry winner*, not a filesystem scan of arbitrary manifests.
Read the declaration only after existing canonical-root authorization. The
approved list for this hosting context must contain installed authorized
bundles only, not a development override, a manifest-supplied path, an
extension URI prefix, or all discovered bundles. Limit it to one component;
a basename-only canonical file may not escape through a symlink. Malformed
or unknown fields fail closed. The result is a local component URL plus a
plain title and one capability bit. There is no route/URL from the bundle.

## What must be approved and wired before the policy can be used

1. A narrow, optional bridge-to-preferences provider should query the
   registry and carry the authenticated bundle identity and dedicated scope,
   not let Preferences discover arbitrary executable files. Use the existing
   extension-host deployment policy. The framework loader currently discards
   this extra manifest field; a bounded parser on the authenticated registry
   winner avoids rewriting a shared SDK. No change to generic plugin trust.
2. The generic Preferences container needs a page-contribution slot, lazy
   loading on explicit page visit, a stable host-owned page identity, and
   immediate unloading/invalidation when the extension disables. Existing
   native tabs, apply behavior and key profiles must be untouched. Failures
   should leave other pages accessible.
3. Inject a scoped storage port derived from the exact selected registry URI;
   never inject a filename, an app-wide settings object or caller-chosen URI.
   Add a revocable lifetime gate before issuing the port, so closing the page
   or disabling the extension invalidates access. The plugin owns all edits,
   text, translations and save/cancel validation.
4. Instead of generic URL dispatch, the single optional signal may switch
   the already open dialog to the existing native Shortcuts page ID. Recheck
   capability, lifetime and page existence at dispatch, move focus to that
   tab and do not silently apply a pending draft. Expose no page string,
   externals or filesystem rights. No Finale profile button or policy.
5. Canonicalizing the top-level component does not sandbox QML dependencies.
   Reuse the approval policy for executable bundle QML; do not promise
   isolation or load arbitrary third-party manifests automatically. Confirm
   equivalence to the trusted editor context before hosting Preferences
   content, including imports, late callbacks and disable during edits.

The MetaTools PreferencesSection.qml can consume this contract after those
gates are wired. Run the independent QtCore bundlepreferencespolicy_smoke
fixture and the plugin-side qmltestrunner row tests before the actual route
acceptance, then verify open→configure→cancel/apply→Shortcuts in one dialog,
disable/revoke on open, and no effect on stock Preferences in a fresh profile.

## Typed same-dialog navigation adapter

bundlepreferencesshortcuts.h is a native, host-facing lease. It is not
registered as an extension API and does not add a preference provider.
The host constructs it only after declaration validation, with the
capability bit and a weak scope tied to a single live contribution/dialog.
Connect the whitelisted parameterless shortcutsRequested signal to
requestShortcuts; there must be no plugin-supplied route, target object,
page ID, or URI. The native port targets only the current existing Shortcuts
page and may not open a second dialog. Revalidate the exact active page and
enabled registry winner when handling the signal; revoke on disable,
replace, unmount or close. Refuse navigation while the assignment editor
is open, without applying or dropping its draft. The plugin button enforces
the same restriction and re-enables after the editor closes.

The standalone typed smoke uses a fake host scope to verify successful
same-dialog selection, focus, missing page, dirty editor, stale page,
disabled contribution, dead dialog, teardown and revocation. The committed
Qt Quick Test verifies that even a programmatic button signal cannot request
navigation while the live assignments editor is open.

## Live fallback: existing standalone editor

Preferences still has no dynamically registered extension page. The
existing authorized Configure Metatools editor can now request Shortcuts
without adding such a page, without adding trust roots, and without a
plugin-controlled route. The installed declaration must match the exact
already-enabled, approved bundled component. Development overrides do not
receive this capability. A clean dialog offers the single typed action;
it finishes the plugin dialog first, then the native bridge revalidates
the registry winner and opens the existing native Preferences dialog at
Shortcuts. No keyboard profile is selected or persisted. An already open
Preferences dialog blocks the action so it cannot produce a duplicate
or attempt to reach into another panel. The separate same-dialog lease
remains unregistered for any future safe native contribution provider.

### Single integrated UI pass

1. Enable the already installed Reprise Metatools through Extensions, then
   open Extensions > Configure Metatools. Go to Shortcuts must be visible.
   Activate it by keyboard. The assignment dialog must close and exactly
   one native Preferences dialog must open at Shortcuts, preserving the
   active shortcut profile and assignments.
2. Repeat after changing an assignment without saving. The Go to
   Shortcuts button must refuse navigation; Cancel must not apply the
   draft. Existing normal OK and Cancel must never open Preferences.
3. While native Preferences is open, verify no second Preferences dialog
   is created. Disable the extension and ensure neither editor nor its
   navigation can be invoked. A dev-only bundle must retain its prior
   modal behavior without this affordance.
4. Verify other installed plugin editors still open, accept and cancel
   unchanged. The source-only inline PreferencesSection and same-dialog
   port are not claimed as an installed native page.

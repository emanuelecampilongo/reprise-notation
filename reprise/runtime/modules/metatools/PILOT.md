# Metatools pilot

Configure the notation bridge and the optional pilot bundle:
`-DMUE_BUILD_REPRISE_BRIDGE=ON -DMUE_INSTALL_REPRISE_METATOOLS_PILOT=ON`.
Install the application normally, then enable **Reprise Metatools** in
Extensions. Nothing is enabled or armed on first launch.

## Acceptance

1. Open a disposable score. From the toolbar or Extensions menu select
   **Articulation Metatools**. Hold **S** and single-click a note. Verify
   staccato and one Undo. Release **S** and verify native click behaviour.
2. Open **Extensions > Configure Metatools**, assign staccato to a free key
   and clear **S**, then choose **OK**. Restart the application, re-arm
   Articulation Metatools and verify the new key while **S** passes through.
3. Edit the key again, choose **Cancel**, reopen the dialog and verify no
   change. Check Escape/close and Restore Metatool defaults plus **OK**.
4. Switch to **Expression Metatools**; use **F** on a rest to apply **fp**.
   The same key selects fermata in Articulation Metatools. Switching views
   or losing focus clears a held key; the two marking tables stay distinct.
5. Toggle the current tool off or disable the extension from Extensions.
   Verify the stock keyboard and selection workflow are unchanged.

## Plugin settings and toolbar

The existing Extensions > Configure Metatools dialog is the entry point; no
extension QML has been mounted in native Preferences. The dialog distinguishes
toolbar availability (currently determined by enabled bundles and their
manifest actions) from contextual behavior. In Configure Metatools, turn off
**Use assigned keys in this tool** for Articulations or Expressions and save.
The tool no longer takes its assigned keys or applies a marking on click, but
the buttons, menu, saved assignments and standalone Expressions picker are
unchanged. Cancel writes nothing. Restore Metatool defaults resets assignments
only; it does not resume a paused tool. Re-enable the setting to use the
same assignments again.

Existing assignment-only records stay valid; a paused context is represented
by a reserved false value in the plugin's own atomic settings record. Older
pilot binaries do not understand that value. If moving the same profile back
to an older pilot, re-enable both contexts first or use a separate profile.

For the next native-toolbar slice, action availability and action presentation
must stay distinct: a generic visibility policy should suppress a registered
contribution by exact bundle/action identity without disabling commands,
changing assignments, or overriding any unrelated bundle. A toolbar-wide
hide should not erase saved per-action choices and should compose with the
native dock's life cycle and both notation/review views. Current manifests
only expose a static flag and enable/disable, so this pilot does not pretend
to offer per-button or entire-toolbar settings. Palette hiding and Finale 27
registration are likewise not settings in this dialog.

The desktop host provides trusted input delivery, scoped CAS settings, a
generic native editor dialog and an undoable typed marking operation. This
bundle supplies the commands, labels, mappings, editor and gesture rules.
The modal host receives only a one-use ticket from an authorized macro,
not a filesystem path or a global preference capability. The editor gets
only the bundle's own profile storage port. The pilot has separate explicit
trust configuration and no automatic enable step.

The in-process acceptance fixture
NotationAnchorsTests.ScopedMetaToolsQtHoldAndClickUsesConfiguredArticulationAndNativeUndo
feeds Qt key and pointer event objects directly into the notation router.
It loads the actual plugin scripts in QJSEngine and uses the real gesture
host and native Note drop on a disposable score. View hit testing and the
interaction's palette adapter are deterministic fixture seams; this is
not an OS-input, Quick focus, or extension-manager acceptance test.
Separately dispatched automation key and click calls do not demonstrate
that the logical key remained held at the time of the click.

## Optional preferences section (source-only)

PreferencesSection.qml is a reusable plugin view, not an installed
Preferences page. It uses the same scoped storage and editor as
Configure Metatools in Extensions. Its Shortcut button is hidden
unless a host supplies supported navigation, and requests navigation
through a signal. It never writes the keyboard profile or sends a URI.

At the pinned application, PreferencesModel::makeItems constructs
the native pages without an extension contribution provider. The
existing native extension manager implementation is the reference
for navigation: ExtensionsListModel opens muse://preferences with
currentPageId=shortcuts using native IInteractive. The public API2
InteractiveApi only offers openUrl through the OS platform API, not
that native dialog route. The former Reprise branch had a private
IPreferencesPageProvider and PreferencesPage.pageRequested, neither
of which is present in the pinned app.

A future host contribution should load an enabled bundle's declared
component, pass only its scoped storage and validated page-navigation
capability, and map shortcutsRequested to the existing dialog's
Shortcuts page. If inserted into an already open Preferences dialog,
switch pages rather than open a second dialog. Keep layouts, labels,
localizations, and assignment editing in the bundle. Until then,
Configure Metatools in Extensions remains the supported entry point.

## Historical Expressions coverage

The old Expressions picker default Dynamics grid
(smartshapepalette.cpp DEFAULT_EXPRESSION_DYNAMICS) contained pp, p, mp, mf,
f, ff, fp, sfz, sffz and sfp. All ten are now available as assignment choices
in the Expressions tab, together with the existing Metatool dynamics.
The three added choices do not take any default key. Existing overrides
are preserved; bindings using the new typed IDs require this bundle version.

To place one, assign an available key in Configure Metatools > Expressions,
choose OK, then arm Expression Metatools and hold that key while clicking
a note or rest. The plugin resolves exactly a native dynamic ID and uses the
existing anchored mark operation; it never creates custom text or playback logic.

There is also a separate **Extensions > Expressions** chooser. Click a single
note or rest, then open Expressions. The three groups start open:

- **Dynamics**: the ten markings in the historical default grid.
- **Text indications**: the thirteen character presets from the historical
  Expressions Text palette, including cantabile, con brio and maestoso.
- **Tempo**: metronome templates for half, quarter and eighth notes and their
  dotted equivalents, the thirteen historically available named tempi, and
  all seven metric-modulation templates. The 120 BPM quarter note remains
  the first preset. For absolute tempo, one decimal digit is accepted,
  including decimal comma; legal bounds are derived from the native beat
  length. Metronome values update print and playback; named texts keep
  their name while assigning playback speed. Relative templates display no
  absolute BPM field and use native metric modulation.

To modify an existing tempo, select its text on the score and open the same
command. The editor preloads a normal absolute tempo's BPM. A numeric
metronome mark keeps its beat symbol; a named mark keeps its printed text.
Cancel and an unchanged confirmation do not write. An unsupported relative,
special, or unusually formatted tempo is left intact. Modifying BPM of an
existing relative tempo was not a capability of the old absolute-BPM editor.

The exact selection, notation and revision are rechecked at confirmation,
with native palette Undo or one native property transaction. No arbitrary
markup is accepted from a plugin. The original click-to-open gesture,
customized palette layout/More, gradual line tempi and the Swing system-text
template are outside this batch. The historical a tempo and tempo primo use
native tempo-restoration types and do not accept BPM input. In particular,
synchronously opening a modal from the pointer's second press would need
a separately reviewed capture-to-dialog handoff rather than interrupt a
pointer/revision owner inside the modal event loop.

### One batch acceptance in the actual app

On a disposable score, verify a note gets sfz and a rest gets cantabile.
Insert half = 80.5, named Lento and quarter = dotted quarter. Check printed
tempo and playback, then Undo and Redo separately. Select printed half = 80.5,
open Expressions, verify preload, Cancel, then change it to 90 and verify
the printed figure and tempo map; Undo restores both. Select Lento and
verify a BPM edit does not rename it. A selected relative tempo must not
offer absolute-BPM editing. Check normal MetaTools bindings are unaffected.

For the restoration templates, select one note/rest, open Expressions, and
choose a tempo or tempo primo. No BPM field should appear. Confirm and check
the native tempo type and playback against a score containing a gradual change
and a distinct first tempo; Undo removes only the inserted mark, and Cancel
inserts nothing.

An ordinary double-click inside an existing rectangular selection preserves
its exact ticks and staves for Articulations and Expressions. The first
click continues to use the native selection behavior; the editor only opens
after release and restores the original rectangle if its score revision
still matches. A double-click without a captured rectangle still needs a
rhythm hit. MetaTool hold-and-click retains priority.

With Articulations active, drag from a blank part of the score to select
only enclosed articulations, ornaments, fermatas, and fingerings. Press
Delete during the drag or after release to remove only those markings.
Dragging a note or an existing marking keeps its native gesture. A normal
score range is never passed to the Delete command while Articulations is
active. Expressions continue to use normal mouse selection for this release.
## Language and toolbar limitations

The preferences and Expressions editors use the plugin's installed strings.js
dictionary. QML reads the active application locale through Qt.locale():
Muse's LanguagesService sets the default QLocale when it installs the chosen
language at startup; changing it requires the usual application restart.
Italian text is supplied by the bundle, with English source strings as
fallback. Music values, glyphs and marking identifiers are locale independent.
The scoped dialog can display the loaded view's optional title; other bundles
keep their original title.

Menu/toolbar items and the Extensions manager still display manifest titles:
the pinned API2 loader reads flat strings and the toolbar creates an
untranslatable title from them. For the future, a generic loader/provider
presentation contract would need to select localized metadata from the bundle
without changing action codes, context or discovery. Adding ignored localized
manifest fields or modifying app-global catalogs would not implement this.
The macro's no-selection preflight information dialog still uses English
because API2 macros have no verified app-language lookup at this pin.

The pinned extensions manager supports enable/disable, not the presentation of
a single manifest action. The ExtensionsToolBarModel constructs its entire
item list from enabled manifests and static showOnToolbar; the notation page
separately opens its dock on the same static condition. No user-authored
per-action display policy or persistent independent toolbar visibility
exists. Achieving those honestly would require a coordinated host change in
manager storage/UI, shared toolbar model and the notation/review dock policy.
This slice does not substitute disabling an extension for hiding its button.

For integrated acceptance, switch the application to Italian and restart.
Open Configure Metatools and Expressions through the existing Extensions
actions and check the modal titles, help, assignment/Cancel/OK controls and tempo
preset labels. Reopen using English or an unsupported dictionary locale,
verify fallback, and confirm the same written tempo. Re-run the clean
Go to Shortcuts transition and verify the host did not change other editors.

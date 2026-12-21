# Concepts

[Developer guide contents](README.md)

## 1. A small host, a plugin that decides behavior

> **Host and plugin:** the bundle declares features and owns interaction policy. A protected host exposes scoped bindings and validates requests. Native engraving remains responsible for score objects and Undo.

Read from left to right when adding a feature. Put labels, gestures, keys, settings and UI decisions in the plugin. Ask the host for a generic primitive only when an existing extension capability cannot do the job. The native application still owns engraving and transactions. For example, “Alt+slash in a Finale profile” is policy; “toggle beam slope on a valid beam” is a generic operation.

A host binding may validate who calls it, where the script or form belongs, whether the project accepts the edit, and whether a previous selection still applies. These checks are independent: successful installation is not permission to act in any context.

## 2. Scope, preview and Undo

> **A scoped gesture:** acquire a lease, capture an anchor, show a preview, then commit a validated native edit or clear the preview on cancellation.

Watch the difference between state changes and score edits. Armed state, highlights and captured targets are transient. A completed native mutation may create one Undo entry; failed validation, Escape and abandoned previews must not. Never hold a callback's event token until another unrelated event, or reuse an offer from a previous document.

Some operations narrow eligibility to the master score without linked parts. These are operation-specific Reprise checks, not a restriction on ordinary MuseScore editing. Verify both the full-score and linked-part paths, including a rejected edit leaving existing notation and Undo history unchanged.

For a concrete walkthrough, follow the selection-based clef and duration preview in the [workshops](workshops.md). To test a negative result, move the target while the editor is open and verify the edit does not silently land on the newly selected measure.

## 3. Optional import uses a separate reader pipeline

> **An optional score reader:** installed and enabled bundle → pinned helper reads MUSX bytes and emits MusicXML → native MusicXML reader → save as a separate MSCZ.

The reader manifest adds a format declaration. Packaging pins the exact helper and manifest; runtime authorization checks the enabled plugin and preference. The helper decodes the original bytes to MusicXML; the native reader opens the converted model. Save to a new MSCZ, not back to MUSX. See the [reader workshop](workshops.md) for build inputs and notices.

## Reader scope

The optional Finale bundle uses the generic protected reader registry. The helper decodes the original MUSX data from stdin with the pinned musxdom-based converter and emits MusicXML to stdout; the native reader builds the editable score. The converter never writes to the original. The plugin and setting must both allow the reader. A reader-enabled engineering build does not by itself establish what is included in a Store package.

| Preserved in supported cases | Still limited |
| --- | --- |
| Notes, rhythms and supported voices, ties, written slurs and grace slashes (isolated supported cases). | Complex voice/part structures, instrument identity and transposition may differ. The converter combines clearly identified two-staff piano groups; unfamiliar groups can still retain generic or split staff labels. |
| Assigned note lyrics, recognized written tempo expressions, common dynamics, and supported explicitly mapped articulations and accidental display marks. | Not every text, custom symbol, expression or accidental policy is represented. Printed tempo and playback are separate checks. |
| Validated system/page break boundaries at the corresponding measures, conventional repeat start/end barlines, and supported standard barlines. | Break boundaries are not page geometry. Conventional first and second endings are supported, but full layout/position fidelity and custom jumps or ending logic are not claimed. |

**Verification boundary.** An automated helper fixture does not establish that the registered format opens in the shipped app, and a successful GUI open does not establish engraving or audible playback fidelity. Test the packaged helper and the Windows file route separately. Open a copy, save and reopen the result as a new MSCZ, and compare staff grouping, written and concert pitch, lyrics, directions and repeats against the Finale source.


## Draft settings and preference pages

The host owns the Preferences dialog and the bundle-specific settings store. The installed bundle owns the four page labels, which groups appear, and the active-tab presentation. Tab selection and expanded groups are transient; switching pages must not write plugin options. The page reads and writes a shared draft for durable preferences. Test switching tabs with an unapplied toggle, then verify both Cancel (no durable write) and OK (only the edited key changes). Keep existing persisted keys when moving a control to another page.

## Toolbar labels and overflow

The bundle declares action order, visible labels and icon assets; the host renders them using the active theme and UI language. Keep the Reprise toolbar independent of the native note-input toolbar. At narrow widths, verify that hidden actions are reachable from the overflow menu, that keyboard navigation can activate them, and that native Undo and Redo remain available. Disable the bundle and check that its actions and labels disappear without affecting native commands.

## Scoped editors and filtered copy

An editor proposes a change for the bound target. It does not own the active score or open a general edit session. A fixed-size form can declare `bundleDialogResizable: false` on its root QML item. Supply readable minimum content dimensions and keep the confirmation controls reachable. Canceling a form must leave both the score and Undo history unchanged.

For filtered copying, check articulations and dynamics separately on an eligible source and target. The filter selects markings, not pitches or rhythms. Verify that unrelated tracks and score contents are unchanged, that a drag does not apply the gesture, and that each successful edit can be undone in one step. See [the copy binding and examples](callable-examples.md) for the scoped inputs.

## Rhythmic entry and MIDI

The plugin interprets input and requests an operation against a live score target. The host resolves the active view and scope before applying the native edit so a stale target cannot write into another score. For verification, test keyboard-only and held-MIDI entry separately, using a real supported MIDI port for hardware checks. Include a chord, a rest, loss of focus or port change, and a single Undo after a successful edit. A simulated key or MIDI fixture alone does not demonstrate device parity.

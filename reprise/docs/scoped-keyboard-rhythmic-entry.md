# Scoped keyboard rhythmic entry: native API proof

The candidate `RhythmicInputScope` sits behind an existing per-view trusted key callback. It is not in the application target, not a QObject registration, not a plugin manifest and not yet a callable JavaScript entry point. This branch is based on `d169bf32`; the four independent Speed Entry policy/mock/writer commits were cherry-picked before this slice. No general keyboard router, MIDI, application core or product preferences changed.

## One synchronous commitment

1. After verifying an enabled, explicitly activated canonical bundle URI, matching editable view, active focus and actual non-repeat **KeyPress**, the future host must create one scope for that callback. Never issue a writable scope in ShortcutOverride/key-up or to generic extensions, background actions, another view, text/modals, playback or read-only contexts.
2. The trusted resolver supplies the currently owned MasterScore, track, tick and monotonic generation (new on scope, cursor, selection, Undo/Redo, revision, or context change). An empty resolver result means no permission. The native scope also requires live ordinary note-by-name input, no special slur/grace/articulation state, and matching native cursor/track. The result is a random, opaque **one-use** cursor token. Neither score nor resolver is passed to the script. Destroy the scope on callback exit; no asynchronous or retained write.
3. The plugin chooses the musical mapping and passes a typed request: single note / chord / rest, binary duration and dot count, concert pitches and optional velocities, and cursor directive **Stay** or **ToEnd**. Only this scope can consume the token; invalid or stale input has no score/Undo effects. There is deliberately no built-in keyboard layout or advancement policy. A future adapter must bind the write method solely for the approved bundle and decode JS values strictly without coercion.
4. ToEnd requires an existing position exactly at the entry's end or the preplanned first remainder segment. It does not navigate by GUI keyboard events, skip occupied music, append measures or advance after failure/no-op. The exact native InputState change is part of the same transaction, so real Undo and Redo move position too.

The writer can now divide a single plain rest inside a regular measure as well as a whole-measure rest, allowing successive entries into untouched remainder rests. It cannot consume multiple rests or overwrite existing music, and the maximum/remainder decision is off-score before commit. When native note input starts with a selection, it must be exactly the single rest at the live cursor. Other single, multiple and range selections are refused. Replacing the selected rest clears the old selection; native Undo restores it and Redo clears it again. The view adapter must still verify actual cursor redraw/notation notifications under keyboard dispatch. Existing handwriting shortcuts, current MIDI gate and default native note entry are unchanged.

## Tested boundary

The native fixture calls the same typed API intended for the key callback, puts MuseScore into real Note Entry with a native cursor, enters a note, a chord and a rest at successive positions, then checks real Undo/Redo position restoration. It also checks no token when note input is disabled, wrong/cross-scope token, stale generation and changed track, a plugin Stay choice, and native SINGLE selection/Undo/Redo versus unrelated and multiple selections. The test binary uses existing engraving libraries and real score fixtures; not an app build or visual/keyboard/VM test.

Remaining work before calling this a usable keyboard feature: pick the exact historical mapping/workflow slice, bind this candidate to a single approved trusted bundle through the existing keyboard scope (requiring a narrow agreed host integration), verify real selection/cursor and editor feedback, and ensure disabled extension has no native shortcut regressions. Exclusive MIDI is deliberately untouched.

The selection-specific test translation unit compiled and linked on Tower; Windows App Control blocked execution of the resulting harness. The earlier seven native tests and twenty policy tests ran successfully before this selection adjustment. Selection Undo/Redo remains an unverified gate before app wiring.


## Request a rhythmic input source explicitly

    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggleRhythmicTool("entry.js", "keyboard", "");

The trusted caller names an entry in its own module. The third argument is an optional string delivered to the module's gesture callbacks; it is not interpreted as an input permission by the host. A second call with the same source, script and option releases the tool. A plain pointer tool does not receive rhythmic requests based on its file name. On a Windows build with the optional native physical-port integration, supported installed callers can instead request physical-midi:

    if (tools) tools.toggleRhythmicTool("entry.js", "physical-midi", "fixed-and-held");

A development override cannot grant physical MIDI access. Successful activation grants a scoped attempt to use the source in the score view, not unconditional capture: focus, input mode, score guards, a selected port and native MIDI preferences still apply.

### Choosing a cursor presentation

A trusted extension can opt into a different cursor when it starts a rhythmic
input session. Pass `"native"` for the stock cursor or `"plugin-overlay"` for
an optional plugin-owned overlay in the current accent color. The script may export
an inputOverlay(geometry) callback, returning a bounded array of [x, y, width, height]
rectangles in logical score coordinates. The host provides the current entry box,
measure bounds, staff spacing, and the displayed middle-C reference with diatonic step
height. If the callback is missing or returns invalid geometry, the native cursor
is used. The overlay never edits score data and is removed when the tool is released.

```js
function main() {
    const gestures = require("MuseApi.NotationGestures");
    if (!gestures) return;
    if (typeof gestures.toggleRhythmicToolWithCursor === "function") {
        return gestures.toggleRhythmicToolWithCursor("entry.js", "keyboard", "", "plugin-overlay");
    }
    return gestures.toggleRhythmicTool("entry.js", "keyboard", "");
}
```

The view owns the coordinate transform and native input lease. The script owns
the appearance: for example, the following callback draws a small crossbar at
the script's selected diatonic step. Returning no marks keeps the native cursor.

```js
function inputOverlay(g) {
    const y = g.referencePitchY - g.diatonicStepHeight * selectedStep;
    const thickness = g.staffSpace * 0.12;
    return [[g.entryX - g.staffSpace * 0.5, y - thickness * 0.5, g.staffSpace, thickness]];
}
```

### Insertion with overflow

An insertion may move entries to the next empty measure, redistribute through
a bounded run of compatible measures, or truncate at the current measure's
ending barline. These are explicitly chosen operations, not interpretations of
physical keys. The script chooses the workflow and dialog; the native host
previews supported operations without mutation, validates the focused score
and original cursor revision again after confirmation, and commits one undoable
edit on the target voice. Linked or otherwise protected material may be refused.
Leaving a voice intentionally overfilled is not supported by this capability.

### Cursor-only pointer handling and pending duration

Only an active scoped rhythmic editor may declare
`noteInputPointerPolicy: "cursor-only"`. The view's generic
`INotationViewInputHook::noteInputPointerPolicy()` defaults to native mouse
behavior. Opting in hides the native shadow note and prevents otherwise
unhandled primary/secondary pointer starts from inserting or deleting notes.
Middle-button panning is still native. The plugin chooses whether a gesture
repositions the input cursor, and what its overlay draws. Speed Entry reuses
`captureInputPosition(x, y)`, `enterNoteInputAtCapturedPosition(byDuration)`,
`displayedStepAt(y)`, and `inputOverlay(geometry)`. Clicking is not a request
to create a score element.

`INotationNoteInput::prepareDuration(duration)` changes pending input state
without changing a selected note/rest or creating an undo item. Preparation
outside entry is carried into the next by-note-name entry session. The
plugin's physical-key policy decides which keys invoke it; the default
MuseScore shortcuts do not change. Optional TAB reuses `enter-fret(0)` for the
open string and uses `setTabInputString(visualLine)` for navigation without
editing, with the current staff and tuning checked by the host.

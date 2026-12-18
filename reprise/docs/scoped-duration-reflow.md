# Scoped duration reflow

This capability works only within a trusted selection editor. It plans a length increase for an existing note or rest and shifts later entries in its voice when there is a compatible destination. It never gives extension code a score pointer or an open transaction. The Reprise plugin owns the Speed Entry command, dialog, confirmation and translations.

## Example

A trusted macro opens its own QML file using a scoped mark editor:

    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.openSelectedMarkEditor("DurationReflow.qml", "Extend across barlines");

The QML editor receives a selection-scoped scoreEdits object. A half note is 1, 2, 0 (numerator, denominator, dots). Ask for a read-only preview before offering a mutating action:

    const plan = scoreEdits.previewSelectedDurationReflow(1, 2, 0);
    if (plan.measures) {
        // After the user has accepted the preview:
        const result = scoreEdits.applySelectedDurationReflow(1, 2, 0);
        if (result === "applied") finished(true);
    }

The preview is empty if the selection is stale, no supported reflow crosses a barline, or the destination is unsafe. Otherwise measures includes the first and last affected measures; moved counts later entries repositioned; split counts notes or rests divided at barlines. Preview does not modify the score or the Undo history.

Apply resolves the original selection and recalculates the plan. It returns applied, stale or unsupported. Cancel the form without calling apply. A rejected or rolled-back operation changes no music; a successful edit is one Undo step. The core uses native ties for a chord split at the barline.

The initial scope is the first voice in an ordinary main-score staff with compatible full measures and a final measure rest; there is no new-measure creation. Pickups, linked parts, repeats, annotations in the destination, existing ties, tuplets, beams, lyrics, overlapping spanners and unsupported durations are intentionally excluded. The Speed Entry keyboard retains its existing safe local retime behavior; this confirmed command is explicitly invoked from the plugin menu.

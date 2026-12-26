// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const it = api && api.interactive;
    if (it) it.info("Change key signature", "The selected passage could not be restored safely. Select complete measures in the main score without linked parts, or deselect and double-click a note to use the score-wide key change.");
}

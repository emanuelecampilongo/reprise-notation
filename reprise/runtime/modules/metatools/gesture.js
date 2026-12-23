// SPDX-License-Identifier: GPL-3.0-only
function create(context) {
    const policy = require("./policy.js");
    const hold = policy.holdSession();
    hold.select(context);
    let chooser = false;
    let x0 = 0;
    let y0 = 0;
    let dragged = false;
    let rectangle = false;
    let deleted = false;
    let restoreRange = false;
    let projectRange = false;
    let useClickedMeasure = false;
    let marquee = false;
    let marqueeMark = null;
    let shiftGesture = false;
    const markTypes = context === "A" ? ["articulation", "ornament", "fermata", "fingering", "Arpeggio", "TremoloSingleChord", "ChordLine"]
        : ["dynamic", "staff-text", "Tempo", "SystemText", "RehearsalMark", "PlayTechAnnotation", "Expression"];

    function behavior(host, name) {
        return typeof host.bundlePreferenceEnabled !== "function" || host.bundlePreferenceEnabled("finaleBehaviors." + name);
    }

    // One callback may check a flag along several fallback paths. Keep
    // this cache local so the next event still observes an external edit.
    function sampleBehaviors(host) {
        const sampled = Object.create(null);
        return name => Object.prototype.hasOwnProperty.call(sampled, name)
            ? sampled[name] : (sampled[name] = behavior(host, name));
    }

    function key(phase, logicalKey, plain, keypad, repeat, host) {
        if (plain && !keypad && ["Del", "Delete"].includes(logicalKey) && behavior(host, "filteredMarkSelection")
            && typeof host.deleteFilteredSelection === "function") {
            const drawing = rectangle || marquee;
            if (phase === "press" && !repeat && (!drawing || dragged) && !deleted) {
                host.deleteFilteredSelection(markTypes);
                deleted = drawing;
            }
            return true;
        }
        const value = host.storedSettings();
        return hold.key({ phase, key: logicalKey, plain, keypad, repeat },
                        policy.assignmentOverrides(value));
    }

    function begin(host, x, y, doublePress, option, modifiers) {
        const enabled = sampleBehaviors(host);
        chooser = false;
        dragged = false;
        rectangle = false;
        deleted = false;
        restoreRange = projectRange = useClickedMeasure = marquee = false;
        marqueeMark = null;
        shiftGesture = modifiers === "shift";
        // Shift shares the rectangle gesture, not the unmodified write action.
        if (shiftGesture && doublePress) return false;
        const value = host.storedSettings();
        const assigned = policy.usesAssignedKeys(context, policy.assignmentOverrides(value));
        if (!assigned) hold.clear();
        x0 = x;
        y0 = y;
        if (!doublePress && enabled("leftRectangleSelection") && enabled("filteredMarkSelection") && typeof host.beginMarkMarquee === "function") {
            // Capture an existing multi-staff range before marquee starts. A
            // release without a drag can then preserve it for a second click.
            const keepRange = context === "E" && !shiftGesture && enabled("rangeMarkDoubleClick")
                && typeof host.rememberScoreRangeAt === "function" && typeof host.projectRememberedScoreRange === "function"
                && host.rememberScoreRangeAt(x, y);
            if (host.beginMarkMarquee(x, y, markTypes, shiftGesture)) {
                marquee = true;
                projectRange = keepRange;
                marqueeMark = assigned && !shiftGesture ? hold.pendingMark() : null;
                return true;
            }
        }
        if (assigned && !shiftGesture && hold.pointer({ phase: doublePress ? "double" : "press", plain: true, primary: true, x, y }, host)) return true;
        if (!doublePress) {
            const filter = enabled("filteredMarkSelection");
            const remembered = (filter || enabled("rangeMarkDoubleClick"))
                && typeof host.rememberScoreRangeAt === "function" && host.rememberScoreRangeAt(x, y);
            projectRange = remembered && filter && typeof host.projectRememberedScoreRange === "function";
            rectangle = !remembered && filter && enabled("leftRectangleSelection") && typeof host.beginElementRectangle === "function"
                && host.beginElementRectangle(x, y, markTypes);
            return projectRange || rectangle;
        }
        restoreRange = (context === "E" || typeof host.beginMarkMarquee !== "function") && enabled("rangeMarkDoubleClick")
            && typeof host.hasRememberedScoreRange === "function" && host.hasRememberedScoreRange();
        chooser = restoreRange || host.captureStart(x, y, 7, true);
        if (!chooser && (context === "E" || typeof host.beginMarkMarquee !== "function")
            && enabled("rangeMarkDoubleClick") && typeof host.captureStaffMeasureRhythm === "function") {
            useClickedMeasure = host.captureStaffMeasureRhythm(x, y);
            chooser = useClickedMeasure;
        }
        return chooser;
    }

    function inputReset() {
        hold.clear();
        chooser = rectangle = deleted = restoreRange = projectRange = useClickedMeasure = marquee = shiftGesture = false;
        marqueeMark = null;
    }
    function move(host, x, y) {
        if ((chooser || rectangle || projectRange || marquee) && Math.abs(x - x0) + Math.abs(y - y0) >= host.platformDragDistance()) dragged = true;
        if ((rectangle || marquee) && dragged && !deleted) host.previewElementRectangle(x, y);
    }
    function finish(host, x, y) {
        const enabled = sampleBehaviors(host);
        if ((chooser || rectangle || projectRange || marquee) && Math.abs(x - x0) + Math.abs(y - y0) >= host.platformDragDistance()) dragged = true;
        if (marquee) {
            marquee = false;
            if (deleted) return undefined;
            if (dragged) {
                // An unmodified marquee may enclose rhythmic targets for the
                // chooser. Existing marks take precedence unless a MetaTool is held.
                const firstEntryPerStaff = context === "E" && !shiftGesture && !marqueeMark;
                const target = host.selectMarkMarquee(x, y, !shiftGesture, !!marqueeMark, firstEntryPerStaff);
                if (target === "entries" && marqueeMark) {
                    host.applyMarqueeMark(marqueeMark.kind, marqueeMark.code, context === "E");
                } else if (target === "entries" && !shiftGesture) {
                    return context === "A" ? "articulation-picker" : "expression-picker";
                }
                return undefined;
            }
            if (marqueeMark) {
                host.applyMarkAt(x, y, marqueeMark.kind, marqueeMark.code);
                return undefined;
            }
            if (projectRange && host.projectRememberedScoreRange(markTypes)) return true;
            if (context === "A" && !shiftGesture && enabled("singleArticulationClick")
                && typeof host.selectUnmarkedRhythmAt === "function" && host.selectUnmarkedRhythmAt(x, y, 7)) {
                return "articulation-picker";
            }
            return host.selectMarkMarqueeClick(x, y, shiftGesture) ? true : undefined;
        }
        if (rectangle) {
            if (dragged && !deleted) host.selectElementRectangle(x, y);
            const click = !dragged && !deleted;
            rectangle = false;
            return click && typeof host.selectFilteredMeasureAt === "function"
                && host.selectFilteredMeasureAt(x, y, markTypes) ? true : undefined;
        }
        if (projectRange) {
            projectRange = false;
            return !dragged && host.projectRememberedScoreRange(markTypes) ? true : undefined;
        }
        let open = chooser && !dragged
            && (!restoreRange || host.restoreRememberedScoreRange());
        if (open && useClickedMeasure) {
            open = host.selectFilteredMeasureAt(x, y, markTypes) && host.restoreRememberedScoreRange();
        }
        useClickedMeasure = false;
        if (open && (context === "A" || !enabled("rangeMarkDoubleClick")) && typeof host.hasLiveRangeSelection === "function"
            && host.hasLiveRangeSelection()) open = host.selectCapturedRhythm();
        chooser = false;
        restoreRange = false;
        return open ? (context === "A" ? "articulation-picker" : "expression-picker") : undefined;
    }
    function acceptsModifiedPointer(host, modifier) {
        return modifier === "shift" && behavior(host, "leftRectangleSelection") && behavior(host, "filteredMarkSelection");
    }
    // Cursor artwork belongs to this extension; the host only validates and
    // rasterizes its bounded vector description at the monitor's pixel ratio.
    const additionArtwork = {
        size: 32, hotX: 16, hotY: 16,
        segments: [[16, 9, 16, 23], [9, 16, 23, 16]],
        strokes: [{color: "#f9f9f9", width: 5.8}, {color: "#292b2e", width: 4}, {color: "#ec792d", width: 2.4}]
    };
    function additionCursor(settings) {
        const flags = settings && settings.finaleBehaviors || {};
        if (context === "A") {
            if (flags.leftRectangleSelection === false || flags.filteredMarkSelection === false
                || flags.singleArticulationClick === false) return null;
            return {types: markTypes, onlyUnmarked: true, artwork: additionArtwork};
        }
        // An expression still uses a double-click; this is a target cue, not
        // a change in which event invokes the editor.
        return {types: markTypes, onlyUnmarked: false, artwork: additionArtwork};
    }
    return { key, begin, move, finish, inputReset, acceptsModifiedPointer, additionCursor };
}
exports = { create };

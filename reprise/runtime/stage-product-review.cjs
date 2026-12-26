// SPDX-License-Identifier: GPL-3.0-only
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const crypto = require("node:crypto");
const {composePlan} = require("./compose-product-manifest.cjs");

// This is the packaged runtime inventory. It deliberately excludes test and
// reference sources, reader prototypes, alternate MIDI policies and images.
const runtimeFiles = Object.freeze({
    "shared-ui": ["ActionButton.qml", "CheckToggle.qml", "PreferenceTable.qml", "ChoiceAssignmentDialog.qml", "PaletteTile.qml", "MetaToolBadge.qml", "PaletteOrder.js", "PaletteReorderDrag.qml", "PalettePreviewShift.qml", "MeasureMetaPolicy.js"],
    "product-info": ["About.qml", "ProductPreferences.qml", "IntegratedPreferences.qml", "score-display-colors.js", "normal-mode.js", "normal-mode.png",
        "finale-pointer.js", "finale-pointer-policy.js", "score-shortcuts.js", "selected-tab-edit.js", "PassageCopy.qml", "finale-beam-policy.js", "backward-tie.js", "tie-direction.js",
        "sticky-articulation-policy.js", "sticky-articulation-routing.js", "StickyArticulationPicker.qml"],
    "clef-picker": ["arm.js", "measure-gesture.js", "choose.js", "Picker.qml", "NativeCellProperties.qml"],
    "meter-picker": ["arm.js", "measure-gesture.js", "choose.js", "Picker.qml"],
    "key-picker": ["arm.js", "measure-gesture.js", "choose.js", "selection-unavailable.js", "Picker.qml"],
    "speed-entry": ["alphakey-policy.js", "computer-keyboard-toggle.js", "computer-keyboard.js",
        "ToolbarPreferences.qml", "transient-entry-policy.js", "measure-navigation.js", "duration-reflow.js", "DurationReflow.qml", "InsertRhythm.qml"],
    "smart-slur": ["catalog.js", "Catalog.qml", "InlineCatalog.qml", "ShapePreview.qml", "exit.js", "gesture.js", "toolbar.js"],
    metatools: ["actions.js", "articulations.js", "ArticulationsPicker.qml", "Assignments.qml", "MeasureAssignments.qml", "Audition.qml", "expressions.js",
        "ExpressionsPicker.qml", "gesture.js", "policy.js", "PreferencesSection.qml", "play-from-point.js", "scrub-audition.js", "strings.js"],
    "volta-picker": ["arm.js", "gesture.js", "catalog.js", "choose.js", "Picker.qml", "CustomEnding.qml", "quick-actions.js",
        "quick-simple.js", "quick-pair.js", "quick-start.js", "quick-end.js", "quick-end-start.js", "quick-custom.js"],
    "mark-copy": ["articulations.js", "dynamics.js", "both.js", "gesture.js", "range.js", "Range.qml", "point.js", "range-at-point.js"]
});

function readCanonicalAsset(root, relative) {
    assert.match(relative, /^[a-zA-Z0-9][a-zA-Z0-9_-]*\/[a-zA-Z0-9][a-zA-Z0-9_.-]*\.(?:js|qml|json|png)$/);
    const file = path.join(root, ...relative.split("/"));
    assert.equal(fs.realpathSync(file), file, "Asset cannot be redirected");
    const stat = fs.statSync(file);
    assert.ok(stat.isFile() && stat.size > 0 && stat.size <= 1024 * 1024, "Expected a bounded runtime asset");
    return fs.readFileSync(file);
}

function addReaderPilot(source, manifest, files) {
    const reader = JSON.parse(readCanonicalAsset(source, "finale-reader-pilot/manifest.json"));
    assert.deepEqual(Object.keys(reader.contributes), ["reprise.reader.v1"]);
    const formats = reader.contributes["reprise.reader.v1"];
    assert.ok(Array.isArray(formats) && formats.length === 1);
    const format = formats[0];
    assert.deepEqual(Object.keys(format).sort(), ["helper", "labels", "preference", "suffixes"]);
    assert.deepEqual(Object.keys(format.preference).sort(), ["defaultEnabled", "key"]);
    assert.match(format.preference.key, /^[a-z][A-Za-z0-9]{0,62}$/);
    assert.equal(typeof format.preference.defaultEnabled, "boolean");
    assert.equal(format.helper, "reprise-finale-reader.exe");
    assert.deepEqual(format.suffixes, ["musx"]);
    assert.deepEqual(Object.keys(format.labels).sort(), ["en", "it"]);
    for (const label of Object.values(format.labels)) {
        assert.match(label, /^[\p{L}\p{N} ()-]{1,60}$/u, "Invalid localized reader label");
    }
    manifest.contributes["reprise.reader.v1"] = formats;
    const noticesRoot = path.join(source, "finale-reader-pilot", "notices");
    assert.equal(fs.realpathSync(noticesRoot), noticesRoot);
    for (const name of ["musxdom-LICENSE", "pugixml-LICENSE.md", "score_encoder-LICENSE.txt", "zlib-LICENSE"]) {
        const file = path.join(noticesRoot, name);
        assert.equal(fs.realpathSync(file), file);
        const info = fs.statSync(file);
        assert.ok(info.isFile() && info.size > 0 && info.size < 64 * 1024);
        files.set("notices/" + name, fs.readFileSync(file));
    }
}

function stageProduct(sourceModules, stagingParent, {namedPresets = false, releaseArtwork = false, heldMidi = false, readerPilot = false} = {}) {
    const source = fs.realpathSync(sourceModules);
    const output = fs.realpathSync(stagingParent);
    assert.ok(fs.statSync(output).isDirectory());
    const plan = composePlan(source);
    if (!heldMidi) plan.manifest.actions = plan.manifest.actions.filter(action => action.code !== "speed-entry-held-midi-review");
    // Inspect only, never install or activate before the native bridge understands
    // nested asset namespaces and independently scoped legacy preferences.
    const dest = path.join(output, "reprise-unified-review");
    assert.ok(!fs.existsSync(dest), "Review bundle already exists");
    const files = new Map();
    for (const [module, names] of Object.entries(runtimeFiles)) {
        for (const name of names) {
            const relative = module + "/" + name;
            files.set(relative, readCanonicalAsset(source, relative));
        }
    }
    for (const [file, bytes] of files) {
        if (!/\.(?:js|qml)$/.test(file)) continue;
        const text = bytes.toString("utf8");
        const folder = path.posix.dirname(file);
        // Package scripts may require a sibling; QML may use sibling JavaScript imports.
        for (const match of text.matchAll(/\brequire\(\s*["']\.\/([a-zA-Z0-9_.-]+\.js)["']\s*\)|^\s*import\s+["']([a-zA-Z0-9_.-]+\.js)["']\s+as\s+/gm)) {
            const asset = folder + "/" + (match[1] ?? match[2]);
            assert.ok(files.has(asset), "Unpackaged dependency: " + asset + " required by " + file);
        }
    }
    for (const action of plan.manifest.actions) {
        assert.ok(files.has(action.path), "Unpackaged action: " + action.path);
    }
    for (const icon of plan.manifest.contributes.toolbarIcons) {
        if (!files.has(icon.asset)) files.set(icon.asset, readCanonicalAsset(source, icon.asset));
    }
    for (const section of plan.settingsSections) {
        assert.ok(files.has(section.component), "Unpackaged settings section: " + section.component);
    }
    assert.ok(files.has(plan.preferencesUi.component), "Unpackaged combined settings");
    files.set("palette-visibility.json", readCanonicalAsset(source, "product-info/palette-visibility.json"));
    for (const preset of plan.shortcutPresets) {
        assert.ok(!files.has(preset.destination), "Duplicate runtime asset");
        files.set(preset.destination, readCanonicalAsset(source, preset.source));
    }
    if (namedPresets) {
        plan.manifest.shortcutPresets = plan.shortcutPresets.map(
            ({id, title, destination, initialDefault}) => ({id, title, asset: destination,
                ...(initialDefault ? {initialDefault: true} : {})}));
    }
    if (releaseArtwork) {
        const cover = readCanonicalAsset(source, plan.thumbnail);
        assert.ok(cover.length >= 24 && cover.subarray(0, 8).toString("hex") === "89504e470d0a1a0a"
            && cover.readUInt32BE(16) === 1024 && cover.readUInt32BE(20) === 576, "Expected the approved 16:9 PNG");
        files.set(plan.thumbnail, cover);
        plan.manifest.thumbnail = plan.thumbnail;
    }
    if (namedPresets && plan.profilePointer) {
        assert.ok(files.has(plan.profilePointer.script), "Unpackaged profile pointer script");
        plan.manifest.contributes["reprise.profile-pointer.v1"] = [plan.profilePointer];
    }
    if (readerPilot) addReaderPilot(source, plan.manifest, files);
    // The audited extension loader inherits these properties from the bundle.
    // Avoid repeating them per action without changing defaults or trust limits.
    plan.manifest.ui_context = "ProjectOpened";
    plan.manifest.modal = false;
    for (const action of plan.manifest.actions) {
        for (const key of ["type", "ui_context", "modal"]) {
            if (action[key] === plan.manifest[key]) delete action[key];
        }
    }
    // Keep the installed manifest within the native reader trust budget.
    // The source manifests remain formatted for maintenance.
    const manifestBytes = Buffer.from(JSON.stringify(plan.manifest) + "\n");
    if (readerPilot) assert.ok(manifestBytes.length <= 16384, "Reader manifest exceeds the native trust budget");
    files.set("manifest.json", manifestBytes);
    const hashes = {};
    for (const [relative, bytes] of files)
        hashes[relative] = crypto.createHash("sha256").update(bytes).digest("hex");
    const temp = fs.mkdtempSync(path.join(output, "reprise-unified-stage-"));
    const bundle = path.join(temp, "bundle");
    fs.mkdirSync(bundle);
    for (const [relative, bytes] of files) {
        const file = path.join(bundle, ...relative.split("/"));
        fs.mkdirSync(path.dirname(file), {recursive: true});
        fs.writeFileSync(file, bytes, {flag: "wx"});
    }
    fs.writeFileSync(path.join(temp, "review.json"), JSON.stringify({
        readiness: "source-review-only", requiresNativeScopedAssets: true,
        requiresNativeScopedPreferences: true, requiresNamedPresetRegistry: namedPresets,
        preferencesUi: plan.preferencesUi, shortcutPresets: plan.shortcutPresets, optionalReaderPilot: readerPilot, hashes
    }, null, 2) + "\n", {flag:"wx"});
    fs.renameSync(temp, dest);
    return dest;
}

if (require.main === module) {
    const options = process.argv.slice(3);
    const valid = new Set(["--named-presets", "--release-artwork", "--held-midi", "--reader-pilot"]);
    assert.ok(process.argv.length >= 3 && new Set(options).size === options.length && options.every(option => valid.has(option)),
        "Usage: node stage-product-review.cjs <existing staging directory> [--named-presets] [--release-artwork] [--held-midi] [--reader-pilot]");
    process.stdout.write(stageProduct(path.join(__dirname, "modules"), process.argv[2],
        {namedPresets: options.includes("--named-presets"), releaseArtwork: options.includes("--release-artwork"),
         heldMidi: options.includes("--held-midi"), readerPilot: options.includes("--reader-pilot")}) + "\n");
}
module.exports = {stageProduct};

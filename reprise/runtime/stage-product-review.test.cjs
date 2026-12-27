// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const crypto = require("node:crypto");
const test = require("node:test");
const {stageProduct} = require("./stage-product-review.cjs");
const source = path.join(__dirname, "modules");

function fixture(t) {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), "reprise-bundle-review-"));
    t.after(() => {
        const resolved = fs.realpathSync(root);
        assert.equal(path.dirname(resolved), fs.realpathSync(os.tmpdir()));
        assert.match(path.basename(resolved), /^reprise-bundle-review-[a-zA-Z0-9]+$/);
        fs.rmSync(resolved, {recursive:true, force:true});
    });
    return root;
}

test("materializes one isolated plugin bundle, preserving module layout and exact runtime bytes", t => {
    const result = stageProduct(source, fixture(t));
    const bundle = path.join(result, "bundle");
    const review = JSON.parse(fs.readFileSync(path.join(result, "review.json")));
    const manifest = JSON.parse(fs.readFileSync(path.join(bundle, "manifest.json")));
    assert.equal(manifest.uri, "extension://reprise/product");
    assert.equal(review.readiness, "source-review-only");
    assert.equal(review.requiresNativeScopedAssets, true);
    assert.equal(manifest.actions.some(a => a.code === "speed-entry-toggle" || a.code === "speed-entry-toolbar-preferences"), false);
    assert.ok(manifest.actions.some(a => a.code === "speed-entry-computer-keyboard-toolbar"));
    assert.ok(fs.existsSync(path.join(bundle, "speed-entry/measure-navigation.js")));
    assert.ok(fs.existsSync(path.join(bundle, "palette-visibility.json")));
    for (const action of manifest.actions) assert.ok(fs.statSync(path.join(bundle, action.path)).isFile());
    for (const [relative, expected] of Object.entries(review.hashes)) {
        const actual = crypto.createHash("sha256").update(fs.readFileSync(path.join(bundle, relative))).digest("hex");
        assert.equal(actual, expected);
    }
    for (const unwanted of ["metatools/manifest.json", "speed-entry/session.js", "speed-entry/keyboard.js", "speed-entry/toggle.js", "finale-reader",
        "product-info/Thumbnail.png", "review.json", "smart-slur/tests"]) {
        assert.equal(fs.existsSync(path.join(bundle, unwanted)), false);
    }
    assert.equal(manifest.shortcutPresets, undefined, "Unwired preset must not be selectable");
    assert.equal(manifest.contributes["reprise.profile-pointer.v1"], undefined);
    assert.equal(manifest.actions.some(a => a.code === "speed-entry-held-midi-review"), false);
    assert.equal(manifest.preferences, undefined, "Unwired preferences must not be advertised");
    assert.ok(fs.existsSync(path.join(bundle, "finale27-1.3.json")));
});

test("puts the approved cover in a final staging bundle only", t => {
    const result = stageProduct(source, fixture(t), {namedPresets:true, releaseArtwork:true, heldMidi:true});
    const bundle = path.join(result, "bundle");
    const manifest = JSON.parse(fs.readFileSync(path.join(bundle, "manifest.json")));
    assert.equal(manifest.thumbnail, "product-info/Thumbnail.png");
    assert.equal(manifest.type, "macros");
    assert.deepEqual(manifest.contributes.initialActivation, [{enabled: true}]);
    assert.equal(manifest.ui_context, "ProjectOpened");
    assert.equal(manifest.modal, false);
    const selection = manifest.actions.find(a => a.code === "metatools-select-articulation-tool");
    assert.equal(selection.type, undefined);
    assert.equal(selection.ui_context, undefined);
    assert.equal(selection.show_on_appmenu, false);
    const info = manifest.actions.find(a => a.code === "about");
    assert.equal(info.type, "form");
    assert.equal(info.ui_context, "Any");
    assert.equal(info.modal, true);
    assert.deepEqual(fs.readFileSync(path.join(bundle, manifest.thumbnail)), fs.readFileSync(path.join(source, manifest.thumbnail)));
    assert.equal(manifest.shortcutPresets[0].initialDefault, true);
    assert.deepEqual(manifest.contributes["reprise.profile-pointer.v1"], [
        {profile:"finale27", script:"product-info/finale-pointer.js", modifiers:"score",
            cancelShortcut:"Ctrl+Shift+A", cancelAction:"normal-mode"}
    ]);
    assert.ok(manifest.actions.some(a => a.code === "speed-entry-held-midi-review"));
});

test("refuses replacement and fails before writing when a declared asset is missing", t => {
    const root = fixture(t);
    const out = path.join(root, "qa");
    fs.mkdirSync(out);
    stageProduct(source, out);
    assert.throws(() => stageProduct(source, out), /already exists/);
    const broken = path.join(root, "broken");
    const empty = path.join(root, "empty");
    fs.cpSync(source, broken, {recursive: true});
    fs.mkdirSync(empty);
    fs.unlinkSync(path.join(broken, "metatools", "strings.js"));
    assert.throws(() => stageProduct(broken, empty), /ENOENT/);
    assert.deepEqual(fs.readdirSync(empty), []);
});


test("ships reader metadata and pinned notices only on explicit private staging", t => {
    const ordinary = stageProduct(source, fixture(t));
    const optIn = stageProduct(source, fixture(t), {namedPresets:true, heldMidi:true, readerPilot:true});
    const manifest = JSON.parse(fs.readFileSync(path.join(optIn, "bundle/manifest.json")));
    const defaultManifest = JSON.parse(fs.readFileSync(path.join(ordinary, "bundle/manifest.json")));
    assert.ok(fs.statSync(path.join(optIn, "bundle/manifest.json")).size <= 16384);
    assert.ok(fs.statSync(path.join(optIn, "bundle/volta-picker/CustomEnding.qml")).isFile());
    assert.ok(fs.statSync(path.join(optIn, "bundle/volta-picker/catalog.js")).isFile());
    assert.ok(fs.statSync(path.join(optIn, "bundle/shared-ui/MetaToolBadge.qml")).isFile());
    const review = JSON.parse(fs.readFileSync(path.join(optIn, "review.json")));
    assert.equal(defaultManifest.contributes["reprise.reader.v1"], undefined);
    assert.equal(fs.existsSync(path.join(ordinary, "bundle/notices")), false);
    assert.equal(manifest.uri, "extension://reprise/product");
    assert.deepEqual(manifest.contributes["reprise.reader.v1"][0].suffixes, ["musx"]);
    assert.deepEqual(manifest.contributes["reprise.reader.v1"][0].labels,
                     {en:"Finale scores", it:"Partiture Finale"});
    assert.deepEqual(manifest.contributes["reprise.reader.v1"][0].preference,
                     {key:"finaleImportEnabled", defaultEnabled:true});
    assert.equal(review.optionalReaderPilot, true);
    for (const name of ["musxdom-LICENSE", "pugixml-LICENSE.md", "score_encoder-LICENSE.txt", "zlib-LICENSE"]) {
        const input = fs.readFileSync(path.join(source, "finale-reader-pilot/notices", name));
        const installed = fs.readFileSync(path.join(optIn, "bundle/notices", name));
        assert.deepEqual(installed, input);
    }
    assert.equal(fs.existsSync(path.join(optIn, "bundle/reprise-finale-reader.exe")), false,
                 "Only the native configure step accepts the exact separately built helper");
    assert.equal(fs.existsSync(path.join(optIn, "bundle/finale-reader-pilot/manifest.json")), false);
});

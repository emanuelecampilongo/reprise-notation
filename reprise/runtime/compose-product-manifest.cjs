// SPDX-License-Identifier: GPL-3.0-only
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");

const product = "product-info";
// Order is intentional: it is also the order in which toolbar actions are declared.
// The Finale reader stays out until fidelity and redistribution are cleared.
const modules = Object.freeze([
    "clef-picker", "meter-picker", "key-picker", "speed-entry", "smart-slur",
    "metatools", "volta-picker", "mark-copy"
]);
// The consolidated user menu keeps normal tools, not pilot commands or a
// second configuration entry that is already covered by the shared panel.
const retiredPilotActions = new Set(["speed-entry/toggle", "speed-entry/toolbar-preferences"]);
const simpleName = /^[a-zA-Z0-9][a-zA-Z0-9_-]*$/;
const presetId = /^[a-z0-9][a-z0-9-]{0,31}$/;
const presetFile = /^[a-zA-Z0-9][a-zA-Z0-9_.-]*\.json$/;
const assetName = /^[a-zA-Z0-9][a-zA-Z0-9_.-]*\.(js|qml)$/;

function readManifest(root, folder) {
    const dir = path.join(root, folder);
    const canonical = fs.realpathSync(dir);
    assert.equal(canonical, dir, "Module directory cannot be redirected");
    const filename = path.join(dir, "manifest.json");
    assert.equal(fs.realpathSync(filename), filename, "Manifest cannot be redirected");
    const manifest = JSON.parse(fs.readFileSync(filename, "utf8"));
    assert.equal(manifest.apiversion, 2, "All modules must use extension API 2");
    assert.equal(manifest.uri, "extension://reprise/" + (folder === product ? "product" : folder));
    assert.ok(["form", "macros"].includes(manifest.type));
    assert.ok(Array.isArray(manifest.actions) && manifest.actions.length);
    assert.ok(!manifest.contributes || (folder === product && Object.keys(manifest.contributes).every(
        key => ["initialActivation", "toolbarIcons", "toolbarLabels", "toolbarLayout", "toolbarDividers", "measureContextMenu", "measureContextPolicy", "toolEscape", "pointerOnNoteInput", "noteInputMarkTarget", "toolbarVisibility", "leftRectangleSelection", "rightRectangleSelection"].includes(key))),
        "Product contributions need a separate explicit review");
    return manifest;
}

function assetPath(root, folder, name) {
    assert.match(name, assetName, "Expected a local QML or JS basename");
    const filename = path.join(root, folder, name);
    assert.equal(fs.realpathSync(filename), filename, "Module entry point cannot be redirected");
    assert.ok(fs.statSync(filename).isFile());
    return folder + "/" + name;
}

function planShortcutPresets(root, identity) {
    if (!Object.hasOwn(identity, "shortcutPresets")) return [];
    assert.ok(Array.isArray(identity.shortcutPresets) && identity.shortcutPresets.length > 0
        && identity.shortcutPresets.length <= 4, "Expected at most four shortcut presets");
    const dir = path.join(root, "finale-shortcuts");
    assert.equal(fs.realpathSync(dir), dir, "Preset directory cannot be redirected");
    const ids = new Set();
    let initialDefaults = 0;
    return identity.shortcutPresets.map(offer => {
        const keys = Object.keys(offer).sort();
        if (Object.hasOwn(offer, "initialDefault")) {
            assert.deepEqual(keys, ["asset", "id", "initialDefault", "title"]);
            assert.equal(offer.initialDefault, true, "Invalid initial preset flag");
            assert.ok(++initialDefaults === 1, "Only one initial shortcut preset is allowed");
        } else {
            assert.deepEqual(keys, ["asset", "id", "title"]);
        }
        assert.match(offer.id, presetId);
        assert.ok(!ids.has(offer.id), "Duplicate shortcut preset ID");
        ids.add(offer.id);
        assert.ok(typeof offer.title === "string" && offer.title === offer.title.trim() && offer.title.length
            && offer.title.length <= 80 && !/[<>\p{Cc}\p{Cf}]/u.test(offer.title), "Invalid shortcut preset label");
        assert.match(offer.asset, presetFile, "Expected a local preset JSON basename");
        const filename = path.join(dir, offer.asset);
        assert.equal(fs.realpathSync(filename), filename, "Preset asset cannot be redirected");
        const stat = fs.statSync(filename);
        assert.ok(stat.isFile() && stat.size > 0 && stat.size <= 32 * 1024, "Invalid preset asset size");
        return { ...offer, source: "finale-shortcuts/" + offer.asset, destination: offer.asset };
    });
}

function toolbarDividers(rows = [], codes) {
    assert.ok(Array.isArray(rows) && rows.length <= 16, "Invalid toolbar dividers");
    const seen = new Set();
    return rows.map(row => {
        assert.ok(row && Object.keys(row).length === 1 && codes.indexOf(row.before) > 0,
            "Divider must precede a known non-leading toolbar action");
        assert.ok(!seen.has(row.before), "Duplicate toolbar divider");
        seen.add(row.before);
        return {before: row.before};
    });
}

function composePlan(sourceModules) {
    const root = fs.realpathSync(sourceModules);
    const identity = readManifest(root, product);
    assert.deepEqual(identity.actions.map(a => a.code), ["normal-mode", "about"],
        "The product must start with Selection Mode before its Info action");
    const output = {
        uri: identity.uri, type: "macros", title: identity.title,
        apiversion: 2, actions: []
    };
    // A category identical to the bundle title creates a duplicate menu level.
    if (identity.category && identity.category !== identity.title) output.category = identity.category;
    const seen = new Set();
    const settingsSections = [];
    for (const folder of [product, ...modules]) {
        const manifest = folder === product ? identity : readManifest(root, folder);
        assert.ok(folder === product || !Object.hasOwn(manifest, "shortcutPresets"),
            "Individual pilot modules cannot supply shortcut presets to the product");
        if (manifest.preferences) {
            assert.equal(typeof manifest.preferences.title, "string");
            settingsSections.push({
                module: folder,
                ...manifest.preferences,
                component: assetPath(root, folder, manifest.preferences.component)
            });
        }
        for (const action of manifest.actions) {
            assert.match(action.code, simpleName);
            if (retiredPilotActions.has(folder + "/" + action.code)) continue;
            const code = folder === product ? action.code : folder + "-" + action.code;
            assert.ok(!seen.has(code), "Duplicate consolidated action code: " + code);
            seen.add(code);
            output.actions.push({
                ...action,
                show_on_appmenu: code === "about",
                title: ({
                    "about": "Reprise Notation Plugin: Info",
                    "metatools-articulations": "Articulations",
                    "metatools-articulation-picker": "Choose articulation",
                    "metatools-expressions": "Expressions",
                    "metatools-expression-picker": "Choose expression"
                })[code] ?? action.title,
                code,
                path: assetPath(root, folder, action.path),
                type: action.type ?? manifest.type,
                ui_context: action.ui_context ?? manifest.ui_context ?? "ProjectOpened",
                modal: action.modal ?? manifest.modal ?? false
            });
        }
    }
    // A package must supply a real single preferences component, preserve module
    // state, and pass the runtime trust tests before installing this manifest.
    const toolbarIcons = identity.contributes?.toolbarIcons;
    const toolbarCodes = output.actions.filter(action => action.show_on_toolbar).map(action => action.code);
    assert.deepEqual(toolbarIcons?.map(icon => icon.code), toolbarCodes, "One authored icon per toolbar action");
    const icons = toolbarIcons.map(icon => {
        assert.deepEqual(Object.keys(icon).sort(), ["asset", "code"]);
        assert.ok(toolbarCodes.includes(icon.code));
        assert.match(icon.asset, /^[A-Za-z0-9][A-Za-z0-9_.-]*\.png$/);
        const dir = path.join(root, product);
        const file = path.join(dir, icon.asset);
        assert.equal(fs.realpathSync(file), file, "Toolbar icon cannot be redirected");
        const data = fs.readFileSync(file);
        assert.ok(data.length >= 24 && data.length <= 64 * 1024 && data.subarray(0,8).toString("hex") === "89504e470d0a1a0a");
        assert.ok(data.readUInt32BE(16) > 0 && data.readUInt32BE(16) <= 96
            && data.readUInt32BE(20) > 0 && data.readUInt32BE(20) <= 96, "Toolbar icon is too large");
        return {code: icon.code, asset: product + "/" + icon.asset};
    });
    assert.ok(toolbarCodes.includes("normal-mode"), "Missing Selection toolbar action");
    const toolbarLabels = identity.contributes?.toolbarLabels;
    assert.ok(Array.isArray(toolbarLabels) && toolbarLabels.length === toolbarCodes.length,
        "Expected an Italian title for every product toolbar action");
    const localized = new Map();
    for (const label of toolbarLabels) {
        assert.ok(label && typeof label === "object", "Expected a toolbar title record");
        assert.deepEqual(Object.keys(label).sort(), ["code", "locale", "text"], "Unexpected toolbar title fields");
        assert.ok(toolbarCodes.includes(label.code), "Localized title must target a product toolbar action");
        assert.equal(label.locale, "it", "Product toolbar titles currently support only Italian overrides");
        assert.ok(typeof label.text === "string" && label.text === label.text.trim() && label.text.length > 0
            && label.text.length <= 48 && !/[<>\p{Cc}\p{Cf}]/u.test(label.text), "Invalid localized toolbar title");
        assert.ok(!localized.has(label.code), "Duplicate localized toolbar title");
        localized.set(label.code, {code: label.code, locale: label.locale, text: label.text});
    }
    const toolbarLayout = identity.contributes?.toolbarLayout;
    assert.deepEqual(toolbarLayout, [{style: "stacked", density: "compact"}],
        "Expected the product's compact stacked-toolbar request");
    const measureMenu = identity.contributes?.measureContextMenu ?? [];
    assert.ok(Array.isArray(measureMenu) && measureMenu.length <= 8, "Invalid measure context menu");
    assert.equal(new Set(measureMenu.map(item => item.code)).size, measureMenu.length, "Duplicate measure action");
    const contextPolicy = identity.contributes?.measureContextPolicy ?? [];
    assert.ok(Array.isArray(contextPolicy) && contextPolicy.length === (measureMenu.length ? 1 : 0), "Invalid measure context policy");
    const plainContextText = value => typeof value === "string" && value.trim() === value && value.length > 0
        && value.length <= 80 && !/[<>\p{Cc}\p{Cf}]/u.test(value);
    function templates(row, fields, schema) {
        const locales = Object.keys(row).filter(key => key.includes(":")).map(key => key.split(":")[1]);
        const tags = [...new Set(locales)];
        assert.ok(tags.includes("default") && tags.length <= 8 && tags.every(tag => /^(?:default|[a-z]{2,3}(?:-[a-z0-9]{2,8}){0,3})$/u.test(tag)),
            "Invalid measure menu language tag");
        const keys = [...fields, ...tags.flatMap(tag => Object.keys(schema).map(field => field + ":" + tag))];
        assert.deepEqual(Object.keys(row).sort(), keys.sort(), "Invalid measure menu fields");
        for (const tag of tags) {
            for (const [field, expected] of Object.entries(schema)) {
                const text = row[field + ":" + tag];
                assert.ok(plainContextText(text), "Invalid measure menu text");
                const actual = [...text.matchAll(/\{([a-z]+)\}/gu)].map(match => match[1]).sort();
                assert.deepEqual(actual, expected, "Invalid measure context template");
                assert.ok(!/[{}]/u.test(text.replace(/\{[a-z]+\}/gu, "")), "Invalid measure context template");
            }
        }
    }
    const menuTool = contextPolicy.map(row => {
        templates(row, ["defaultVisible", "replaceDefault", "setting", "whenTool"],
            {single: ["first"], span: ["first", "last"]});
        assert.match(row.whenTool, /^[a-z][a-z0-9-]*\/[a-z][a-zA-Z0-9-]*\.js$/u, "Invalid active tool path");
        const [owner, script] = row.whenTool.split("/");
        assetPath(root, owner, script);
        assert.ok(output.actions.some(action => action.code === row.setting && !action.show_on_toolbar && !action.show_on_appmenu),
            "Measure menu preferences must identify an existing hidden action");
        for (const key of ["defaultVisible", "replaceDefault"]) assert.equal(typeof row[key], "boolean");
        return row;
    });
    function validateTransition(rows, valid, error) {
        assert.ok(Array.isArray(rows) && rows.length === 1, error);
        const [row] = rows;
        assert.ok(row && valid.includes(row.behavior)
            && (Object.keys(row).length === 1 || (Object.keys(row).length === 2
                && typeof row.setting === "string" && /^[A-Za-z][A-Za-z0-9]{0,47}(\.[A-Za-z][A-Za-z0-9]{0,47})?$/u.test(row.setting)
                && row.setting.trim() === row.setting)), error);
    }
    const toolEscape = identity.contributes?.toolEscape ?? [];
    if (toolEscape.length) validateTransition(toolEscape, ["release-and-clear"], "Invalid escape transition");
    const pointerOnNoteInput = identity.contributes?.pointerOnNoteInput;
    if (pointerOnNoteInput !== undefined) {
        validateTransition(pointerOnNoteInput, ["release", "exclusive"], "Invalid pointer note-input transition");
    }
    const noteInputMarkTarget = identity.contributes?.noteInputMarkTarget;
    if (noteInputMarkTarget !== undefined) {
        validateTransition(noteInputMarkTarget, ["previous", "next"], "Invalid note-input mark target declaration");
    }
    const toolbarVisibility = identity.contributes?.toolbarVisibility;
    if (toolbarVisibility !== undefined) {
        assert.ok(Array.isArray(toolbarVisibility) && toolbarVisibility.length === 1, "Invalid toolbar visibility declaration");
        const [row] = toolbarVisibility;
        assert.ok(row && typeof row === "object", "Invalid toolbar visibility declaration");
        assert.deepEqual(Object.keys(row).sort(), ["actionOverridesKey", "hideAllKey", "moduleHiddenActionsKey"],
            "Invalid toolbar visibility fields");
        const keys = Object.values(row);
        assert.ok(new Set(keys).size === 3 && keys.every(key => typeof key === "string" && key.trim() === key && /^[A-Za-z][A-Za-z0-9]{0,47}$/u.test(key)),
            "Invalid toolbar visibility key");
    }
    const rectanglePolicies = {};
    for (const name of ["leftRectangleSelection", "rightRectangleSelection"]) {
        const rows = identity.contributes?.[name];
        if (rows !== undefined) {
            validateTransition(rows, ["rectangle"], "Invalid rectangle selection declaration");
            rectanglePolicies[name] = rows;
        }
    }
    const initialActivation = identity.contributes?.initialActivation;
    assert.deepEqual(initialActivation, [{enabled: true}], "Invalid initial activation declaration");
    output.contributes = {
        initialActivation,
        ...rectanglePolicies,
        toolEscape,
        scoreDisplayColors: require("./modules/product-info/score-display-colors.js").rules(),
        scoreDisplayColorsDefault: [{enabled: require("./modules/product-info/score-display-colors.js").defaultEnabled}],
        ...(toolbarVisibility === undefined ? {} : {toolbarVisibility}),
        ...(pointerOnNoteInput === undefined ? {} : {pointerOnNoteInput}),
        ...(noteInputMarkTarget === undefined ? {} : {noteInputMarkTarget}),
        toolbarIcons: icons,
        toolbarLabels: toolbarCodes.map(code => localized.get(code)),
        toolbarLayout,
        toolbarDividers: toolbarDividers(identity.contributes?.toolbarDividers, toolbarCodes),
        measureContextPolicy: menuTool,
        measureContextMenu: measureMenu.map(row => {
            templates(row, ["code", "requiresNext", "separatorBefore"],
                row.requiresNext ? {title: [], "with-next": ["next"]} : {title: []});
            assert.ok(output.actions.some(action => action.code === row.code && action.type === "macros"
                && !action.show_on_toolbar && !action.show_on_appmenu), "Measure menu must target an existing contextual macro");
            assert.ok(row.code.startsWith(menuTool[0].whenTool.split("/")[0] + "-"),
                "Measure action and active tool must belong to the same module");
            assert.equal(typeof row.requiresNext, "boolean");
            assert.equal(typeof row.separatorBefore, "boolean");
            return row;
        }),
        pointerDispatch: [
            ...["clef-picker", "meter-picker", "key-picker"].map(module => [module, "measure-gesture.js", "edit-selection"]),
            ["key-picker", "measure-gesture.js", "selection-unavailable"],
            ["metatools", "articulations.js", "articulation-picker"],
            ["metatools", "expressions.js", "expression-picker"],
            ["volta-picker", "gesture.js", "edit-selection"]
        ].map(([module, source, target]) => {
            const code = module + "-" + target;
            assert.ok(output.actions.some(action => action.code === code && action.type === "macros" && !action.show_on_toolbar));
            return {code, source: assetPath(root, module, source)};
        }).concat([
            "clef-picker-edit-selection", "key-picker-edit-selection", "meter-picker-edit-selection",
            "metatools-articulation-picker", "metatools-expression-picker",
            "metatools-select-articulation-tool", "metatools-select-expression-tool", "smart-slur-select-tool"
        ].map(code => {
            assert.ok(output.actions.some(action => action.code === code && action.type === "macros"
                && action.ui_context === "ProjectOpened" && !action.show_on_toolbar && !action.show_on_appmenu));
            return {code, source: assetPath(root, product, "finale-pointer.js")};
        })),
        toolbarState: [
            {code: "normal-mode", when: "selection-mode"},
            ...[
                ["clef-picker-choose", "clef-picker", "measure-gesture.js"],
                ["meter-picker-choose", "meter-picker", "measure-gesture.js"],
                ["key-picker-choose", "key-picker", "measure-gesture.js"],
                ["speed-entry-computer-keyboard-toolbar", "speed-entry", "computer-keyboard.js"],
                ["smart-slur-toggle", "smart-slur", "gesture.js"],
                ["volta-picker-choose", "volta-picker", "gesture.js"],
                ["metatools-articulations", "metatools", "articulations.js"],
                ["metatools-expressions", "metatools", "expressions.js"]
            ].map(([code, module, asset]) => {
                assert.ok(toolbarCodes.includes(code));
                return {code, when: "tool-active", script: assetPath(root, module, asset)};
            })
        ]
    };
    const preferencesUi = {
        component: assetPath(root, product, "ProductPreferences.qml"),
        storageBindings: {
            metatoolsStorage: "extension://reprise/metatools",
            speedEntryStorage: "extension://reprise/speed-entry",
            productStorage: "extension://reprise/product"
        }
    };
    const thumbnail = identity.thumbnail;
    assert.equal(thumbnail, "Thumbnail.png", "Expected the approved product cover basename");
    const shortcutPresets = planShortcutPresets(root, identity);
    // Keep this inert until the native register supports a named bundle provider.
    const pointer = identity.profilePointer;
    let profilePointer;
    if (pointer) {
        const transition = Object.hasOwn(pointer, "cancelShortcut") || Object.hasOwn(pointer, "cancelAction");
        assert.deepEqual(Object.keys(pointer).sort(), transition
            ? ["cancelAction", "cancelShortcut", "modifiers", "module", "profile", "script"]
            : ["modifiers", "module", "profile", "script"]);
        if (transition) {
            assert.ok(typeof pointer.cancelShortcut === "string" && pointer.cancelShortcut.length <= 64
                && pointer.cancelShortcut.length > 0 && !/[,\p{Cc}]/u.test(pointer.cancelShortcut),
                "Expected one printable scoped cancel shortcut");
            assert.ok(identity.actions.some(a => a.code === pointer.cancelAction && a.type === "macros" && a.modal === false),
                "Scoped cancel must target a non-modal product macro");
        }
        assert.ok(shortcutPresets.some(preset => preset.id === pointer.profile), "Unknown pointer shortcut profile");
        assert.ok([product, ...modules].includes(pointer.module) && pointer.modifiers === "score", "Unsupported pointer source");
        profilePointer = {profile:pointer.profile, script:assetPath(root, pointer.module, pointer.script), modifiers:pointer.modifiers};
        if (transition) {
            profilePointer.cancelShortcut = pointer.cancelShortcut;
            profilePointer.cancelAction = pointer.cancelAction;
        }
    }
    return {manifest: output, settingsSections, preferencesUi, shortcutPresets, profilePointer, thumbnail: product + "/" + thumbnail};
}

if (require.main === module) {
    process.stdout.write(JSON.stringify(composePlan(path.join(__dirname, "modules")), null, 2) + "\n");
}

module.exports = { composePlan };

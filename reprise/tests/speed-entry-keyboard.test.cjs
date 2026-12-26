// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const dir = path.join(__dirname, "../runtime/modules/speed-entry");
const sandbox = { exports: {} };
vm.runInNewContext(fs.readFileSync(path.join(dir, "keyboard.js"), "utf8"), sandbox);
const call = sandbox.exports.rhythmKey;
const token = "01234567-89ab-4cde-8f00-123456789abc";
function key(k, { phase = "press", plain = true, keypad = false, repeat = false, eligible = true, cursor = token, settings = {}, layoutBracket = false } = {}) {
    const v = call(phase, k, plain, keypad, repeat, eligible, cursor, settings, layoutBracket);
    return typeof v === "object" ? JSON.parse(JSON.stringify(v)) : v;
}

test("recognizes only the three manifest demo mappings and returns a typed single-use request", () => {
    assert.deepEqual(key("5"), { token, kind:"single-note", advance:"end",
        duration:{numerator:1, denominator:4, dots:0}, notes:[{pitch:60, velocity:0}] });
    assert.deepEqual(key("4").notes.map(n => n.pitch), [60,64,67]);
    assert.deepEqual(key("R").notes, []);
    assert.equal(key("R").kind, "rest");
    assert.equal(key("0"), false);
    assert.equal(key("Escape"), false);
    assert.equal(sandbox.exports.begin(), false);
});

test("unowned, modified, keypad and release events pass; override and repeat reserve without a request", () => {
    for (const options of [{eligible:false}, {plain:false}, {keypad:true}, {phase:"release"}, {cursor:""}]) {
        assert.equal(key("5", options), false);
    }
    assert.equal(key("5", {phase:"override", cursor:""}), true);
    assert.equal(key("5", {repeat:true, cursor:""}), true);
    assert.equal(key("A", {phase:"override"}), false);
    assert.equal(key("A", {repeat:true}), false);
});

test("configured mappings are a replacement and own pitch, duration and cursor policy", () => {
    const action = {kind:"single-note", denominator:8, pitches:[77], advance:"stay"};
    const settings = {rhythmicKeys:{P:action, Escape:action, Q:{...action,pitches:[233]}}};
    assert.equal(key("5", {settings}), false);
    assert.equal(key("Escape", {settings}), false);
    assert.equal(key("Q", {settings}), false);
    assert.equal(key("P", {settings}).advance, "stay");
    assert.equal(key("P", {settings}).notes[0].pitch, 77);
});

test("invalid or unconfigured mappings do not reserve any key", () => {
    for (const binding of [{kind:"chord", denominator:8, pitches:[60,60], advance:"end"},
        {kind:"rest", denominator:3, pitches:[], advance:"end"},
        {kind:"rest", denominator:4, pitches:[], advance:"jump"}]) {
        assert.equal(key("P", {phase:"override", settings:{rhythmicKeys:{P:binding}}}), false);
    }
    assert.equal(key("5", {settings:{rhythmicKeys:{}}}), false);
});

test("the pilot demo stays menu-only and the optional toolbar button toggles the same computer tool", () => {
    const manifest = JSON.parse(fs.readFileSync(path.join(dir,"manifest.json"), "utf8").replace(/^\uFEFF/, ""));
    assert.equal(manifest.uri, "extension://reprise/speed-entry");
    assert.equal(manifest.type, "macros");
    const byCode = (code) => manifest.actions.find(a => a.code === code);
    assert.deepEqual(byCode("toggle"), {code:"toggle",title:"Keyboard Entry Pilot",show_on_toolbar:false,path:"toggle.js"});
    const menu = byCode("computer-keyboard");
    const toolbar = byCode("computer-keyboard-toolbar");
    assert.equal(menu.show_on_toolbar, false);
    assert.equal(toolbar.show_on_toolbar, true);
    assert.equal(toolbar.show_on_appmenu, false);
    assert.equal(toolbar.path, menu.path);
    assert.equal(byCode("toolbar-preferences").path, "toolbar-preferences.js");
    assert.doesNotThrow(() => new vm.Script(fs.readFileSync(path.join(dir,"toggle.js"), "utf8")));
});

test("historical bracket aliases navigate one neighboring measure and remain scoped", () => {
    assert.deepEqual(key("["), {token,kind:"measure-move",direction:"previous"});
    assert.deepEqual(key("]"), {token,kind:"measure-move",direction:"next"});
    assert.equal(key("[", {phase:"override", cursor:""}), true);
    assert.equal(key("]", {repeat:true, cursor:""}), true);
    for (const options of [{eligible:false}, {plain:false}, {keypad:true}, {phase:"release"}, {cursor:""},
        {settings:{measureNavigation:false}}]) {
        assert.equal(key("]", options), false);
    }
});

test("configured displayed degrees use a typed note field, never an approximate pitch", () => {
    const binding = {kind:"single-note", denominator:4, displayedSteps:[-7], advance:"end"};
    assert.deepEqual(key("P", {settings:{rhythmicKeys:{P:binding}}}).notes, [{displayedStep:-7, velocity:0}]);
    assert.equal(key("P", {settings:{rhythmicKeys:{P:{...binding,pitches:[60]}}}}), false);
    assert.equal(key("[", {settings:{rhythmicKeys:{P:binding}}}).direction, "previous");
});

test("only a normalized layout bracket may bypass the plain modifier gate", () => {
    assert.deepEqual(key("]", {plain:false, layoutBracket:true}), {token,kind:"measure-move",direction:"next"});
    assert.equal(key("]", {plain:false}), false);
    assert.equal(key("R", {plain:false, layoutBracket:true}), false);
    assert.equal(key("+", {plain:false, layoutBracket:true}), false);
    assert.equal(key("]", {plain:false, layoutBracket:true, eligible:false}), false);
    assert.equal(key("]", {plain:false, layoutBracket:true, phase:"release"}), false);
    assert.equal(key("]", {plain:false, layoutBracket:true, settings:{measureNavigation:false}}), false);
});

test("real computer script dispatch chooses register then duration and invalidates on native generation", () => {
    function load(name) {
        const env = {exports:{}, require: relative => load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    assert.equal(script.usesScopedKeyboardState,true);
    const send=(key,generation="1",phase="press",capsLock=true)=>
        script.rhythmKey(phase,key,true,false,false,true,token,{},false,{windows:true,capsLock,generation});
    assert.equal(send("5"),false);
    assert.equal(send("I"),true);
    assert.equal(send("A"),true);
    assert.equal(send("5","1","override"),true);
    assert.equal(send("5").notes[0].displayedStep,-7);
    assert.equal(script.rhythmKey("press","%",false,false,false,true,token,{},false,{windows:true,capsLock:true,generation:"1",ctrl:true,shift:true}).kind,"rest");
    assert.equal(send("5","2"),false);
    assert.equal(send("A","2","press",false),false);
    assert.equal(send("]","2").direction,"next");
    script.inputReset();
    assert.equal(send("5","2"),false);
});

test("the installed computer action keeps a written degree and register only across its matching write receipts", () => {
    function load(name) {
        const env = {exports:{}, require: relative => load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    const send=(key,generation,mods={},id=token,phase="press")=>
        script.rhythmKey(phase,key,!mods.ctrl,false,false,true,id,{},false,{windows:true,capsLock:true,generation,...mods});
    assert.equal(send("I","a"),true);
    assert.equal(send("A","a"),true);
    assert.equal(send("5","a").notes[0].displayedStep,-7);
    script.rhythmicEntryResult("other","a","forged");
    script.rhythmicEntryResult(token,"a","b");
    assert.equal(send("4","b").notes[0].displayedStep,-7);
    script.rhythmicEntryResult(token,"b","c");
    assert.equal(send("B","c"),true);
    assert.equal(send("Up","c"),true);
    assert.equal(send("Down","c"),true);
    assert.equal(send("5","c").notes[0].displayedStep,-10); // Lower array row in retained lower register.
    script.rhythmicEntryResult(token,"c","d");
    assert.equal(send("%","d",{ctrl:true,shift:true}).kind,"rest");
    script.rhythmicEntryResult(token,"d","e");
    assert.equal(send("5","e").notes[0].displayedStep,-10);
    script.rhythmicEntryResult(token,"e","");
    assert.equal(send("5","e"),false); // Refused write cannot promote a latch.
    assert.equal(send("A","e"),true);
    assert.equal(send("5","e").notes[0].displayedStep,0);
    script.rhythmicEntryResult(token,"e","f");
    assert.equal(send("5","cursor-returned-with-new-epoch"),false);
    assert.equal(send("Up","cursor-returned-with-new-epoch"),false);
});
test("computer-only bar restart offers plain 0 or Ctrl+Left, not the demo, modifiers, or override writes", () => {
    function load(name) {
        const env = {exports:{}, require: relative => load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    function send(k, plain, ctrl, shift, phase="press") {
        return script.rhythmKey(phase,k,plain,false,false,true,token,{},false,{windows:true,capsLock:true,generation:"g",ctrl,shift});
    }
    assert.equal(send("0",true,false,false,"override"),true);
    assert.equal(send("0",true,false,false).direction,"current");
    assert.equal(send("Left",false,true,false).direction,"current");
    assert.equal(send("Left",false,true,true),false);
    assert.equal(send("Left",true,false,false).kind,"entry-move");
    assert.equal(key("0"),false);
});

test("Speedy half-step operators use a typed relative accidental and keep modifiers scoped",()=>{
    function load(name) {
        const env = {exports:{}, require: relative => load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    const send=(key,mods={},keypad=false,phase="press")=>
        script.rhythmKey(phase,key,!mods.ctrl&&!mods.shift&&!keypad,keypad,false,true,token,{},false,
            {windows:true,capsLock:true,generation:"g",entryIsChord:true,...mods});
    assert.equal(send("A"),true);
    assert.equal(send("+",{},true).accidental,"raise-half-step");
    assert.equal(send("-",{},false).accidental,"lower-half-step");
    assert.equal(send("S",{shift:true}).accidental,"raise-half-step");
    assert.equal(send("F",{shift:true}).accidental,"lower-half-step");
    assert.equal(send("+",{} ,false,"override"),true);
    assert.equal(send("+",{ctrl:true}),false);
});

test("Speedy tuplet arming is scoped, applies only to first write and fills existing slots",()=>{
    function load(name) {
        const env = {exports:{}, require: relative => load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    const send=(key,generation,mods={},phase="press",keypad=false)=>
        script.rhythmKey(phase,key,!mods.ctrl,keypad,false,true,token,{},false,{windows:true,capsLock:true,generation,...mods});
    const ctrl3={ctrl:true,nativeRhythmicOverride:"Ctrl+3"};
    assert.equal(send("A","g"),true);
    assert.equal(send("3","g",ctrl3,"override"),true);
    const plain = send("4","g");
    assert.equal(plain.tuplet,undefined); // Shortcut probe never arms.
    script.inputReset();
    assert.equal(send("A","g"),true);
    const layout={staffSpace:10,measureWidth:100,measureLeft:0,entryTop:20,entryHeight:40,entryX:30,referencePitchY:30,diatonicStepHeight:5};
    const unarmed = script.inputOverlay(layout).length;
    assert.equal(send("3","g",ctrl3),true);
    assert.ok(script.inputOverlay(layout).length > unarmed);
    const entry = send("4","g");
    assert.equal(script.inputOverlay(layout).length,unarmed);
    assert.deepEqual(JSON.parse(JSON.stringify(entry.tuplet)),{mode:"start",numerator:3,denominator:2});
    script.rhythmicEntryResult(token,"g","next");
    const fill = send("4","next",{entryIsRest:true,entryHasTuplet:true,entryBaseNumerator:1,entryBaseDenominator:8,entryDots:0});
    assert.deepEqual(JSON.parse(JSON.stringify(fill.tuplet)),{mode:"fill"});
    script.inputReset();
    assert.equal(send("3","a",{ctrl:true,nativeRhythmicOverride:"Ctrl+Num+3"},"press",true),true);
    assert.equal(send("A","different"),true);
    assert.equal(send("4","different").tuplet,undefined); // Cursor generation revokes the arm.
    assert.equal(send("3","different",{ctrl:true}),false); // Competing shortcut remains native.
});

test("the computer action resets duration by number and the dot key adds up to three dots",()=>{
    const send=(key,snapshot={},phase="press",plain=true,keypad=false,repeat=false)=>
        load("computer-keyboard.js").rhythmKey(phase,key,plain,keypad,repeat,true,token,{},false,
            {windows:true,capsLock:true,generation:"g",...snapshot});
    function load(name) {
        const env={exports:{},require:n=>load(n.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const occupied={entryIsChord:true,entryDots:1,entryBaseNumerator:1,entryBaseDenominator:4};
    assert.equal(send("4",occupied,"override"),true);
    assert.deepEqual(JSON.parse(JSON.stringify(send("4",occupied))),
        {token,kind:"shorten-entry",duration:{numerator:1,denominator:8,dots:0}});
    assert.deepEqual(JSON.parse(JSON.stringify(send(".",occupied))),
        {token,kind:"lengthen-entry-over-rests",duration:{numerator:1,denominator:4,dots:2}});
    assert.deepEqual(JSON.parse(JSON.stringify(send(".",{...occupied,entryDots:2}))),
        {token,kind:"lengthen-entry-over-rests",duration:{numerator:1,denominator:4,dots:3}});
    assert.equal(send(".",{...occupied,entryDots:3}),true);
    assert.equal(send(".",{...occupied,entryHasTuplet:true}),true);
    assert.deepEqual(JSON.parse(JSON.stringify(send("5",{...occupied,entryDots:3}))),
        {token,kind:"shorten-entry",duration:{numerator:1,denominator:4,dots:0}});
    const undotted={...occupied,entryDots:0};
    assert.equal(send(".",undotted,"override"),true);
    assert.deepEqual(JSON.parse(JSON.stringify(send(".",undotted))),
        {token,kind:"lengthen-entry-over-rests",duration:{numerator:1,denominator:4,dots:1}});
    assert.deepEqual(JSON.parse(JSON.stringify(send("6",undotted))),
        {token,kind:"lengthen-entry-over-rests",duration:{numerator:1,denominator:2,dots:0}});
    assert.equal(send("4"),false);
    assert.equal(send(".",occupied,"press",false),false);
    assert.equal(send(".",occupied,"override",false,true),true);
    assert.deepEqual(JSON.parse(JSON.stringify(send(".",occupied,"press",false,true))),
        {token,kind:"lengthen-entry-over-rests",duration:{numerator:1,denominator:4,dots:2}});
    assert.equal(send(".",{...occupied,ctrl:true},"press",false,true),false);
    assert.equal(send(".",{...occupied,shift:true},"press",false,true),false);
    assert.equal(send(".",occupied,"press",false,true,true),true);
    assert.equal(send(".",{},"press",false,true),true);
    assert.equal(send(".",{...occupied,entryDots:3},"press",false,true),true);
    const restOnChord=send("%",{...occupied,ctrl:true,shift:true},"press",false);
    assert.equal(restOnChord.kind,"rest");
});

test("a duration key retimes the computer-mode timed rest unless a pitch was staged", () => {
    function load(name) {
        const env={exports:{},require:n=>load(n.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    const snap={windows:true,capsLock:true,generation:"current",entryIsRest:true,entryDots:0,entryBaseNumerator:1,entryBaseDenominator:4};
    const send=(key,extras={},phase="press",plain=true)=>{
        const v=script.rhythmKey(phase,key,plain,false,false,true,token,{},false,{...snap,...extras});
        return typeof v==="object" ? JSON.parse(JSON.stringify(v)) : v;
    };
    assert.deepEqual(send("4"),{token,kind:"shorten-entry",duration:{numerator:1,denominator:8,dots:0}});
    assert.deepEqual(send("6"),{token,kind:"lengthen-entry-over-rests",duration:{numerator:1,denominator:2,dots:0}});
    assert.equal(send("4",{entryIsRest:false}),false);
    assert.equal(send("4",{entryBaseDenominator:undefined}),false);
    assert.equal(send("4",{},"override"),true);
    assert.equal(send("4",{ctrl:true,shift:true},"press",false).kind,"rest");
    assert.equal(send("A"),true);
    assert.deepEqual(send("4"),{token,kind:"single-note",duration:{numerator:1,denominator:8,dots:0},
        notes:[{displayedStep:0,velocity:0}],advance:"end"});
});

test("Finale Speed Entry arrow navigation uses its actual cursor request in both modes", () => {
    function load(name) {
        const env = {exports:{}, require: relative => load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script = load("computer-keyboard.js");
    for (const heldMidiMode of [false, true]) {
        const arrow=(key, modifiers, {phase="press", repeat=false, eligible=true, cursor=token, layoutBracket=false, keypad=false, settings={}, plain=false}={}) => {
            const result = script.rhythmKey(phase,key,plain,keypad,repeat,eligible,cursor,settings,layoutBracket,
                {windows:true,heldMidiMode,generation:"current",...modifiers});
            return typeof result === "object" ? JSON.parse(JSON.stringify(result)) : result;
        };
        const shifted = {shift:true};
        assert.deepEqual(arrow("Left",{},{plain:true}),{token,kind:"entry-move",direction:"previous"});
        assert.deepEqual(arrow("Right",{},{plain:true}),{token,kind:"entry-move",direction:"next"});
        assert.equal(arrow("Right",{},{plain:true,phase:"override",cursor:""}),true);
        assert.equal(arrow("Right",{},{plain:true,repeat:true}),true);
        assert.equal(arrow("Right",{},{plain:true,eligible:false}),false);
        assert.equal(arrow("Right",{},{plain:true,keypad:true}),false);
        assert.deepEqual(arrow("Left",{navigationOnly:true},{plain:true}),{token,kind:"entry-move",direction:"previous"});
        assert.equal(arrow("5",{navigationOnly:true},{plain:true}),false);
        assert.equal(arrow("Left",{navigationOnly:true,ctrl:true}),false);
        assert.deepEqual(arrow("Right",{},{plain:true,settings:{measureNavigation:false}}),{token,kind:"entry-move",direction:"next"});
        assert.deepEqual(arrow("Left",shifted),{token,kind:"measure-move",direction:"previous"});
        assert.deepEqual(arrow("Right",shifted),{token,kind:"measure-move",direction:"next"});
        assert.deepEqual(arrow("Left",{ctrl:true}),{token,kind:"measure-move",direction:"current"});
        assert.equal(arrow("Right",{ctrl:true}),false); // Not the same movement in Finale.
        assert.equal(arrow("Right",{ctrl:true,shift:true}),false);
        assert.equal(arrow("Right",{shift:true,alternateModifier:true}),false);
        assert.equal(arrow("Right",shifted,{phase:"override",cursor:""}),true);
        assert.equal(arrow("Left",shifted,{repeat:true,cursor:""}),true);
        for (const bad of [{phase:"release"},{eligible:false},{cursor:""},{layoutBracket:true},
            {keypad:true},{settings:{measureNavigation:false}}]) {
            assert.equal(arrow("Right",shifted,bad),false);
        }
    }
});

test("measure navigation clears the staged pitch even when the host does not change generation", () => {
    function load(name) {
        const env={exports:{},require:relative=>load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script=load("computer-keyboard.js");
    const context={windows:true,capsLock:true,generation:"unchanged"};
    const send=(key, extras={}, plain=true)=>
        script.rhythmKey("press",key,plain,false,false,true,token,{},false,{...context,...extras});
    for (const [k, modifiers, plain] of [["0",{},true],["Left",{ctrl:true},false],["Right",{shift:true},false],["[",{},true]]) {
        assert.equal(send("A"),true);
        assert.equal(send(k,modifiers,plain).kind,"measure-move");
        assert.equal(send("5"),false);
    }
});

test("Speedy visibility and stems use scoped cursor appearance and preserve Caps Lock pitch", () => {
    function load(name) {
        const env={exports:{},require:relative=>load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script=load("computer-keyboard.js");
    const send=(key,extras={}, phase="press", eligible=true)=>{
        const snap={windows:true,capsLock:false,generation:"current",entryVisible:true,entryStemUp:true,...extras};
        const out=script.rhythmKey(phase,key,!snap.ctrl,false,false,eligible,token,{},false,snap);
        return typeof out==="object" ? JSON.parse(JSON.stringify(out)) : out;
    };
    for (const heldMidiMode of [false,true]) {
        assert.deepEqual(send("H",{heldMidiMode}),{token,kind:"set-entry-appearance",visible:false});
        assert.deepEqual(send("O",{heldMidiMode,entryVisible:false}),{token,kind:"set-entry-appearance",visible:true});
        assert.deepEqual(send("L",{heldMidiMode}),{token,kind:"set-entry-appearance",stem:"down"});
        assert.deepEqual(send("L",{heldMidiMode,entryStemUp:false}),{token,kind:"set-entry-appearance",stem:"up"});
        assert.deepEqual(send("L",{heldMidiMode,ctrl:true}),{token,kind:"set-entry-appearance",stem:"auto"});
        assert.deepEqual(send("*",{heldMidiMode,canResetRestOffset:true}),{token,kind:"set-entry-appearance",resetRestOffset:true});
        assert.equal(send("*",{heldMidiMode,canResetRestOffset:true},"override"),true);
        assert.equal(send("*",{heldMidiMode,canResetRestOffset:false}),false);
        assert.equal(send("*",{heldMidiMode,canResetRestOffset:true,ctrl:true}),false);
    }
    assert.equal(send("H",{capsLock:true}),true);
    assert.equal(send("5",{capsLock:true}).notes[0].displayedStep,5);
    assert.equal(send("L",{entryStemUp:undefined}),true);
    assert.equal(send("L",{},"override"),true);
    assert.equal(send("L",{},"release"),false);
    assert.equal(send("L",{},"press",false),false);
});

test("Speedy note spelling edits work with held MIDI enabled without changing a pending pitch", () => {
    function load(name) {
        const env={exports:{},require:relative=>load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script=load("computer-keyboard.js");
    const send=(key,extra={},phase="press",keypad=false,repeat=false,lease=token)=>{
        const snap={windows:true,capsLock:true,generation:"current",heldMidiMode:true,entryIsChord:true,heldMidiPitches:[],...extra};
        const out=script.rhythmKey(phase,key,!snap.ctrl&&!snap.shift,keypad,repeat,true,lease,{},false,snap);
        return typeof out==="object" ? JSON.parse(JSON.stringify(out)) : out;
    };
    for (const [key, accidental] of Object.entries({X:"double-sharp", S:"sharp", N:"natural", F:"flat", V:"double-flat"})) {
        const expected={token,kind:"set-accidental",accidental};
        if (key==="N") expected.omitRedundantNatural=true;
        assert.deepEqual(send(key),expected);
        assert.equal(send(key,{},"override"),true);
        assert.equal(send(key,{},"press",false,true),true);
        assert.equal(send(key,{entryIsChord:false}),false);
        assert.equal(send(key,{ctrl:true}),false);
        if (key === "S" || key === "F")
            assert.deepEqual(send(key,{shift:true}),{token,kind:"set-accidental",accidental:key === "S" ? "raise-half-step" : "lower-half-step"});
        else assert.equal(send(key,{shift:true}),false);
        assert.equal(send(key,{alternateModifier:true}),false);
        assert.equal(send(key,{},"press",true),false);
        assert.equal(send(key,{},"release"),false);
        assert.equal(send(key,{},"press",false,false,""),false);
    }
});

test("Speedy row 9 and forward tie are distinct from keypad and pitch register", () => {
    function load(name) {
        const env={exports:{},require:relative=>load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script=load("computer-keyboard.js");
    const send=(key,extras={},keypad=false,phase="press")=>{
        const snap={windows:true,capsLock:false,generation:"current",entryCanCycleSpelling:true,entryTiedForward:false,...extras};
        const v=script.rhythmKey(phase,key,!snap.shift&&!snap.ctrl,keypad,false,true,token,{},false,snap);
        return typeof v==="object" ? JSON.parse(JSON.stringify(v)) : v;
    };
    for (const heldMidiMode of [false,true]) {
        assert.deepEqual(send("9",{heldMidiMode}),{token,kind:"cycle-note-spelling",both:false});
        const ctrl9 = {heldMidiMode,ctrl:true,nativeRhythmicOverride:"Ctrl+9"};
        assert.equal(script.scopedRhythmicNativeOverrides["Ctrl+9"],"command://notation/add-nonuplet");
        script.inputReset();
        assert.equal(send("9",ctrl9),true); // No visible crossbar: consume but do not write.
        const host = {captureInputPosition:()=>true, platformDragDistance:()=>6,
            enterNoteInputAtCapturedPosition:()=>true, displayedStepAt:()=>-2};
        assert.equal(script.begin(host,10,20,false),true);
        script.finish(host,10,20);
        assert.deepEqual(send("9",ctrl9),{token,kind:"cycle-aligned-note-spelling",displayedStep:-2});
        assert.equal(send("9",ctrl9,false,"override"),true);
        assert.equal(send("9",{...ctrl9,entryCanCycleSpelling:false}),true);
        assert.equal(send("9",{heldMidiMode,ctrl:true}),false);
        assert.equal(send("9",{...ctrl9,alternateModifier:true}),false);
        assert.equal(send("9",{...ctrl9,shift:true}),false);
        assert.equal(send("9",ctrl9,true),false);
        assert.deepEqual(send("T",{heldMidiMode}),{token,kind:"set-note-tie-next",tied:true});
        assert.deepEqual(send("=",{heldMidiMode,entryTiedForward:true,shift:true}),{token,kind:"set-note-tie-next",tied:false});
        assert.equal(send("=",{heldMidiMode,ctrl:true}),false);
        assert.equal(send("=",{heldMidiMode,shift:true,alternateModifier:true}),false);
        assert.equal(send("9",{heldMidiMode},true),false);
        assert.equal(send("9",{heldMidiMode},false,"override"),true);
    }
    assert.equal(send("T",{capsLock:true}),true);
    assert.equal(send("5",{capsLock:true}).notes[0].displayedStep,11);
    assert.equal(send("=",{entryTiedForward:undefined}),true); // Never replay stock; endpoint unavailable.
});

test("Finale Speedy staff arrows claim just shifted vertical movement in keyboard and MIDI", () => {
    function load(name) {
        const env={exports:{},require:relative=>load(relative.slice(2))};
        vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
        return env.exports;
    }
    const script=load("computer-keyboard.js");
    for (const heldMidiMode of [false,true]) {
        const send=(key,extras={},phase="press",eligible=true,keypad=false)=>{
            const snap={windows:true,capsLock:false,generation:"current",heldMidiMode,shift:true,...extras};
            const out=script.rhythmKey(phase,key,!snap.shift&&!snap.ctrl,keypad,false,eligible,token,{},false,snap);
            return typeof out==="object" ? JSON.parse(JSON.stringify(out)) : out;
        };
        assert.deepEqual(send("Up"),{token,kind:"staff-move",direction:"up"});
        assert.deepEqual(send("Down"),{token,kind:"staff-move",direction:"down"});
        assert.equal(send("Up",{},"override"),true);
        assert.equal(send("Up",{},"release"),false);
        assert.equal(send("Up",{shift:false}),false);
        assert.equal(send("Down",{ctrl:true}),false);
        assert.equal(send("Down",{alternateModifier:true}),false);
        assert.equal(send("Down",{},"press",false),false);
        assert.equal(send("Down",{},"press",true,true),false);
        assert.equal(send("'"),false); // Layers are not the same as Finale's nested V1/V2.
    }
});

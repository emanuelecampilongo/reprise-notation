// SPDX-License-Identifier: GPL-3.0-only
const {test} = require("node:test");
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const dir = path.join(__dirname, "../runtime/modules/smart-slur");
function load(name) {
    const env = {exports:{}, require: relative => load(relative.slice(2))};
    vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
    return env.exports;
}
test("a single toolbar action chooses a shape before arming, with a separate non-toolbar exit", () => {
    const manifest = JSON.parse(fs.readFileSync(path.join(dir,"manifest.json"),"utf8"));
    assert.deepEqual(manifest.actions.filter(a=>a.show_on_toolbar).map(a=>a.title),["Smart Shape"]);
    const calls = [];
    let accept = false;
    const tools = {openEditor:(file,title)=>(calls.push([file,title]),accept),arm:(...args)=>calls.push(args)};
    const script = fs.readFileSync(path.join(dir,"toolbar.js"),"utf8");
    const env = {require: name => name === "MuseApi.NotationGestures" ? tools : null};
    vm.runInNewContext(script + "\nmain();",env);
    assert.deepEqual(calls,[["Catalog.qml","Smart Shape"]]);
    accept = true;
    vm.runInNewContext(script + "\nmain();",env);
    assert.deepEqual(calls.slice(1),[["Catalog.qml","Smart Shape"],["gesture.js","catalog"]]);
    tools.showInlineTool = (...args) => { calls.push(args); return true; };
    vm.runInNewContext(script + "\nmain();",env);
    assert.deepEqual(calls.slice(3),[["InlineCatalog.qml","Smart Shape","gesture.js","catalog",true]]);
});
test("historical Favorites filter unavailable presets without inventing substitutes, and More recovers moved shapes", () => {
    const catalog=load("catalog.js");
    assert.equal(new Set(catalog.all()).size, 46);
    assert.deepEqual(Array.from(catalog.cleanFavorites()),["slur","crescendo","diminuendo","crescendo-line","diminuendo-line",
        "octave-above","octave-below","fifteenth-above","pedal","pedal-star","trill","glissando","wavy-glissando"]);
    assert.deepEqual(Array.from(catalog.cleanFavorites(["trill","other","trill"])),["trill"]);
    assert.deepEqual(Array.from(catalog.cleanFavorites({length:3, 0:"fifteenth-below", 1:"bad", 2:"fifteenth-below"})),["fifteenth-below"]);
    assert.deepEqual(Array.from(catalog.cleanFavorites({length:0})),[]);
    assert.deepEqual(Array.from(catalog.cleanFavorites("trill")),Array.from(catalog.favorites()));
    assert.deepEqual(Array.from(catalog.cleanFavorites({length:Infinity})),Array.from(catalog.favorites()));
    assert.ok(catalog.other(["slur"]).includes("trill"));
    assert.ok(catalog.other(["slur"]).includes("fifteenth-below"));
    assert.ok(!catalog.other(["slur"]).includes("slur"));
    assert.equal(catalog.choice({smartShapeChoice:"invalid"}),"");
});
test("catalog shapes use a single second-click drag, pin choice at press and commit exactly once", () => {
    const {begin,move,finish} = load("gesture.js");
    const calls = [];
    let choice = "octave-above";
    const host = {storedSettings:()=>({smartShapeChoice:choice}),captureStart:()=>true, platformDragDistance:()=>8,
        sampleTarget:(x,y)=>({later:x>10,sameStaff:y===10,sameTrack:y===10,exactNotes:true}),
        showSpanPreview:k=>calls.push("preview:"+k),clearPreview:()=>{},
        commitSpan:k=>calls.push("commit:"+k)};
    assert.equal(begin(host,10,10,false,"catalog"),false);
    assert.equal(begin(host,10,10,true,"catalog"),true);
    finish(host,12,10);
    assert.equal(begin(host,10,10,true,"catalog"),true);
    finish(host,28,12);
    for(const shape of load("catalog.js").all()){
        choice=shape;
        assert.equal(begin(host,10,10,true,"catalog"),true);
        choice="invalid"; // Mutation cannot change an in-flight shape.
        move(host,28,10);
        finish(host,28,10);
        finish(host,28,10);
        assert.deepEqual(calls.splice(0),["preview:"+shape,"commit:"+shape]);
    }
    assert.equal(begin(host,10,10,true,"catalog"),false);
});

test("glissando refuses a chord fallback or a different voice", () => {
    const {begin,move,finish} = load("gesture.js");
    const calls = [];
    let target = {later:true,sameStaff:true,sameTrack:true,exactNotes:false};
    const host = {captureStart:(_x,_y,_radius,rests)=>rests===false, platformDragDistance:()=>8,
        sampleTarget:(_x,_y,_radius,rests)=>rests ? null : target,
        showSpanPreview:k=>calls.push("preview:"+k),clearPreview:()=>{},
        commitSpan:k=>calls.push("commit:"+k)};
    assert.ok(begin(host,10,10,true,"glissando"));
    finish(host,28,10);
    target = {...target,exactNotes:true,sameTrack:false};
    assert.ok(begin(host,10,10,true,"glissando"));
    move(host,28,10);
    finish(host,28,10);
    assert.deepEqual(calls,[]);
    target = {...target,sameTrack:true};
    assert.ok(begin(host,10,10,true,"glissando"));
    move(host,28,10);
    finish(host,28,10);
    assert.deepEqual(calls,["preview:glissando","commit:glissando"]);
});

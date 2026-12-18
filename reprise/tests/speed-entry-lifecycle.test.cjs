// SPDX-License-Identifier: GPL-3.0-only
const {test}=require("node:test");
const assert=require("node:assert/strict");
const {createLeaseSnapshots}=require("./fixtures/input-host/lease-snapshots.cjs");
const flags={active:true, windows:true, finaleProfile:true,midiMode:false,token:"once"};
const press={phase:"press"};
test("samples only the dispatched eligible Windows event; override and repeat cannot write", ()=>{
    const view=createLeaseSnapshots();
    let samples=0;
    const sample=()=>{++samples;return true};
    assert.equal(view.capture(press,flags,sample),null);
    view.arm("view");
    for(const f of [{windows:false},{finaleProfile:false},{midiMode:true},{active:false}]){
        assert.equal(view.capture(press,{...flags,...f},sample),null);
    }
    assert.equal(view.capture({phase:"release"},flags,sample),null);
    assert.equal(samples,0);
    assert.equal(view.capture({phase:"override"},flags,sample).token,undefined);
    assert.equal(view.capture({phase:"press",repeat:true},flags,sample).token,undefined);
    const snapshot=view.capture(press,flags,sample);
    assert.equal(snapshot.token,"once");
    assert.equal(samples,3);
    assert.equal(view.current(snapshot),true);
    view.closeEvent();
    assert.equal(view.current(snapshot),false);
});
test("cursor ABA, undo/redo, focus, score and note-input toggle edges revoke prior snapshot", ()=>{
    const view=createLeaseSnapshots();
    view.arm("view");
    const sample=()=>true;
    for(const reason of ["cursor-out-and-back","undo","redo","focus-out","score-switch","note-input-toggle"]){
        const before=view.capture(press,flags,sample);
        view.invalidate(reason);
        assert.equal(view.current(before),false);
        const after=view.capture(press,flags,sample);
        assert.ok(BigInt(after.generation)>BigInt(before.generation));
    }
    const before=view.capture(press,flags,sample);
    view.end();
    assert.equal(view.current(before),false);
    assert.equal(view.capture(press,flags,sample),null);
    view.arm("view");
    assert.notEqual(view.capture(press,flags,sample).generation,before.generation);
});
test("checkout on second view/event and invalidation during sample reject stale use", ()=>{
    const view=createLeaseSnapshots(), other=createLeaseSnapshots();
    view.arm("a"); other.arm("b");
    const first=view.capture(press,flags,()=>true);
    assert.equal(other.current(first),false);
    view.capture(press,flags,()=>false);
    assert.equal(view.current(first),false);
    assert.equal(view.capture(press,flags,()=>{view.invalidate();return true}),null);
});

test("real transient policy cannot reuse a letter across cursor ABA", ()=>{
    const fs=require("node:fs"), path=require("node:path"), vm=require("node:vm");
    const load=(name)=>{
        const env={exports:{}};
        vm.runInNewContext(fs.readFileSync(path.join(__dirname,"../runtime/modules/speed-entry",name),"utf8"),env);
        return env.exports;
    };
    const alpha=load("alphakey-policy.js").createAlphabeticPitchPolicy();
    const policy=load("transient-entry-policy.js").createTransientEntryPolicy(alpha);
    const view=createLeaseSnapshots();
    view.arm("A");
    const dispatch=(key)=>{
        const event={phase:"press",key,plain:true};
        const snapshot=view.capture(event,flags,()=>true);
        try { return policy.onKey(event,snapshot); } finally { view.closeEvent(); }
    };
    assert.equal(dispatch("A"),true);
    assert.equal(dispatch("5").notes[0].displayedStep,0);
    view.invalidate(); // cursor leaves
    view.invalidate(); // cursor returns to the exact same staff/tick
    assert.equal(dispatch("5"),false);
    assert.equal(dispatch("K"),true);
    assert.equal(dispatch("D"),true);
    assert.equal(dispatch("5").notes[0].displayedStep,2);
});

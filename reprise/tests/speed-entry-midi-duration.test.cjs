// SPDX-License-Identifier: GPL-3.0-only
const {test}=require("node:test");
const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const vm=require("node:vm");
const dir=path.join(__dirname,"../runtime/modules/speed-entry");
function load(name) {
    const env={exports:{},require:n=>load(n.slice(2))};
    vm.runInNewContext(fs.readFileSync(path.join(dir,name),"utf8"),env);
    return env.exports;
}
function make() {
    const active={active:true, eligible:true, windows:true, finaleProfile:true, midiOptIn:true,
        midiInputEnabled:true, midiPitchMode:"concert", source:"p1", lease:"l1", generation:"cursor1", capsLock:false, entryToken:"t1"};
    const writes=[], timers=[], cancelled=[];
    const policy=load("midi-duration.js").createMidiDurationPolicy({
        inputContext:()=>active, requestEntry:(entryToken,request)=>writes.push({entryToken,...JSON.parse(JSON.stringify(request))}),
        armTimer:(ms,callback)=>(timers.push({ms,callback}),timers.length),
        cancelTimer:handle=>cancelled.push(handle)
    });
    const key=(key,extra={})=>policy.onKey({key,phase:"down",...extra});
    const note=(pitch,velocity,channel=0,extra={})=>policy.onMidi({pitch,velocity,channel,source:active.source,lease:active.lease,...extra});
    return {active,writes,timers,cancelled,policy,key,note};
}
test("held keys commit on a duration; releases are per-channel, empty hand is a rest, three held semitones are not a rest",()=>{
    const {writes,key,note}=make();
    note(60,77,0); note(60,91,1); note(60,0,0);
    note(61,70,0); note(62,80,2);
    assert.deepEqual(writes,[]);
    assert.equal(key("5"),true);
    assert.deepEqual(writes[0].notes,[{pitch:60,velocity:91},{pitch:61,velocity:70},{pitch:62,velocity:80}]);
    assert.equal(writes[0].kind,"chord");
    note(60,0,1); note(61,0,0); note(62,0,2);
    key("4");
    assert.equal(writes[1].kind,"rest");
    assert.equal(writes[1].duration.denominator,8);
});
test("Caps Lock latches an undotted duration; releases leave tap batch untouched; triad vs chromatic rest",()=>{
    const {active,writes,timers,key,note}=make();
    active.capsLock=true;
    key("5"); assert.deepEqual(writes,[]);
    note(60,80,0); note(60,91,2); note(60,0,0); note(64,84,0); note(67,78,0);
    assert.equal(timers[0].ms,35);
    active.entryToken="fresh-on-worker-delivery";
    timers[0].callback();
    assert.equal(writes[0].entryToken,"fresh-on-worker-delivery");
    assert.deepEqual(writes[0].notes,[{pitch:60,velocity:91},{pitch:64,velocity:84},{pitch:67,velocity:78}]);
    active.generation="after-own-edit";
    note(61,91); note(62,92); note(63,93);
    timers[1].callback();
    assert.equal(writes[1].kind,"rest");
    assert.equal(writes[1].duration.dots,0);
});
test("port, focus, lease, cursor ABA generation, and remote reset cancel pending writes",()=>{
    for(const edge of [
        f=>{f.active.focusLost=true; f.active.active=false;},
        f=>{f.active.source="p2";},
        f=>{f.active.lease="l2";},
        f=>{f.active.generation="back-at-same-tick-but-new-stamp";},
        f=>{f.policy.onInputReset();}
    ]) {
        const f=make(); f.active.capsLock=true; f.key("5"); f.note(64,80);
        edge(f); f.timers[0].callback();
        assert.equal(f.writes.length,0);
        assert.equal(f.cancelled.length,1);
    }
});
test("old-port and revoked-lease input is rejected; no token, no write, no controller callback shape",()=>{
    const {active,writes,key,note,policy}=make();
    assert.equal(note(64,80,0,{source:"old"}),false);
    assert.equal(note(64,80,0,{lease:"old"}),false);
    assert.equal(policy.onMidi({controller:123}),false);
    active.entryToken="";
    assert.equal(key("5"),true);
    assert.deepEqual(writes,[]);
    active.entryToken="new-token";
    assert.equal(key("5",{ctrl:true,shift:true}),true);
    assert.equal(writes[0].kind,"rest");
});

test("written MIDI pitch is refused rather than sent as a concert pitch",()=>{
    const {active,writes,key,note}=make();
    active.midiPitchMode="written";
    assert.equal(note(60,79),false);
    assert.equal(key("5"),false);
    assert.deepEqual(writes,[]);
});
test("classical held-MIDI insert freezes the active chord on the duration event", () => {
    const entry = load("computer-keyboard.js");
    const held = [{pitch:60,velocity:91},{pitch:64,velocity:77}];
    const snapshot = {windows:true, heldMidiMode:true, capsLock:false, heldMidiPitches:held, entryIsChord:true, generation:"cursor1"};
    const key = (key, extra={}, state={}) => {
        const {phase="press", plain=true, keypad=false, repeat=false, token="lease"} = extra;
        return JSON.parse(JSON.stringify(entry.rhythmKey(phase,key,plain,keypad,repeat,true,token,{},false,{...snapshot,...state})));
    };
    assert.equal(key("5").kind,"chord");
    assert.equal(key("Insert",{phase:"override"}),true);
    assert.equal(key("5").kind,"chord");
    assert.equal(key("Insert"),true);
    assert.equal(key("5",{phase:"override"}),true);
    assert.equal(key("5",{repeat:true}),true);
    const offer = key("5");
    assert.equal(offer.kind,"offer-rhythmic-insertion");
    assert.deepEqual(offer.entry,{token:"lease",kind:"chord",
        duration:{numerator:1,denominator:4,dots:0},notes:held,advance:"end"});
    held[0].velocity=33;
    assert.equal(offer.entry.notes[0].velocity,91);
    const rest = key("4",{}, {heldMidiPitches:[], entryIsChord:false, entryIsRest:true});
    assert.equal(rest.entry.kind,"rest");
    assert.deepEqual(rest.entry.notes,[]);
    assert.equal(key("4",{}, {heldMidiPitches:undefined}),true);
    assert.equal(key("4",{}, {entryIsChord:false}).kind,"chord");
    assert.equal(key("4",{}, {capsLock:true}).kind,"latch-midi-duration");
    assert.equal(key("Insert",{}, {capsLock:true}),false);
    assert.equal(key("0",{plain:false,keypad:true},{shift:true}),true);
    assert.equal(key("5").kind,"chord");
    assert.equal(key("Insert"),true);
    entry.inputReset();
    assert.equal(key("5").kind,"chord");
});


test("Speedy held and fixed MIDI accept the physical keypad without claiming its operators", () => {
    const tool = load("computer-keyboard.js");
    const state = {windows:true, heldMidiMode:true, capsLock:false,
        heldMidiPitches:[{pitch:64,velocity:85}], generation:"cursor", rowDigit:"7", shiftedSlashRowDigit:"7"};
    const key = (symbol, keypad, modifiers = {}) => tool.rhythmKey(
        "press", symbol, !keypad && !modifiers.ctrl && !modifiers.shift, keypad, false, true, "lease",
        {}, false, {...state, ...modifiers});
    for (const [digit, denominator] of Object.entries({1:64,2:32,3:16,4:8,5:4,6:2,7:1,8:1})) {
        for (const keypad of [true,false]) {
            assert.equal(key(digit,keypad).duration.denominator,denominator);
            assert.equal(key(digit,keypad,{heldMidiPitches:[]}).kind,"rest");
            assert.equal(key(digit,keypad,{capsLock:true}).kind,"latch-midi-duration");
        }
    }
    assert.equal(key("/",false,{shift:true}).duration.denominator,1);
    assert.equal(key("/",true),false);
    assert.equal(key("/",true,{shift:true}),false);
    assert.equal(key("5",true,{ctrl:true,shift:true}),false);
    assert.equal(key("/",false,{ctrl:true,shift:true}).kind,"rest");
    assert.equal(key("0",true),false);
    assert.equal(key("9",true),false);
    assert.equal(key("Insert",false),true);
    assert.equal(key("5",true,{entryIsChord:true}).kind,"offer-rhythmic-insertion");
});

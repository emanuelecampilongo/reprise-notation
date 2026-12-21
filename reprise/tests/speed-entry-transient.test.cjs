// SPDX-License-Identifier: GPL-3.0-only
const {test}=require("node:test");
const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const vm=require("node:vm");
function load(name) {
    const env={exports:{}};
    vm.runInNewContext(fs.readFileSync(path.join(__dirname,"../runtime/modules/speed-entry",name),"utf8"),env);
    return env.exports;
}
function fixture() {
    const policy=load("transient-entry-policy.js").createTransientEntryPolicy(load("alphakey-policy.js").createAlphabeticPitchPolicy());
    const ctx={windows:true,active:true,finaleProfile:true,midiMode:false,capsLock:true,scope:"view1",generation:"cursor1",token:"request"};
    const key=(key,extra={},more={})=>JSON.parse(JSON.stringify(policy.onKey({key,plain:true,phase:"press",...extra},{...ctx,...more})));
    return {policy,key};
}
test("historical letter/register only stages displayed degree; duration writes a typed request",()=>{
    const {key}=fixture();
    assert.equal(key("5"),false);
    assert.equal(key("I"),true);
    assert.equal(key("A"),true);
    assert.equal(key("5",{phase:"override"}),true);
    assert.equal(key("5",{repeat:true}),true);
    assert.deepEqual(key("5"),{token:"request",kind:"single-note",duration:{numerator:1,denominator:4,dots:0},notes:[{displayedStep:-7,velocity:0}],advance:"end"});
    assert.equal(key("0",{ctrl:true,plain:false}).duration.denominator,128);
    assert.equal(key("8").duration.numerator,2);
});
test("explicit rest requires Ctrl+Shift and does not invent a pitch or accept keypad/breve",()=>{
    const {key}=fixture();
    const modifiers={ctrl:true,shift:true,plain:false};
    assert.equal(key("%",modifiers).kind,"rest");
    assert.deepEqual(key("%",modifiers).notes,[]);
    assert.equal(key("8",modifiers),false);
    assert.equal(key("5",{...modifiers,keypad:true}),false);
    assert.equal(key("%",{...modifiers,altGraph:true}),false);
});
test("native cursor revision, scope loss, MIDI opt-in and explicit reset invalidate selected degree",()=>{
    const {policy,key}=fixture();
    for(const changed of [{generation:"cursor2"},{scope:"view2"},{active:false},{finaleProfile:false},{midiMode:true}]){
        key("I"); key("A");
        assert.equal(key("5",{},changed),false);
        assert.equal(key("5"),false);
    }
    key("A"); policy.reset();
    assert.equal(key("5"),false);
    assert.equal(key("A",{}, {capsLock:false}),false);
});
test("never mutates via override, stale token, repeat or unrecognized key",()=>{
    const {key}=fixture();
    key("A",{phase:"override"});
    assert.equal(key("5"),false);
    key("A");
    assert.equal(key("5",{}, {token:""}),false);
    assert.equal(key("[",{}),false);
    assert.equal(key("5",{alt:true}),false);
});

test("historic accidentals target only an opted-in computer lease after the Caps Lock letter picker",()=>{
    const {key}=fixture();
    const off={capsLock:false};
    for (const [letter,spelling] of Object.entries({X:"double-sharp",S:"sharp",N:"natural",F:"flat",V:"double-flat"})) {
        const expected={token:"request",kind:"set-accidental",accidental:spelling};
        if(letter==="N") expected.omitRedundantNatural=true;
        assert.deepEqual(key(letter,{},off),expected);
        assert.equal(key(letter,{phase:"override"},off),true);
        assert.equal(key(letter,{repeat:true},off),true);
        assert.equal(key(letter,{plain:false,ctrl:true},off),false);
        assert.equal(key(letter,{},{...off,token:""}),false);
    }
    assert.equal(key("A"),true);
    assert.deepEqual(key("S",{},off),{token:"request",kind:"set-accidental",accidental:"sharp",displayedStep:0});
    assert.equal(key("S"),true);
    assert.equal(key("5").notes[0].displayedStep,1);
    assert.equal(key("N"),true);
    assert.equal(key("5").notes[0].displayedStep,-2);
    assert.deepEqual(key("S",{},{...off,generation:"next"}),{token:"request",kind:"set-accidental",accidental:"sharp"});
});
test("crossbar edits require a degree in the current generation",()=>{
    const {key}=fixture();
    const chord={entryIsChord:true};
    assert.equal(key("Return",{},chord),true);
    assert.deepEqual(key("Backspace",{},chord),{token:"request",kind:"replace-cursor-chord-with-rest",mode:"singleton-chord"});
    assert.equal(key("A",{},chord),true);
    assert.deepEqual(key("Backspace",{},chord),{token:"request",kind:"edit-cursor-chord-pitch",mode:"remove",displayedStep:0});
    assert.deepEqual(key("Return",{},chord),{token:"request",kind:"edit-cursor-chord-pitch",mode:"add",displayedStep:0});
    assert.equal(key("Return",{phase:"override"},chord),true);
    assert.equal(key("Backspace",{repeat:true},chord),true);
    assert.equal(key("Return",{},{...chord,generation:"changed"}),true);
    assert.equal(key("A"),true);
    assert.deepEqual(key("Return",{},{entryIsRest:true,baseNumerator:1,baseDenominator:4,entryDots:1}),
        {token:"request",kind:"single-note",duration:{numerator:1,denominator:4,dots:1},notes:[{displayedStep:0,velocity:0}],advance:"stay"});
});

test("Italian physical row 7 aliases honor the plugin's explicit Speedy Insert mode", () => {
    const {key,policy}=fixture();
    const row={rowDigit:"7", shiftedSlashRowDigit:"7"};
    const slash={...row, plain:false, shift:true};
    assert.equal(key("7",row),true);
    assert.equal(key("/",slash),true);
    assert.equal(key("A"),true);
    const note={token:"request",kind:"single-note",duration:{numerator:1,denominator:1,dots:0},
        notes:[{displayedStep:0,velocity:0}],advance:"end"};
    assert.deepEqual(key("7",row),note);
    assert.deepEqual(key("/",slash),note);
    assert.equal(key("/",{...slash,phase:"override"}),true);
    assert.equal(key("/",{...slash,repeat:true}),true);
    assert.equal(key("/",{...slash,keypad:true}),false);
    assert.equal(key("/",{...slash,altGraph:true}),false);
    assert.equal(key("/",{...slash,rowDigit:undefined}),false);
    assert.equal(key("/",{...slash,shiftedSlashRowDigit:undefined}),false);
    const chord={entryIsChord:true,baseNumerator:1,baseDenominator:4,entryDots:0};
    const rest={...chord,entryIsChord:false,entryIsRest:true};
    const resize={token:"request",kind:"lengthen-entry-over-rests",duration:note.duration};
    assert.deepEqual(key("7",row,chord),resize);
    assert.deepEqual(key("/",slash,chord),resize);
    assert.equal(key("Insert",{phase:"override"},chord),true);
    assert.deepEqual(key("/",slash,chord),resize);
    assert.equal(key("Insert",{},chord),true);
    const offer={kind:"offer-rhythmic-insertion",file:"InsertRhythm.qml",title:"Insert rhythmic entry",entry:note};
    for (const occupied of [chord,rest]) {
        assert.deepEqual(key("7",row,occupied),offer);
        assert.deepEqual(key("/",slash,occupied),offer);
    }
    assert.equal(key("Insert",{repeat:true},chord),true);
    assert.deepEqual(key("/",slash,chord),offer);
    assert.equal(key("0",{keypad:true,shift:true,plain:false},chord),true);
    assert.deepEqual(key("/",slash,chord),resize);
    assert.equal(key("0",{keypad:false,shift:true,plain:false},chord),false);
    assert.equal(key("Insert",{},chord),true);
    policy.reset(true);
    key("A");
    assert.deepEqual(key("/",slash,chord),offer);
    policy.reset();
    assert.deepEqual(key("/",slash,chord),resize);
});


test("holding a crossbar arrow repeats movement, not score edits", () => {
    const {policy,key}=fixture();
    assert.equal(key("Up",{repeat:true}),false);
    policy.setPointerStep(37);
    assert.equal(key("Up",{phase:"override",repeat:true}),true);
    assert.equal(policy.pitchStep(),37);
    assert.equal(key("Up"),true);
    assert.equal(key("Up",{repeat:true}),true);
    assert.equal(key("Up",{repeat:true}),true);
    assert.equal(policy.pitchStep(),39);
    assert.equal(key("Down",{repeat:true}),true);
    assert.equal(policy.pitchStep(),38);
    assert.equal(key("Down",{plain:false,shift:true,repeat:true}),false);
    assert.equal(key("Down",{plain:false,keypad:true,repeat:true}),false);
    assert.equal(policy.pitchStep(),38);
    assert.equal(key("5",{repeat:true}),true); // A held duration never writes again.
    assert.equal(key("5").notes[0].displayedStep,38);
    policy.setPointerStep(-35);
    assert.equal(key("Down",{repeat:true}),true);
    assert.equal(policy.pitchStep(),-35);
});

test("Speedy computer input admits keypad durations without borrowing row-only modifiers", () => {
    const {policy,key}=fixture();
    policy.setPointerStep(2);
    for (const [digit, denominator] of Object.entries({1:64,2:32,3:16,4:8,5:4,6:2,7:1,8:1})) {
        const numeric = key(digit,{keypad:true,plain:false});
        assert.equal(numeric.duration.denominator,denominator);
        assert.equal(numeric.notes[0].displayedStep,2);
        assert.deepEqual(numeric,key(digit));
    }
    const rowRest={ctrl:true,shift:true,plain:false,rowDigit:"7"};
    assert.equal(key("/",rowRest).kind,"rest");
    assert.equal(key("/",rowRest).duration.denominator,1);
    assert.equal(key("/",{...rowRest,keypad:true}),false);
    assert.equal(key("/",{keypad:true,plain:false}),false);
});

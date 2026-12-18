// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const ctx = vm.createContext({});
vm.runInContext(fs.readFileSync(require("node:path").join(__dirname, "sticky-articulation-policy.js"), "utf8"), ctx);
const {createStickyArticulation} = ctx.exports;

function fixture(open = true) {
    let active = "", seen = [], requests = [];
    const policy = createStickyArticulation({
        active: () => !!active,
        release() { seen.push(["release", active]); active = ""; },
        assignment(k) { return ({S:{kind:"articulation",code:"articStaccatoAbove"},
                                  E:{kind:"articulation",code:"articTenutoAbove"},
                                  F:{kind:"fermata",code:"fermataAbove"}})[k]; },
        acquire(code) { if (!code.startsWith("artic")) return false; seen.push(["acquire", code]); active = code; return true; },
        openChooser(id) { requests.push(id); return open; }
    });
    function key(extra = {}) {return policy.key({eligible:true,phase:"press",plain:true,keypad:false,key:"",...extra});}
    return {policy,key,seen,requests,active:()=>active};
}

test("trigger uses scoped two-stage activation and then explicitly releases", () => {
    const f = fixture();
    assert.equal(f.key({key:"S"}),false);
    assert.equal(f.key({isTrigger:true,phase:"override"}),true);
    assert.equal(f.key({key:"S"}),false);
    f.key({isTrigger:true});
    f.key({key:"S",phase:"override"});
    assert.equal(f.active(),"");
    assert.equal(f.key({key:"S"}),true);
    assert.equal(f.active(),"articStaccatoAbove");
    assert.equal(f.key({key:"E"}),false);
    assert.equal(f.key({isTrigger:true,repeat:true}),true);
    assert.equal(f.active(),"articStaccatoAbove");
    f.key({isTrigger:true});
    assert.deepEqual(f.seen,[["acquire","articStaccatoAbove"],["release","articStaccatoAbove"]]);
});

test("pressing Enter opens a chooser; cancellation and stale callback cannot write", () => {
    const f=fixture();
    f.key({isTrigger:true});
    f.key({key:"Return",phase:"override"});
    assert.deepEqual(f.requests,[]);
    f.key({key:"Return"});
    const old=f.requests[0];
    f.policy.cancelChooser(old);
    f.key({isTrigger:true});
    f.key({key:"Return"});
    assert.equal(f.policy.acceptChooser(old,"articTenutoAbove"),false);
    assert.equal(f.policy.acceptChooser(f.requests[1],"articTenutoAbove"),true);
    assert.equal(f.active(),"articTenutoAbove");
    f.policy.reset();
    assert.deepEqual(f.seen,[["acquire","articTenutoAbove"],["release","articTenutoAbove"]]);
});

test("invalid context, note keys, unsupported mark types, and unsuccessful chooser leave entry safe", () => {
    const f = fixture(false);
    assert.equal(f.key({isTrigger:true,eligible:false}),false);
    f.key({isTrigger:true});
    assert.equal(f.key({key:"1",keypad:true}),false);
    assert.equal(f.key({key:"F"}),true);
    assert.equal(f.active(),"");
    f.key({key:"Escape"});
    assert.equal(f.key({key:"S"}),false);
    f.key({isTrigger:true});
    f.key({key:"Return"});
    assert.equal(f.key({key:"S"}),false);
    assert.deepEqual(f.seen,[]);
});

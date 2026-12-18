// SPDX-License-Identifier: GPL-3.0-only
"use strict";

const fs = require("node:fs");
const path = require("node:path");

const profilePath = path.join(__dirname, "finale27-1.2.86.json");
const nativeWindowsPath = path.resolve(__dirname, "../../../../src/app/configs/data/shortcuts.json");

function rows(groups) {
    if (!Array.isArray(groups)) throw new TypeError("expected native shortcut scope groups");
    const result = [];
    for (const group of groups) {
        if (!group || typeof group.scope !== "string" || !group.scope || !Array.isArray(group.shortcuts))
            throw new TypeError("invalid native shortcut scope group");
        for (const item of group.shortcuts) {
            if (!item || typeof item.command !== "string" || !Array.isArray(item.sequences)
                || item.sequences.some(seq => typeof seq !== "string" || !seq.trim()))
                throw new TypeError("invalid native shortcut command");
            result.push({scope: group.scope, command: item.command, sequences: item.sequences});
        }
    }
    return result;
}

function sequenceRelation(primary, known) {
    if (primary === known) return "exact";
    // Native export uses a comma and space between chords. Do not split plain
    // comma keys, or claim to implement Qt's platform/layout normalizer.
    if (known.startsWith(primary + ", ") || primary.startsWith(known + ", ")) return "prefix";
    return null;
}

function audit(historicalPreset, stockOrSnapshot) {
    const source = rows(historicalPreset);
    const current = rows(stockOrSnapshot);
    return source.map(row => {
        const targets = current.filter(bound => bound.command === row.command && bound.scope === row.scope);
        const installed = targets.length === 1 ? targets[0].sequences : [];
        const collisions = [];
        for (const sequence of row.sequences) {
            for (const candidate of current) {
                if (candidate.command === row.command && candidate.scope === row.scope) continue;
                for (const other of candidate.sequences) {
                    const relation = sequenceRelation(sequence, other);
                    if (!relation) continue;
                    const candidateRows = current.filter(bound => bound.command === candidate.command && bound.scope === candidate.scope);
                    const replacements = source.filter(bound => bound.command === candidate.command && bound.scope === candidate.scope);
                    const wouldRemain = candidateRows.length !== 1 || replacements.length !== 1
                        || replacements[0].sequences.some(future => sequenceRelation(sequence, future));
                    collisions.push({sequence, other, relation, command: candidate.command,
                                     scope: candidate.scope, sameScope: candidate.scope === row.scope,
                                     preexisting: installed.includes(sequence), wouldRemainAfterWholeDelta: wouldRemain});
                }
            }
        }
        return {
            command: row.command, scope: row.scope, targetCount: targets.length,
            stockSequences: [...installed], historicalSequences: [...row.sequences],
            adds: row.sequences.filter(seq => !installed.includes(seq)),
            removes: installed.filter(seq => !row.sequences.includes(seq)),
            collisions
        };
    });
}

function read(pathname) {
    return JSON.parse(fs.readFileSync(pathname, "utf8").replace(/^\uFEFF/, ""));
}

if (require.main === module) {
    if (process.argv.length > 3) throw new Error("Usage: node audit.cjs [explicit read-only shortcut snapshot]");
    const asGiven = process.argv[2];
    const report = {
        input: asGiven ? "caller-supplied snapshot (not assumed complete)" : "built-in Windows defaults",
        profile: "historical data only; not installed, not applied and not full Finale parity",
        coverage: "PortableText literal equality and canonical chord prefixes only; runtime scope and keyboard layout not checked",
        actions: audit(read(profilePath), read(asGiven || nativeWindowsPath))
    };
    console.log(JSON.stringify(report, null, 2));
}
module.exports = {audit, read, profilePath, nativeWindowsPath};
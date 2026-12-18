# Historical Reprise Finale 27 profile data

The 1.2.86 file below remains unchanged for audit and provenance. The Finale 27 profile binds Num+9 to the generic unbound command **Triplet in selected duration**. It fits the triplet into the selected note or rest rather than using that duration for each subdivision; Ctrl+3 and the native tuplet preference remain unchanged. The source-stage 1.3 package uses `finale27-1.3.json`, with the same stable preset ID, with declarative native shortcut overrides. Besides the original keypad, undo and history changes, the current candidate assigns Alt+E to change the current enharmonic spelling, Alt+9 and Alt+Num+9 to the native custom tuplet dialog, Ctrl+Shift+9 to add a ninth, and Ctrl+Shift+M to the Mixer (F10 also stays available). Alt+Shift+M keeps multimeasure rests reachable in this preset. These aliases do not change the default MuseScore profile. In the 1.3.125 candidate, the Italian-profile octave convention is plain slash for an upper octave and Shift+slash for a lower octave (not beaming reset); keypad divide remains tied to the value-tie command. H and O toggle notation element visibility, Ctrl+R selects Repitch, Ctrl+L applies a system lock, and Ctrl+[ / Ctrl+] fit the whole page / width. This remaps the previously occupied character within this preset only. The stock accidentals, lyrics, percussion and shape-reset commands still exist. Italian ù is now a contextual plugin binding that splits or rejoins the beam, not a native preset row. Exact Windows Italian key events require interactive verification. This is not a general Finale key map, a direct import file for a user's native profile, or a claim that the new aliases have passed integrated typing/layout checks.

## Provenance and static conflict audit

`finale27-1.2.86.json` is the unchanged Reprise source preset from commit `9362e6e63b227e08572c9b54c35305d232fe81fe`, path `src/app/configs/data/shortcuts_finale27.json`, blob `1be38363b2c76f7206860efed9edffaad6679781`; originally added by `36ddf96d0d6d68fa800914a50f43d08701845c76`. It is not extracted from a Finale installation. Comparison uses Reprise 1.3.26 source `7eb72dd2` and the pinned framework `ec2eb0d5cb70a889fbd530856f4bfc3cca1b7aef`.

| Scope | Command | Built-in Windows | Historical Finale 27 option |
| --- | --- | --- | --- |
| NOTATION | Longa | `9`, `Num+9` | `9` only |
| NOTATION | Tie | `Alt++`, `T` | Add `Num+/` |
| NOTATION_SELECTION | Acciaccatura | `/`, `Num+/` | `/` only |
| NOTATION_SELECTION | Triplet | `Ctrl+3` | Add `Num+9` |

The two keypad reassignments need their paired removals; adding them alone leaves the original Longa and Acciaccatura claims across scopes. The existing top-row `9` also appears in tablature (fret 9), and `Ctrl+3` in text editing (advance 16th). Neither should be claimed in those scopes by the Reprise plugin. A static text match is not a claim that both commands execute, or that a user cannot have a distinct key, chord or layout.

From the repository root:

```powershell
node reprise/runtime/modules/finale-shortcuts/audit.cjs
node --test reprise/runtime/modules/finale-shortcuts/audit.test.cjs
```

With a caller-supplied native shortcut snapshot, pass it as the sole positional argument to `audit.cjs`. No app/profile files are discovered automatically. A file containing only saved differences is not a complete snapshot. The audit reports literal PortableText equality, canonical multi-chord prefixes, missing/duplicate targets, and whether a conflicting row also changes in the hypothetical complete four-row delta. It is not a reimplementation of Qt sequence normalization, platform layouts, scope precedence or user merge policy.

## What was policy, not preset data

In 1.2.86, `reprise/product/reprisepreset.cpp` used the named built-in entry (or a legacy setting) to gate product hooks, and selected it only through the then-existing Windows new-profile path. `cleftool.cpp` gated Ctrl+click copy, Metatools, playback-start/scrub and undo aliases; `finaleredo.h` preserved explicitly customized commands and recognized Qt prefix conflicts. Space and Shift+Space combined with pointer input were not native shortcut rows. `Ctrl+Y` for Redo and `Ctrl+Shift+Z` for History also lived outside the four rows; stock still assigns the latter to Redo. Stock Space has native transport, text, and navigation consumers. Stock Ctrl+0 and Ctrl+Left belong to zoom and cursor navigation outside an active tool. Speed Entry currently opts into its own local computer-keyboard mode; its inline `finaleProfile:true` is a tool option, not recognition of a named application-wide preset. Do not bind these hooks globally or enable fixed MIDI, copy or playback implicitly to mimic the name.

## Native provider baseline before the 1.3 side-by-side implementation

- `framework/shortcuts_v2/icommandshortcutsregister.h` exposes current/available preset reads and selection, but no provider registration. `CommandShortcutsRegister::availablePresets` delegates to configuration; `applyShortcutsDiff` reads a configured app-data path. `setCurrentPresetName` selects a string only, not a bundle provider.
- `CommandShortcutsRegister::importFromFile` copies over the active preset's user file before reload. `updateShortcuts` also persists a difference to that active file. Neither is isolated profile registration. `setAdditionalShortcuts` is an additive merge in the running register, not atomic replace/remove across overlapping scopes with named selection and clean restoration; do not treat it as a removal lease.
- The next minimal generic host contract should register a validated bundle-owned read-only delta under a stable namespaced ID and a localized label, independently from user overrides, and expose explicit selection only via stock Shortcuts UI. Evaluate Qt-normalized exact/prefix claims and real scope inheritance across the whole delta; never erase custom assignments. Save overrides per selected preset; disable or uninstall should fall back to another user-selected/stock preset without deleting the dormant overrides. A read-only effective active-ID/availability signal could then gate already scoped plugin actions, not a second global dispatcher.
- Acceptance gates: stock/custom untouched on install/update/disable, bundled Delta selected only explicitly, both keypad moves checked in a disposable Windows score with text/tab/inactive-tool cases, user prefixes respected, multiple windows synchronized, custom overrides retained after re-enable, and history/copy/Space/Speed Entry tested separately before any default migration. The existing **Go to Shortcuts** route is navigation only and does not apply the historical profile.
### Implemented preflight contract (not connected to the register)

The generic `namedpresetprovider.h/.cpp` seam can read a manifest's optional `shortcutPresets` list (up to four objects with `id`, `title`, and `asset`). The caller must pass the enabled registry winner and the already-approved installed canonical roots. The manifest URI, API version and contained JSON basename are checked; no script, untrusted or developer path, or additional permission is registered. Discovery returns only inert namespaced candidates, with at most 64 rows per 32 KiB asset. A row declares an existing `scope` and `command`, replacing only its PortableText sequences (an empty list unbinds). No aliases, registration actions, repeat flags or scope rewrites are accepted.

`previewNamedPreset` returns a new effective list in memory only for an explicitly selected, uniquely available `{ownerUri, localId}`. Optional stored overrides must carry the same ID; caller's native defaults and customized native profile are not mutated. The handover is inspected atomically: pre-existing exact aliases are retained, but a newly introduced Qt exact or multi-chord-prefix match (including a cross-scope claim until native policy can prove it safe) rejects the whole list. Unknown commands/scopes, a disabled provider, or a stale/duplicate selection give no preview. The caller should keep stock handling in that case, not write any selection. Changes are not published or persisted by this port.

This describes the earlier isolated preflight. The 1.3 source review now supplies a runtime registrar, guarded fresh-profile selection, qualified Shortcuts UI integration and separate persistence. These are awaiting the consolidated Windows build and acceptance. The native `NamedPresetProvider.*` fixtures exercise bounded discovery, policy + enable/disable, exact provider identity, conflicts, and non-mutation of an existing native shortcut file. When wiring this seam, the register will still need a canonical native-default snapshot, read-only authorized contribution enumeration, explicit selection UI, separate persistence for the selected provider's override file, and invalidation on a live disable/uninstall. Do not wire this through the existing import flow.

The companion override codec persists only a versioned state scoped to the exact `{ownerUri, localId}`. It preserves empty explicit unbindings, rejects malformed or foreign payloads, and is small enough for the native CAS settings port. Its fixture tests round-trip a separate settings file beside (without changing) native settings. This does not yet activate or route any preset at runtime.

### Deferred: Speedy Entry Ctrl+Right

The [Finale Windows keyboard reference](https://usermanuals.finalemusic.com/FinaleWin/Content/Finale/Keyboard_Shortcuts_and_Special_Mouse_Clicks.htm) distinguishes the position just beyond the last note/rest of the **same measure** from navigation to the next measure. Reprise intentionally does not bind this command for now (decision of December 18, 2026). Do not approximate it by moving to the next measure or by drawing a cursor over an editable last entry. Revisit only with a narrowly scoped non-editing position, tests for keyboard/MIDI, and explicit Left/Right and measure-boundary behavior.



### Windows physical number keys (Italian keyboard)

Keep the top row and the numeric keypad separate in review. The Italian
physical-key observation is from Finale 27 on a standard Italian layout;
do not infer the meaning of Shift+7 from the English shortcut table alone.

| Physical key | Simple Entry, standard layout | Speed Entry |
| --- | --- | --- |
| Top-row 7 | Adds the octave above the selected note on the verified Italian layout | Whole-note duration; the crossbar supplies pitch in computer entry |
| Top-row Shift+7 (types slash) | Adds the octave below on that layout | Same whole-note duration on that layout |
| Keypad 1-8, Num Lock on | Chooses 64th through breve | Chooses 64th through breve, including held and fixed MIDI |
| Keypad divide | Tie to the next note in the Finale 27 preset | Not a duration alias; retain the separately resolved edit |
| Top-row Ctrl+Shift+1-7 | Not Speed Entry while Simple is active | Explicit rest duration, not a keypad chord |
| Keypad Shift+0 | Not the Speed Entry insert toggle in Simple | Toggles insert mode |
| Keypad 9 | Triplet fitting the selected duration in the Finale 27 preset | Not a duration alias; do not infer Finale's physical-key behavior for 9 from the ambiguous manual table |

Reprise's optional Simple Entry laptop layer uses plain top-row 0-8 to
choose durations instead; it does not change the Speed Entry rules.
The scoped host reports physical origin; the plugin decides the editing
operation. See the [MakeMusic Speedy guide](https://usermanuals.finalemusic.com/FinaleWin/Content/Finale/Speedy_Entry.htm)
for numeric-keypad entry. Test with the application focused on the score,
Num Lock on, and in an isolated profile. Physical MIDI requires a separate
end-to-end check with a compatible device.

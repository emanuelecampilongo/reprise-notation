# Reprise toolbar parity: extension contribution proposal

Reference: Reprise 1.2.86, commit 9362e6e63b, product ToolPanel.qml and
share/locale/reprise_it.ts. The bundle declares the generic label and compact
contributions described below; visual behavior is subject to host integration
and app testing. Toolbar groups remain a separate proposal.

## Implementable in the bundle today

The Reprise bundle declares icon masks, ordered actions, toolbar visibility
and tool-state conditions. Keep Selection as the new first button, then
Clef, Meter, Key, Speed Entry, Smart Shape, Articulations, Expressions and
Repeats. The eight music masks already use the 1.2.86 glyphs and decoration
geometry. These PNGs carry only white ink and alpha; the host applies the
active theme. Articulations needs a slightly wider square canvas because the
old tight crop clipped the right edge of the fermata. Do not change the
other approved symbols. The bundle should retain its independent toolbar.

## Runtime labels

The current framework registers each extension action title using
TranslatableString::untranslatable. The native toolbar reads that command
title and its overflow copies the same title. Neither path consumes bundle
translations. Do not replace the canonical string with Italian in the
packaged manifest; it would affect all UI languages, and changing language
would not restore it.

Generic bundle contribution: optional toolbarLabels rows, each
{ code, locale, text }. Resolve the exact canonical enabled bundle/action
pair, use the application's effective UI language (not OS locale), try its
canonical tag then language subtag, then use the action title. Refresh on app
language change, including the open overflow menu, accessible names and tooltips.
Use this contribution for toolbar presentation only to avoid rewriting
stock command metadata or hidden action identifiers. Validate action code
against the declaring bundle's visible toolbar actions; canonical locale,
trimmed bounded plain text, and unique normalized code/locale pairs.
Duplicates, invalid fields or inapplicable actions must fall back to the
ordinary title, without affecting dispatch. Do not load arbitrary scripts
or translator files.

| Action | English | Italian |
| --- | --- | --- |
| normal-mode | Selection | Seleziona |
| clef-picker-choose | Clef | Chiave |
| meter-picker-choose | Meter | Metro |
| key-picker-choose | Key | Tonalità |
| speed-entry-computer-keyboard-toolbar | Speed Entry | Speed Entry |
| smart-slur-toggle | Smart Shape | Smart Shape |
| metatools-articulations | Articulations | Articolazioni |
| metatools-expressions | Expressions | Espressioni |
| volta-picker-choose | Repeats | Ripetizioni |

## Compact stacked presentation

The existing toolbarLayout contribution accepts precisely one
{ style: "stacked" } row. The host chooses row height, edge inset, button
content box, label metrics and loader width; changing the PNG cannot
restore any of those dimensions or provide a separator. A PNG also
cannot represent a real separator without creating fake actions, so avoid
that workaround.

The bundle requests an optional bounded density of "compact" on its stacked
toolbar. A separate proposal for toolbarGroup rows { code, group } would let
the plugin choose groups by order (Selection plus Clef/Meter/Key; Speed
Entry; remaining tools). No toolbarGroup records are emitted in this batch.
The native compact profile can target 51 logical px total, 49 px buttons,
44 px minimum width, label width plus 14 px where wider, 11 px label,
44×28 logical px artwork viewport, 2 px internal spacing and 6 px row
edge inset. Theme owns ink, native focus and highlight. Use 1×32 px
passive dividers only between adjacent nonempty visible groups. The
ordinary/native-extension profile and native dock sizes are unchanged.

Overflow must include separators in measured visible-prefix geometry,
never display trailing/orphan separators, preserve unmodified command order
and keep the stock menu navigation. Group boundaries never commandeer a
navigation index; a hidden group and a disabled bundle contribute no items.
A mixed extension row with conflicting profiles should use the existing
standard density, not let one plugin resize unrelated tools. No Reprise IDs,
feature logic, translations or bespoke QML are built into the host.

Acceptance: switch IT/EN in one install, check EN fallback for incomplete
locale, verify original button order, theme/checked-state/mouse/keyboard
behavior, hide individual groups and the entire Reprise bar, disable the
plugin, and check direct versus overflow actions at normal and narrow widths.
Confirm the unrelated native toolbar keeps its existing dimensions throughout.

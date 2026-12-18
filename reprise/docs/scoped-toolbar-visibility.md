# Toolbar visibility owned by an extension

The optional app-shell interface filters existing toolbar items by enabled manifest URI and action code. It does not change action registration, menu items, key bindings, toolbar order or tool activation. The score-editing toolbar and overflow use the same filtered list. The stock toolbar in review-only windows is unchanged.

The bridge reads an optional `hiddenToolbarActions` map from each enabled authorized bundle's existing preferences. The keys are action codes in that same bundle; only an exact Boolean true hides a declared toolbar item. Missing or invalid settings leave it visible. No new script capability or trust is added. Successful scoped preference writes refresh the editing toolbar, without rebuilding native commands.

## Speed Entry

Enable the existing Speed Entry extension, then open a score. The new **Speed Entry** toolbar button arms the same computer-keyboard workflow as **Extensions > Speed Entry: computer keyboard**. It does not enable MIDI or arm the tool automatically. The experimental **Keyboard Entry Pilot** remains a separate menu item.

1. In **Extensions > Configure Speed Entry toolbar**, turn **Show Speed Entry in the toolbar** off and choose **Apply**.
2. Check that Speed Entry disappears, including from the overflow menu in a narrow window, and other items and Undo remain unchanged.
3. Choose **Extensions > Speed Entry: computer keyboard**. It should arm the same tool while the button is hidden. In regular Note Input on supported Windows profiles, use the historical keys as described in the pilot guide.
4. Reopen the score or restart and check that the button stays hidden. Turn it back on in the same editor; it should reappear without restarting, and still toggle the same tool.

## Articulation and Expression Metatools

Use **Extensions > Configure Metatools**. The two checkboxes under **Toolbar and tools** save immediately and independently. They hide the corresponding toolbar and overflow items, not the commands under **Extensions**, the separate Expressions picker or their assigned keys. The assignment editor remains separate; saving or restoring assignments does not change toolbar visibility.

Test with both visible, then hide one at a time. Verify each other action and Undo remain available, including at a narrow window width; arm a hidden Metatool from **Extensions** and use one existing assigned key. Restart, confirm the hidden state, then show the button again from **Configure Metatools**.

This is not the historical master switch or a centralized list of all Reprise toolbar buttons; other bundles have not yet added controls.
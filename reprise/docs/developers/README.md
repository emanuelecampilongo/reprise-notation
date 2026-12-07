# Developing for Reprise Notation

Reprise uses the extension system inherited from MuseScore Studio. For third-party extensions, use the [upstream extension documentation](../../../docs/README.md) and [upstream plugin guides](https://handbook.musescore.org/). The Reprise toolbar itself is a built-in module. Its internal Qt and C++ interfaces are not an additional public JavaScript API.

## A minimal external macro

Give your extension its own URI, rather than a URI under `extension://reprise/`. This example illustrates the API 2 manifest format and uses the upstream `api.log` service. Keep the two files in the same folder and use the extension tooling appropriate to the host version. The example writes a log message; it does not change a score or use a network service.

`manifest.json`:

```json
{
  "uri": "extension://example/reprise-hello",
  "type": "macros",
  "title": "Hello Reprise",
  "apiversion": 2,
  "actions": [
    {
      "code": "hello",
      "title": "Hello Reprise",
      "show_on_appmenu": true,
      "path": "main.js"
    }
  ]
}
```

`main.js`:

```js
function main() {
    api.log.info("Hello from a Reprise extension");
}
```

Test visibility and execution using a separate profile (`--user-data-dir`). An upstream API present in the source is not necessarily exposed in every host version or build. Check the documented API contract and test inside the version you support.

## Reprise native integration

| Interface | Role in Reprise |
| --- | --- |
| `INotationViewInputHookProvider` / `INotationViewInputHook` | Registers per-view gesture handlers and receives eligible input and cancellation events. |
| `INotationToolPanelProvider` | Supplies the toolbar and side panel QML and manages visibility. |
| `IPreferencesPageProvider` | Contributes the Reprise Preferences page, its label and icon. |
| `IPaletteVisibilityFilter` | Filters inherited palette display, including search, without deleting symbols or editing the score. |
| `Transpose::transpose` with an explicit selection and filter | Lets the key tool transpose a caller-defined range within the native undo transaction. |

The [product module](../../product/repriseproductmodule.cpp) wires these contributions together. The installed [product bundle](../../runtime/modules/product/) lives under `extensions/reprise-product`; its QML imports the built-in `Reprise.Product` module, which supplies the toolbar, editing and preference models. A separate extension cannot obtain those contracts by copying the product manifest.

For example, the UI activates Smart Shape through its internal model, rather than creating a slur directly:

```qml
import QtQuick
import Muse.UiComponents
import Reprise.Product as Reprise

FlatButton {
    text: "Smart Shape"
    visible: tool.smartButtonEnabled
    onClicked: tool.toggleSmart()

    Reprise.ClefToolModel {
        id: tool
        Component.onCompleted: init()
    }
}
```

See the actual [ToolPanel](../../runtime/modules/product/ToolPanel.qml) for the full contribution. The per-view handler validates the score and anchors; the native operation owns the musical result and undo transaction. Preview rendering is separate from the score edit. Favorites, groups and visibility live in the user profile.

## Experimental bridge

The [Smart Slur prototype](../../runtime/modules/smart-slur/) demonstrates staged pointer handling through a first-party development bridge. Its API, `MuseApi.RepriseTools.toggle(script)`, is restricted to the explicitly authorized prototype bundle in bridge-enabled development builds. It is not a public extension API and is not the implementation of the production toolbar's Smart Shape tool.

For public extension changes, document available versions, expected inputs, errors, changes to the score, and the effect on Undo. Verify examples in an independently installed extension before claiming public support.

# Reprise Notation architecture

Reprise Notation is a derivative of MuseScore Studio 5. The public source pins the Muse framework and dependencies through Git submodules.

- [Product module](../product/): registers the Reprise toolbar, Preferences page and product settings; connects the installed QML bundle to the native host.
- [Product bundle and score operations](../runtime/modules/product/): contains the UI for the toolbar and editors, gesture logic, tool catalogues and score-editing operations.
- [Host interfaces](developers/#reprise-native-integration): keep built-in workflow integration separate from score semantics. The native engraving and notation engines still own layout, score data and Undo.
- [Experimental Smart Slur bridge](../bridge/): a separate development prototype, not a requirement for the production Smart Shape tool, and not a supported API for third-party extensions.

The app uses its own profile, Windows identity, application icon and document icons. It keeps the native score formats. A clean profile starts in the dark theme with the orange accent; existing stored theme values are not migrated. The installed English UI uses the source strings; the Italian catalogue translates Reprise additions.

When merging changes from upstream, preserve the provider boundaries and delegate musical edits to native operations. Keep workspace and build artifacts outside the source tree. See the [developer guide](developers/) and [build notes](../../buildscripts/packaging/Windows/REPRISE-DISTRIBUTION.md).

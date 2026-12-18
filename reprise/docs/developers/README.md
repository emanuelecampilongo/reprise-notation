# Reprise Notation developer guide

Reprise extends MuseScore Studio through generic APIs. The plugin decides how to use them to implement the Finale-inspired tools, gestures, and preferences. This guide uses JavaScript and QML, from a first toolbar action through individual methods and their failure cases.

## Contents

1. **[Get started: architecture and toolbar](getting-started.md)** — Add a labelled action without editing a native toolbar.
2. **[Worked examples for callable APIs](callable-examples.md)** — Use real manifest, JavaScript and QML example code.
3. **[How-to guides](workshops.md)** — Work through an undoable edit, transactional preferences, an input policy and a file reader.
4. **[Concepts](concepts.md)** — Understand which work belongs to the plugin, when an edit is authorized, and how the reader connects to native import.
5. **[API reference](public-api.md)** — Find the callable module and its context. Look up [method contracts](method-reference.md) and the [source signature index](api-index.md).
6. **[Build and verification](review-build.md)** — Compile on Windows and check how the installed bundle behaves.

Only `MuseApi.NotationGestures` is exposed as an importable Reprise JavaScript module. Objects supplied to callbacks or forms are available only in those contexts. Check the API reference before using an example in a different bundle.

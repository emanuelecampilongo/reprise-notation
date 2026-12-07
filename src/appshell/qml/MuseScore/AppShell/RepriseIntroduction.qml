// SPDX-License-Identifier: GPL-3.0-only

import QtQuick
import Muse.Ui

QtObject {
    readonly property string description: qsTrc("reprise/about",
        "<p><b>Reprise Notation</b> is an independent notation app based on MuseScore Studio. It brings configurable, Finale-inspired workflows to score editing. It extends the MuseScore core only where needed and keeps optional tools in a plug-in, making it easier to follow upstream updates.</p>")

    readonly property string text: qsTrc("reprise/about",
        "Reprise Notation is a music notation app based on MuseScore Studio, with configurable, Finale-inspired workflows.\n\nIt extends the core only where the public plug-in APIs do not provide the necessary integration points. Optional tools stay in a plug-in.")
}

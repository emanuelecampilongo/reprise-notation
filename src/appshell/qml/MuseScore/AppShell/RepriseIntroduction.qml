// SPDX-License-Identifier: GPL-3.0-only

import QtQuick
import Muse.Ui

QtObject {
    readonly property string description: qsTrc("reprise/about",
        "<p><b>Reprise Notation</b> è un'app di notazione musicale pensata per portare flussi di lavoro configurabili in stile Finale all'interno dell'ecosistema MuseScore. Il codice nasce come fork di MuseScore Studio con un obiettivo preciso: estendere il <i>core</i> del programma solo lo stretto indispensabile per abilitare plugin che le attuali API pubbliche non permettono di creare. Ridurre al minimo le modifiche al codice principale garantisce che Reprise Notation possa aggiornarsi facilmente di pari passo con l'evoluzione di MuseScore.</p>")

    readonly property string text: qsTrc("reprise/about",
        "Reprise Notation è un’applicazione di notazione basata su MuseScore Studio, progettata per offrire flussi di lavoro configurabili, anche ispirati a Finale.\n\nAvremmo voluto distribuirla come semplice plugin, ma le API pubbliche di MuseScore oggi non espongono tutti i punti necessari. Reprise estende quindi il core nei punti indispensabili e mantiene le funzioni opzionali in un plugin.")
}

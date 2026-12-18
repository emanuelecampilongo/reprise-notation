// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "catalog.js" as Catalog

Item {
    id: root
    required property var storage
    signal finished(bool applied)
    property string languageTag: Qt.locale().name
    property bool immediateChoice: false
    readonly property string bundleDialogTitle: textFor("Smart Shape")
    readonly property var italian: ({
        "Smart Shape": "Smart Shape: scegli una forma",
        "Slur": "Legatura di frase",
        "Crescendo hairpin": "Forcella di crescendo",
        "Diminuendo hairpin": "Forcella di diminuendo",
        "Crescendo line": "Linea di crescendo",
        "Diminuendo line": "Linea di diminuendo",
        "Trill line": "Linea di trillo",
        "Up prall line": "Linea con prall ascendente",
        "Down prall line": "Linea con prall discendente",
        "Prall prall line": "Linea con doppio prall",
        "Pedal line": "Linea del pedale",
        "Guitar vibrato": "Vibrato per chitarra",
        "Glissando": "Glissando",
        "Pedal with asterisk": "Pedale con asterisco",
        "Pedal with straight hooks": "Pedale con ganci dritti",
        "Pedal with angled end": "Pedale con gancio finale inclinato",
        "Pedal with two angled hooks": "Pedale con due ganci inclinati",
        "Pedal with angled start": "Pedale con gancio iniziale inclinato",
        "Wide guitar vibrato": "Vibrato ampio per chitarra",
        "Sawtooth vibrato": "Vibrato a dente di sega",
        "Wide sawtooth vibrato": "Vibrato ampio a dente di sega",
        "Wavy glissando": "Glissando ondulato",
        "Let ring": "Lascia risuonare",
        "Staff line": "Linea di pentagramma",
        "System line": "Linea di accollatura",
        "Line": "Linea",
        "Right arrow": "Freccia a destra",
        "Left arrow": "Freccia a sinistra",
        "Barré line": "Linea di barré",
        "Choose a shape. In the score, double-click, hold the second click, and drag to the end.": "Scegli una forma. Nella partitura, fai doppio clic e tieni premuto al secondo clic, poi trascina fino al punto finale.",
        "Favorites": "Preferiti",
        "Hide more shapes": "Nascondi altre forme",
        "More": "Altro",
        "Show or hide shapes outside Favorites": "Mostra o nascondi le forme che non sono nei Preferiti",
        "Move earlier": "Sposta prima",
        "Move the selected shape earlier in Favorites. Use shape saves the order.": "Sposta la forma selezionata prima nell’ordine dei Preferiti. Usa forma salva l’ordine.",
        "Move later": "Sposta dopo",
        "Move the selected shape later in Favorites. Use shape saves the order.": "Sposta la forma selezionata dopo nell’ordine dei Preferiti. Usa forma salva l’ordine.",
        "%1 of %2": "%1 di %2",
        "Favorite %1 of %2": "Preferito %1 di %2",
        "More shapes": "Altre forme",
        "The shape or Favorites changed elsewhere. Choose again.": "La forma o i Preferiti sono stati modificati altrove. Ripeti la scelta.",
        "Move to More": "Sposta in Altre forme",
        "Add to Favorites": "Aggiungi ai Preferiti",
        "Cancel": "Annulla",
        "Use shape": "Usa forma"
    })
    function textFor(text) {
        return /^it(?:[-_]|$)/i.test(languageTag) && Object.prototype.hasOwnProperty.call(italian, text)
                ? italian[text] : text;
    }
    property var favorites: []
    property string draggedFavorite: ""
    property string dropFavoriteId: ""
    property string chosen: ""
    property bool showMore: false
    readonly property bool compact: width < 360
    property bool failed: false
    property var base: ({})
    property string revision: ""
    readonly property int chosenFavoriteIndex: favorites.indexOf(chosen)
    implicitWidth: 475
    implicitHeight: 470

    function reload() {
        const snapshot = storage.read();
        base = snapshot.value || ({});
        revision = snapshot.revision;
        favorites = Catalog.cleanFavorites(base.smartShapeFavorites);
        chosen = Catalog.choice(base);
    }
    Component.onCompleted: reload()

    function labelFor(id) {
        switch (id) {
        case "slur": return root.textFor("Slur");
        case "crescendo": return root.textFor("Crescendo hairpin");
        case "diminuendo": return root.textFor("Diminuendo hairpin");
        case "crescendo-line": return root.textFor("Crescendo line");
        case "diminuendo-line": return root.textFor("Diminuendo line");
        case "octave-above": return root.textFor("8va");
        case "octave-below": return root.textFor("8vb");
        case "fifteenth-above": return root.textFor("15ma");
        case "fifteenth-below": return root.textFor("15mb");
        case "twenty-second-above": return root.textFor("22ma");
        case "twenty-second-below": return root.textFor("22mb");
        case "trill": return root.textFor("Trill line");
        case "up-prall": return root.textFor("Up prall line");
        case "down-prall": return root.textFor("Down prall line");
        case "prall-prall": return root.textFor("Prall prall line");
        case "pedal": return root.textFor("Pedal line");
        case "guitar-vibrato": return root.textFor("Guitar vibrato");
        case "glissando": return root.textFor("Glissando");
        case "pedal-star": return root.textFor("Pedal with asterisk");
        case "pedal-hooks": return root.textFor("Pedal with straight hooks");
        case "pedal-end-angle": return root.textFor("Pedal with angled end");
        case "pedal-angles": return root.textFor("Pedal with two angled hooks");
        case "pedal-start-angle": return root.textFor("Pedal with angled start");
        case "guitar-vibrato-wide": return root.textFor("Wide guitar vibrato");
        case "sawtooth-vibrato": return root.textFor("Sawtooth vibrato");
        case "sawtooth-vibrato-wide": return root.textFor("Wide sawtooth vibrato");
        case "wavy-glissando": return root.textFor("Wavy glissando");
        case "let-ring": return root.textFor("Let ring");
        case "palm-mute": return root.textFor("Palm mute");
        case "staff-line": return root.textFor("Staff line");
        case "system-line": return root.textFor("System line");
        case "plain-line": return root.textFor("Line");
        case "right-arrow": return root.textFor("Right arrow");
        case "left-arrow": return root.textFor("Left arrow");
        case "barre-line": return root.textFor("Barré line");
        case "ritardando": return root.textFor("Ritardando");
        case "rallentando": return root.textFor("Rallentando");
        case "accelerando": return root.textFor("Accelerando");
        case "allargando": return root.textFor("Allargando");
        case "calando": return root.textFor("Calando");
        case "lentando": return root.textFor("Lentando");
        case "morendo": return root.textFor("Morendo");
        case "precipitando": return root.textFor("Precipitando");
        case "smorzando": return root.textFor("Smorzando");
        case "sostenuto": return root.textFor("Sostenuto");
        case "stringendo": return root.textFor("Stringendo");
        }
        return "";
    }

    function selectShape(id) {
        chosen = id;
        if (immediateChoice) acceptSelection();
    }
    function flipFavorite(id) {
        const next = favorites.slice();
        const index = next.indexOf(id);
        if (index >= 0) next.splice(index, 1);
        else next.push(id);
        favorites = next;
        if (immediateChoice) acceptSelection();
    }
    function moveChosenFavorite(step) {
        const to = chosenFavoriteIndex + step;
        if ((step !== -1 && step !== 1) || chosenFavoriteIndex < 0 || to < 0 || to >= favorites.length)
            return;
        favorites = Catalog.moveFavorite(favorites, chosen, step);
        failed = false;
        if (immediateChoice) acceptSelection();
        Qt.callLater(keepFavoriteInView);
    }
    function revealCurrentSection() {
        const view = scoreShapes.contentItem;
        if (!view) return;
        const top = view.originY;
        const maxY = Math.max(top, top + view.contentHeight - view.height);
        view.contentY = root.showMore
                ? Math.max(top, Math.min(maxY, moreShapesHeading.mapToItem(view.contentItem, 0, 0).y)) : top;
    }

    function favoriteAt(origin, x, y) {
        const point = origin.mapToItem(scoreShapes, x, y);
        if (!scoreShapes.contains(point)) return "";
        for (let i = 0; i < favoriteRepeater.count; ++i) {
            const cell = favoriteRepeater.itemAt(i);
            if (cell && cell.contains(origin.mapToItem(cell, x, y))) return cell.shapeId;
        }
        return "";
    }
    function dropFavorite(id, destination) {
        const next = Catalog.placeFavorite(favorites, id, destination);
        if (next.indexOf(id) === favorites.indexOf(id)) return;
        chosen = id;
        favorites = next;
        failed = false;
        if (immediateChoice) acceptSelection();
        Qt.callLater(keepFavoriteInView);
    }
    function keepFavoriteInView() {
        const choice = favoriteRepeater.itemAt(chosenFavoriteIndex);
        const view = scoreShapes.contentItem;
        if (!choice || !view)
            return;
        const y = choice.mapToItem(view.contentItem, 0, 0).y;
        if (y < view.contentY)
            view.contentY = y;
        else if (y + choice.height > view.contentY + view.height)
            view.contentY = Math.min(view.contentHeight - view.height, y + choice.height - view.height);
    }
    function acceptSelection() {
        if (!Catalog.supported(chosen)) return;
        const next = Object.assign({}, base);
        next.smartShapeChoice = chosen;
        next.smartShapeFavorites = favorites;
        if (storage.compareAndSet(revision, next)) {
            if (immediateChoice) reload();
            else finished(true);
        } else {
            reload();
            failed = true;
        }
    }

    ColumnLayout {
        anchors.fill: parent
        Label {
            text: root.textFor("Choose a shape. In the score, double-click, hold the second click, and drag to the end.")
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        RowLayout {
            Label {
                text: root.textFor("Favorites")
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            Button {
                id: more
                objectName: "smartShapeMore"
                text: root.showMore ? root.textFor("Hide more shapes") : root.textFor("More")
                Accessible.description: root.textFor("Show or hide shapes outside Favorites")
                onClicked: {
                    root.showMore = !root.showMore;
                    Qt.callLater(root.revealCurrentSection);
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: root.favorites.length > 1

            Button {
                id: earlier
                objectName: "favoriteEarlier"
                enabled: root.chosenFavoriteIndex > 0
                text: root.textFor("Move earlier")
                Accessible.description: root.textFor("Move the selected shape earlier in Favorites. Use shape saves the order.")
                onClicked: {
                    const focused = activeFocus;
                    root.moveChosenFavorite(-1);
                    if (focused && !enabled)
                        later.forceActiveFocus();
                }
            }
            Button {
                id: later
                objectName: "favoriteLater"
                enabled: root.chosenFavoriteIndex >= 0 && root.chosenFavoriteIndex < root.favorites.length - 1
                text: root.textFor("Move later")
                Accessible.description: root.textFor("Move the selected shape later in Favorites. Use shape saves the order.")
                onClicked: {
                    const focused = activeFocus;
                    root.moveChosenFavorite(1);
                    if (focused && !enabled)
                        earlier.forceActiveFocus();
                }
            }
            Label {
                objectName: "favoritePosition"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                visible: root.chosenFavoriteIndex >= 0
                text: root.textFor("%1 of %2").arg(root.chosenFavoriteIndex + 1).arg(root.favorites.length)
                Accessible.name: root.textFor("Favorite %1 of %2").arg(root.chosenFavoriteIndex + 1).arg(root.favorites.length)
            }
        }
        ScrollView {
            id: scoreShapes
            objectName: "smartShapeScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                width: scoreShapes.availableWidth
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.compact ? 1 : 2
                    Repeater {
                        id: favoriteRepeater
                        model: root.favorites
                        delegate: RowLayout {
                            id: cell
                            required property string modelData
                            readonly property string shapeId: modelData
                            Layout.fillWidth: true
                            spacing: 0

                            Rectangle {
                                Layout.preferredWidth: 29
                                Layout.fillHeight: true
                                color: root.draggedFavorite && root.dropFavoriteId === cell.shapeId
                                       ? shape.palette.highlight : "transparent"
                                Label {
                                    anchors.centerIn: parent
                                    text: "\u2195"
                                    color: grip.pressed ? shape.palette.highlightedText : shape.palette.buttonText
                                }
                                MouseArea {
                                    id: grip
                                    objectName: "favoriteGrip_" + cell.shapeId
                                    anchors.fill: parent
                                    preventStealing: pressed
                                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                    property point start
                                    onPressed: mouse => {
                                        start = Qt.point(mouse.x, mouse.y);
                                        root.draggedFavorite = "";
                                        root.dropFavoriteId = "";
                                    }
                                    onPositionChanged: mouse => {
                                        if (!pressed) return;
                                        if (!root.draggedFavorite
                                            && Math.abs(mouse.x - start.x) + Math.abs(mouse.y - start.y) < 8) return;
                                        root.draggedFavorite = cell.shapeId;
                                        root.dropFavoriteId = root.favoriteAt(grip, mouse.x, mouse.y);
                                    }
                                    onReleased: mouse => {
                                        const destination = root.draggedFavorite ? root.favoriteAt(grip, mouse.x, mouse.y) : "";
                                        const id = cell.shapeId;
                                        root.draggedFavorite = "";
                                        root.dropFavoriteId = "";
                                        if (destination)
                                            root.dropFavorite(id, destination);
                                    }
                                    onCanceled: {
                                        root.draggedFavorite = "";
                                        root.dropFavoriteId = "";
                                    }
                                }
                            }
                            RadioButton {
                                id: shape
                                objectName: "favorite_" + cell.shapeId
                                Layout.fillWidth: true
                                text: root.labelFor(cell.shapeId)
                                checked: root.chosen === cell.shapeId
                                ShapePreview {
                                    visible: root.immediateChoice
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    shapeId: cell.shapeId
                                    ink: shape.palette.buttonText
                                }
                                rightPadding: root.immediateChoice ? 44 : 0
                                onClicked: root.selectShape(cell.shapeId)
                            }
                        }
                    }
                }
                Label {
                    id: moreShapesHeading
                    visible: root.showMore
                    text: root.textFor("More shapes")
                    font.bold: true
                }
                GridLayout {
                    visible: root.showMore
                    Layout.fillWidth: true
                    columns: root.compact ? 1 : 2
                    Repeater {
                        model: root.showMore ? Catalog.other(root.favorites) : []
                        delegate: RadioButton {
                            required property string modelData
                            objectName: "more_" + modelData
                            Layout.fillWidth: true
                            text: root.labelFor(modelData)
                            checked: root.chosen === modelData
                            onClicked: root.selectShape(modelData)
                        }
                    }
                }
            }
        }
        Label {
            visible: root.failed
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.textFor("The shape or Favorites changed elsewhere. Choose again.")
        }
        RowLayout {
            Button {
                enabled: Catalog.supported(root.chosen)
                text: root.favorites.indexOf(root.chosen) >= 0 ? root.textFor("Move to More") : root.textFor("Add to Favorites")
                onClicked: root.flipFavorite(root.chosen)
            }
            Item { Layout.fillWidth: true }
            Button { objectName: "smartShapeCancel"; visible: !root.immediateChoice; text: root.textFor("Cancel"); onClicked: root.finished(false) }
            Button {
                objectName: "smartShapeUse"
                visible: !root.immediateChoice
                text: root.textFor("Use shape")
                enabled: Catalog.supported(root.chosen)
                onClicked: root.acceptSelection()
            }
        }
    }
}

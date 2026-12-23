// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Metatools

Item {
    width: 500
    height: 300
    QtObject {
        id: port
        property int writes: 0
        property bool mutableTarget: true
        property string requested: ""
        property var selected: ({})
        function canApplySelectedMark() { return !selected.selected }
        function selectedTempoInfo() { return selected }
        function tempoBpmLimits(beat) { return { minimum: 5, maximum: 999 } }
        function insertSelectedTempo(beat, bpm, caption, right) {
            writes++
            requested = beat + ":" + bpm + ":" + caption + ":" + right
            return true
        }
        function insertSelectedTempoRestoration(mode, caption) {
            writes++
            requested = "restore:" + mode + ":" + caption
            return true
        }
        function changeSelectedTempo(bpm) {
            writes++
            requested = "edit:" + bpm
            return true
        }
        function applySelectedMark(kind, code) {
            writes++
            requested = kind + ":" + code
            return mutableTarget
        }
    }
    QtObject {
        id: settings
        property var saved: ({})
        property int generation: 0
        function read() { return {revision: String(generation), value: saved} }
        function compareAndSet(revision, value) {
            if (revision !== String(generation)) return false
            saved = value
            ++generation
            return true
        }
    }
    Metatools.ExpressionsPicker { id: picker; anchors.fill: parent; scoreEdits: port; storage: settings; notationFontSource: Qt.resolvedUrl("../../../../../fonts/leland/Leland.otf") }
    Loader { id: editLoader; anchors.fill: parent }
    Component {
        id: existingEditor
        Metatools.ExpressionsPicker { scoreEdits: port; storage: ({}); notationFontSource: Qt.resolvedUrl("../../../../../fonts/leland/Leland.otf") }
    }
    SignalSpy { id: done; target: picker; signalName: "finished" }
    TestCase {
        name: "HistoricalExpressionsPicker"
        when: windowShown
        function chooseTempo(index) {
            const tile = findChild(picker, "expressionTempo_" + index)
            verify(tile && tile.visible)
            tile.clicked(null)
        }

        function test_collapsedSectionReleasesTilesAndKeepsOtherSections() {
            const header = findChild(picker, "expressionSection_dynamic")
            const tiles = findChild(picker, "expressionPrimaryTiles_dynamic")
            const tempo = findChild(picker, "expressionPrimaryTiles_tempo")
            verify(header && tiles && tempo && tiles.count > 0 && tempo.count > 0)
            const beforeWrites = port.writes
            const tempoCount = tempo.count
            const order = Array.from({length: tiles.count}, (_, i) => tiles.itemAt(i).objectName)
            header.clicked(null)
            tryCompare(tiles, "count", 0)
            verify(!tiles.itemAt(0))
            compare(tempo.count, tempoCount)
            header.clicked(null)
            tryCompare(tiles, "count", order.length)
            compare(Array.from({length: tiles.count}, (_, i) => tiles.itemAt(i).objectName), order)
            compare(port.writes, beforeWrites)
        }

        function test_sectionsStartOpenAndMoreDoesNotReplaceGrid() {
            verify(findChild(picker, "dynamic_sfz").visible)
            verify(findChild(picker, "expression_cantabile").visible)
            verify(findChild(picker, "expressionTempo_0").visible)
            for (const [key, name] of [["dynamic", "dynamic_pppp"], ["expressionText", "expressionPlayback_distortion"]]) {
                const more = findChild(picker, "expressionMore_" + key)
                const popup = findChild(picker, "expressionMorePopup_" + key)
                verify(more && popup)
                more.clicked(null)
                tryCompare(popup, "isOpened", true)
                verify(findChild(picker, name).visible)
                verify(findChild(picker, "expressionTempo_0").visible)
                more.clicked(null)
                tryCompare(popup, "isOpened", false)
            }
        }

        function test_agogicMarkIsWrittenTextWithoutPlaybackTempo() {
            const tile = findChild(picker, "expressionAgogic_rall.")
            verify(tile && tile.visible)
            tile.clicked(null)
            verify(!findChild(picker, "expressionBpm").visible)
            findChild(picker, "dynamicsApply").clicked(null)
            compare(port.requested, "expressionText:rall.")
        }

        function test_playbackTemplatesUseNativeMarkKindsWithoutBpm() {
            const original = picker.languageTag
            picker.languageTag = "en_US"
            const okay = findChild(picker, "dynamicsApply")
            const bpm = findChild(picker, "expressionBpm")
            for (const [section, key, typed] of [
                ["expressionText", "distortion", "playingTechnique:distortion|distort"],
                ["expressionText", "overdrive", "playingTechnique:overdrive|overdrive"],
                ["expressionText", "jazz_tone", "playingTechnique:jazz_tone|jazz tone"],
                ["tempo", "swing", "swing:eighth|Swing"],
                ["tempo", "straight", "swing:straight|Straight"]])
            {
                const more = findChild(picker, section === "tempo" ? "expressionTempoMore" : "expressionMore_" + section)
                const popup = findChild(picker, "expressionMorePopup_" + section)
                more.clicked(null)
                tryCompare(popup, "isOpened", true)
                findChild(picker, "expressionPlayback_" + key).clicked(null)
                tryCompare(popup, "isOpened", false)
                verify(!bpm.visible)
                verify(okay.enabled)
                okay.clicked(null)
                compare(port.requested, typed)
            }
            picker.languageTag = original
        }

        function test_chooseConfirmCancelAndRetry() {
            const ok = findChild(picker, "dynamicsApply")
            const cancel = findChild(picker, "dynamicsCancel")
            const sfz = findChild(picker, "dynamic_sfz")
            const glyph = findChild(sfz, "expressionGlyph")
            tryVerify(() => glyph && glyph.text === "\uE524\uE522\uE525")
            verify(!ok.enabled)
            ok.clicked(null)
            compare(port.writes, 0)
            cancel.clicked(null)
            compare(done.signalArguments[0][0], false)
            compare(port.writes, 0)
            done.clear()
            sfz.clicked(null)
            compare(picker.chosen, "sfz")
            verify(ok.enabled)
            port.mutableTarget = false
            ok.clicked(null)
            verify(picker.failed)
            compare(done.count, 0)
            compare(port.requested, "dynamic:sfz")
            port.mutableTarget = true
            ok.clicked(null)
            compare(done.signalArguments[0][0], true)
            done.clear()
            const text = findChild(picker, "expression_cantabile")
            verify(text.visible)
            text.clicked(null)
            ok.clicked(null)
            compare(port.requested, "expressionText:cantabile")
            compare(done.signalArguments[0][0], true)

            done.clear()
            const quarter = findChild(picker, "expressionTempo_0")
            const bpm = findChild(picker, "expressionBpm")
            verify(quarter.visible)
            verify(!bpm.visible)
            verify(bpm.currentText.length > 0)
            quarter.clicked(null)
            bpm.currentText = "144,5"
            verify(bpm.visible)
            ok.clicked(null)
            compare(port.requested, "quarter:144.5::")
            const relative = picker.tempoChoices.findIndex(value => value.beat === "quarter" && value.right === "dotted-quarter")
            chooseTempo(relative)
            verify(!bpm.visible)
            ok.clicked(null)
            compare(port.requested, "quarter:0::dotted-quarter")
            done.clear()
            for (const mode of ["previous", "initial"]) {
                const preset = picker.tempoChoices.findIndex(value => value.restore === mode)
                verify(preset >= 0)
                chooseTempo(preset)
                verify(!bpm.visible)
                ok.clicked(null)
                compare(port.requested, "restore:" + mode + ":" + (mode === "previous" ? "a tempo" : "tempo primo"))
                compare(done.count, 1)
                done.clear()
            }
            // Return to a numeric preset; the normal BPM controls are still available.
            chooseTempo(0)
            verify(bpm.visible)
            ok.clicked(null)
            compare(done.signalArguments[0][0], true)
        }

        function verifyFooterContained(item) {
            const footer = findChild(item, "expressionsFooter")
            const body = findChild(item, "expressionsScroll")
            verify(footer.height > 0)
            const origin = footer.mapToItem(item, 0, 0)
            const bodyBottom = body.mapToItem(item, 0, body.height)
            verify(origin.y >= bodyBottom.y, "Body overlaps action footer")
            for (const name of ["dynamicsCancel", "dynamicsApply"]) {
                const button = findChild(item, name)
                verify(button.width > 0 && button.height > 0)
                const topLeft = button.mapToItem(item, 0, 0)
                const bottomRight = button.mapToItem(item, button.width, button.height)
                verify(topLeft.x >= 0 && topLeft.y >= 0)
                verify(bottomRight.x <= item.width && bottomRight.y <= item.height,
                       name + " exceeds dialog: " + bottomRight + " / " + item.height)
            }
        }

        function test_tempoNotationStaysInsideItsTile() {
            const quarter = findChild(picker, "expressionTempo_0")
            const dotted = findChild(picker, "expressionTempo_6")
            verify(quarter && dotted)
            verify(waitForRendering(quarter))
            for (const tile of [quarter, dotted]) {
                const row = findChild(tile, "tempoNotationRow")
                verify(row && row.visible && row.width > 25)
                verify(findChild(tile, "expressionNotation").clip)
                const top = row.mapToItem(tile, 0, 0)
                verify(top.y >= 0 && top.y + row.height <= tile.height)
                verify(top.x >= 0 && top.x + row.width <= tile.width)
            }
        }

        function test_footerFullyClickableWhenAbsoluteTempoExpands() {
            const original = picker.languageTag
            const largo = picker.tempoChoices.findIndex(value => value.caption === "Largo")
            picker.languageTag = "it_IT"
            chooseTempo(largo)
            verify(findChild(picker, "expressionBpm").visible)
            waitForRendering(picker)
            verifyFooterContained(picker)
            const cancel = findChild(picker, "dynamicsCancel")
            const ok = findChild(picker, "dynamicsApply")
            const body = findChild(picker, "expressionsScroll")
            const bpmField = findChild(picker, "expressionBpm")
            verify(body.contentHeight > body.height)
            tryVerify(() => {
                const top = bpmField.mapToItem(body, 0, 0).y
                return top >= -1 && top + bpmField.height <= body.height + 1
            })
            compare(cancel.text, "Annulla")
            done.clear()
            mouseClick(ok, ok.width / 2, ok.height - 2)
            compare(done.count, 1)
            compare(port.requested, ":50:Largo:")
            done.clear()
            mouseClick(cancel, cancel.width / 2, cancel.height - 2)
            compare(done.count, 1)
            compare(done.signalArguments[0][0], false)
            done.clear()
            picker.languageTag = original
        }

        function test_footerFullyClickableWithExistingTempoAndValidation() {
            port.selected = { selected: true, editable: true, bpm: 120, minimum: 5, maximum: 999 }
            editLoader.sourceComponent = existingEditor
            const item = editLoader.item
            item.languageTag = "it_IT"
            editLoader.anchors.bottomMargin = 140
            const ok = findChild(item, "dynamicsApply")
            const bpm = findChild(item, "expressionBpm")
            bpm.currentText = "2000"
            waitForRendering(item)
            verify(!ok.enabled)
            verifyFooterContained(item)
            bpm.currentText = "117,5"
            waitForRendering(item)
            verifyFooterContained(item)
            mouseClick(ok, ok.width / 2, ok.height - 2)
            compare(port.requested, "edit:117.5")
            editLoader.sourceComponent = null
            editLoader.anchors.bottomMargin = 0
            port.selected = {}
        }

        function test_localizesLabelsNotWrittenMusic() {
            const original = picker.languageTag
            picker.languageTag = "it-IT"
            compare(picker.bundleDialogTitle, "Espressioni")
            compare(findChild(picker, "expressionTempo_0").text, "Semiminima = 120 BPM")
            const tempoPrimo = picker.tempoChoices.findIndex(value => value.restore === "initial")
            compare(findChild(picker, "expressionTempo_" + tempoPrimo).text, "tempo primo")
            compare(picker.tempoChoices[tempoPrimo].caption, "tempo primo")
            picker.languageTag = "fr_FR"
            compare(findChild(picker, "expressionTempo_0").text, "Quarter note = 120 BPM")
            picker.languageTag = original
        }

        function test_editExistingTempoWithoutImplicitRounding() {
            port.selected = { selected: true, editable: true, bpm: 120.55, minimum: 5, maximum: 999 }
            port.writes = 0
            editLoader.sourceComponent = existingEditor
            const item = editLoader.item
            const ok = findChild(item, "dynamicsApply")
            const bpm = findChild(item, "expressionBpm")
            verify(!findChild(item, "dynamic_sfz"))
            compare(bpm.currentText, "120.6")
            ok.clicked(null)
            compare(port.writes, 0)
            bpm.currentText = "117,5"
            ok.clicked(null)
            compare(port.requested, "edit:117.5")
            compare(port.writes, 1)
            editLoader.sourceComponent = null
            port.selected = {}
        }
    }
}

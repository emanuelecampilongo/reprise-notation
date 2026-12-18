// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Metatools

Item {
    width: 575
    height: 480
    QtObject {
        id: port
        property int writes: 0
        function hasMarkRange() { return false }
        function canApplySelectedMark() { return true }
        function applySelectedMark(kind, code) { writes++; return true }
    }
    QtObject {
        id: store
        function read() { return {value: {}, revision: "start"} }
    }
    Metatools.ArticulationsPicker {
        id: picker
        anchors.fill: parent
        notationFontSource: Qt.resolvedUrl("../../../../../fonts/leland/Leland.otf")
        scoreEdits: port
        storage: store
    }
    TestCase {
        name: "ArticulationPaletteLayout"
        when: windowShown
        function test_favorites_stay_visible_and_more_is_anchored() {
            const accent = findChild(picker, "articulationTile_articulation:articAccentAbove")
            const staccato = findChild(picker, "articulationTile_articulation:articStaccatoAbove")
            verify(accent && staccato)
            const glyph = findChild(accent, "articulationGlyph")
            tryVerify(() => glyph && glyph.text === "\uE4A0")
            compare(glyph.font.pixelSize, 38)
            compare(picker.favorites.length, 14)
            verify(staccato.mapToItem(picker, 0, 0).x < accent.mapToItem(picker, 0, 0).x)

            const more = findChild(picker, "articulationMore")
            const popup = findChild(picker, "articulationMorePopup_-1")
            const position = accent.mapToItem(picker, 0, 0)
            more.clicked(null)
            tryCompare(popup, "isOpened", true)
            verify(accent.visible)
            compare(accent.mapToItem(picker, 0, 0), position)
            const fingering = findChild(picker, "articulationExtra_fingering:1")
            const arpeggio = findChild(picker, "articulationExtra_arpeggio:up")
            verify(fingering && arpeggio)
            const arpeggioGlyph = findChild(arpeggio, "articulationGlyph")
            tryVerify(() => arpeggioGlyph && arpeggioGlyph.text === "\uEAAD")
            fingering.clicked(null)
            tryCompare(popup, "isOpened", false)
            compare(port.writes, 0)
            findChild(picker, "articulationApply").clicked(null)
            compare(port.writes, 1)
        }
    }
}

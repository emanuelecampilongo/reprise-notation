// SPDX-License-Identifier: GPL-3.0-only
import QtQuick

Canvas {
    id: preview
    required property string shapeId
    property color ink
    width: 42
    height: 23
    onShapeIdChanged: requestPaint()
    onInkChanged: requestPaint()
    onPaint: {
        const c = getContext("2d");
        c.reset();
        c.clearRect(0, 0, width, height);
        c.strokeStyle = ink;
        c.fillStyle = ink;
        c.lineWidth = 1.15;
        c.lineCap = "round";
        c.lineJoin = "round";
        const id = shapeId;
        function line(x1, y1, x2, y2) {
            c.moveTo(x1, y1); c.lineTo(x2, y2);
        }
        function wave(x1, y1, x2, y2, amplitude, sharp) {
            const count = 8;
            c.moveTo(x1, y1);
            for (let i = 0; i < count; ++i) {
                const f = i / count;
                const end = (i + 1) / count;
                const mid = (f + end) / 2;
                const height = amplitude * (i % 2 ? 1 : -1);
                const x = x1 + end * (x2 - x1);
                const y = y1 + end * (y2 - y1);
                const mx = x1 + mid * (x2 - x1);
                const my = y1 + mid * (y2 - y1) + height;
                if (sharp) { c.lineTo(mx, my); c.lineTo(x, y); }
                else c.quadraticCurveTo(mx, my, x, y);
            }
        }
        function caption(value, x, y) {
            c.font = "italic 10px serif";
            c.fillText(value, x, y);
        }
        function dashes(x, end, y) {
            for (let a = x; a < end; a += 6) line(a, y, Math.min(end, a + 3), y);
        }
        c.beginPath();
        if (shapeId === "slur") {
            c.moveTo(4, 17); c.quadraticCurveTo(20, 2, 38, 17);
        } else if (shapeId === "crescendo" || shapeId === "diminuendo") {
            const open = shapeId === "crescendo" ? 37 : 5;
            const closed = 42 - open;
            c.moveTo(open, 6); c.lineTo(closed, 12); c.lineTo(open, 18);
        } else if (id === "glissando" || id === "wavy-glissando") {
            if (id === "wavy-glissando") wave(4, 18, 38, 6, 3.8, false);
            else line(4, 18, 38, 6);
            c.save();
            c.translate(13, 12);
            c.rotate(-0.33);
            caption("gliss.", 0, -2);
            c.restore();
        } else if (id === "trill" || id.includes("prall") || id.includes("vibrato")) {
            if (id === "trill") {
                caption("tr", 2, 15);
                wave(14, 12, 39, 12, 4.5, true);
            } else if (id.includes("prall")) {
                if (id === "up-prall") line(4, 18, 10, 12);
                else if (id === "down-prall") line(4, 6, 10, 12);
                wave(id === "prall-prall" ? 4 : 10, 12, 38, 12, 4.7, true);
            } else {
                wave(4, 12, 38, 12, id.endsWith("wide") ? 8 : 4.5, id.startsWith("sawtooth"));
            }
        } else if (id.startsWith("pedal")) {
            if (id === "pedal" || id === "pedal-star") {
                caption("Ped.", 2, 15);
                if (id === "pedal-star") {
                    for (let i = 0; i < 4; ++i) {
                        const t = Math.PI * i / 4;
                        const x = Math.cos(t) * 3.5, y = Math.sin(t) * 3.5;
                        line(35 - x, 12 - y, 35 + x, 12 + y);
                    }
                } else {
                    line(23, 16, 38, 16); line(38, 16, 38, 10);
                }
            } else {
                line(7, 16, 35, 16);
                const angles = id === "pedal-angles";
                line(7, 16, id === "pedal-start-angle" || angles ? 3 : 7, 10);
                line(35, 16, id === "pedal-end-angle" || angles ? 39 : 35, 10);
            }
        } else {
            const above = id.endsWith("above");
            let tag = "";
            if (id.startsWith("octave")) tag = above ? "8va" : "8vb";
            else if (id.startsWith("fifteenth")) tag = above ? "15ma" : "15mb";
            else if (id.startsWith("twenty-second")) tag = above ? "22ma" : "22mb";
            if (tag) {
                caption(tag, 2, above ? 11 : 18);
                const y = above ? 8 : 15;
                dashes(24, 39, y);
                line(39, y, 39, y + (above ? 5 : -5));
            } else {
                const descriptions = ({
                    "crescendo-line":"cresc.", "diminuendo-line":"dim.", "let-ring":"l.v.",
                    "palm-mute":"P.M.", "barre-line":"C", ritardando:"rit.", rallentando:"rall.",
                    accelerando:"accel.", allargando:"allarg.", calando:"cal.", lentando:"lent.",
                    morendo:"mor.", precipitando:"prec.", smorzando:"smorz.",
                    sostenuto:"sost.", stringendo:"string."
                });
                const words = descriptions[id];
                if (words) {
                    caption(words, 2, 14);
                    c.font = "italic 10px serif";
                    dashes(Math.min(34, 5 + c.measureText(words).width), 39, 12);
                } else {
                    line(4, 13, 38, 13);
                    if (id === "right-arrow") { line(33, 9, 38, 13); line(38, 13, 33, 17); }
                    if (id === "left-arrow") { line(9, 9, 4, 13); line(4, 13, 9, 17); }
                    if (id === "staff-line") { line(4, 10, 10, 10); line(4, 16, 10, 16); }
                    if (id === "system-line") { line(5, 8, 5, 18); line(9, 9, 14, 9); line(9, 17, 14, 17); }
                }
            }
        }
        c.stroke();
    }
}

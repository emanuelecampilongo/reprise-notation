// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <vector>
#include <QColor>
#include <QCursor>
#include <QJSValue>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>

namespace reprise {
// Small, declarative vector artwork supplied by a script. No filesystem access,
// arbitrary SVG content, score access, or script calls are needed to render it.
struct HoverCursorArtwork {
    struct Stroke { QColor color; qreal width; };
    int size = 0;
    QPoint hotspot;
    QPainterPath path;
    std::vector<Stroke> strokes;

    static std::optional<HoverCursorArtwork> parse(const QJSValue& value)
    {
        if (!value.isObject() || value.isArray()) return std::nullopt;
        const auto size = value.property(QStringLiteral("size"));
        const auto hx = value.property(QStringLiteral("hotX"));
        const auto hy = value.property(QStringLiteral("hotY"));
        const auto isInteger = [](const QJSValue& v, int lo, int hi) {
            if (!v.isNumber()) return false;
            const auto n = v.toNumber();
            return qIsFinite(n) && n >= lo && n <= hi && n == qFloor(n);
        };
        if (!isInteger(size, 16, 64)) return std::nullopt;
        HoverCursorArtwork art;
        art.size = size.toInt();
        if (!isInteger(hx, 0, art.size - 1) || !isInteger(hy, 0, art.size - 1)) return std::nullopt;
        art.hotspot = QPoint(hx.toInt(), hy.toInt());
        const auto segments = value.property(QStringLiteral("segments"));
        const auto layers = value.property(QStringLiteral("strokes"));
        const auto segmentCount = segments.property(QStringLiteral("length")).toUInt();
        const auto strokeCount = layers.property(QStringLiteral("length")).toUInt();
        if (!segments.isArray() || segmentCount == 0 || segmentCount > 32
            || !layers.isArray() || strokeCount == 0 || strokeCount > 8) return std::nullopt;
        for (quint32 i = 0; i < segmentCount; ++i) {
            const auto segment = segments.property(i);
            if (!segment.isArray() || segment.property(QStringLiteral("length")).toUInt() != 4) return std::nullopt;
            qreal c[4];
            for (quint32 j = 0; j < 4; ++j) {
                const auto v = segment.property(j);
                if (!v.isNumber() || !qIsFinite(v.toNumber()) || v.toNumber() < 0 || v.toNumber() > art.size)
                    return std::nullopt;
                c[j] = v.toNumber();
            }
            art.path.moveTo(c[0], c[1]);
            art.path.lineTo(c[2], c[3]);
        }
        if (art.path.isEmpty()) return std::nullopt;
        for (quint32 i = 0; i < strokeCount; ++i) {
            const auto layer = layers.property(i);
            if (!layer.isObject() || layer.isArray()) return std::nullopt;
            const auto colorValue = layer.property(QStringLiteral("color"));
            const auto width = layer.property(QStringLiteral("width"));
            if (!colorValue.isString() || !width.isNumber() || !qIsFinite(width.toNumber())
                || width.toNumber() <= 0 || width.toNumber() > 16) return std::nullopt;
            const auto label = colorValue.toString();
            if (label.size() != 7 || !label.startsWith(QLatin1Char('#'))) return std::nullopt;
            const QColor color(label);
            if (!color.isValid()) return std::nullopt;
            art.strokes.push_back({color, width.toNumber()});
        }
        return art;
    }

    QCursor render(qreal dpr) const
    {
        // Bound the raster allocation independently of the script and monitor.
        dpr = qIsFinite(dpr) ? qBound(qreal(0.5), dpr, qreal(4)) : qreal(1);
        QPixmap pixmap(QSize(qCeil(size * dpr), qCeil(size * dpr)));
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        for (const auto& stroke : strokes) {
            painter.setPen(QPen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawPath(path);
        }
        painter.end();
        return QCursor(pixmap, hotspot.x(), hotspot.y());
    }
};
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cmath>
#include <optional>
#include <QRegularExpression>
#include <QVariantMap>

#include "engraving/dom/tempotext.h"
#include "engraving/types/constants.h"

namespace reprise {
namespace tempo {
using namespace mu::engraving;

inline std::optional<TDuration> beat(const QString& id)
{
    const bool dotted = id.startsWith(QLatin1String("dotted-"));
    const QString unit = dotted ? id.mid(7) : id;
    DurationType type = DurationType::V_INVALID;
    if (unit == QLatin1String("half")) {
        type = DurationType::V_HALF;
    } else if (unit == QLatin1String("quarter")) {
        type = DurationType::V_QUARTER;
    } else if (unit == QLatin1String("eighth")) {
        type = DurationType::V_EIGHTH;
    }
    if (type == DurationType::V_INVALID) {
        return {};
    }
    TDuration result(type);
    result.setDots(dotted ? 1 : 0);
    return result;
}

inline double quarterWeight(const TDuration& duration)
{
    return duration.isValid() && !duration.isZero() && !duration.isMeasure() ? 4.0 * duration.fraction().toDouble() : 0.0;
}

inline bool validBpm(double bpm, double weight)
{
    const double bps = bpm * weight / 60.0;
    return std::isfinite(bps) && bps >= Constants::MIN_TEMPO.val - 1e-8 && bps <= Constants::MAX_TEMPO.val + 1e-8
        && std::abs(bpm - std::round(bpm * 10.0) / 10.0) < 1e-8;
}

inline QString bpmText(double bpm)
{
    return QString::number(bpm, 'f', std::abs(bpm - std::round(bpm)) < 1e-8 ? 0 : 1);
}

inline bool plainCaption(const QString& text)
{
    if (text.isEmpty() || text.size() > 80 || text != text.trimmed()) {
        return false;
    }
    for (QChar c : text) {
        if (!c.isPrint() || c == QLatin1Char('<') || c == QLatin1Char('>') || c == QLatin1Char('&')) {
            return false;
        }
    }
    return true;
}

struct Recipe {
    muse::String printed;
    double playback = 0.0;
    bool relative = false;
    bool followText = false;
    TempoTextType type = TempoTextType::NORMAL;
};

inline std::optional<Recipe> restoration(const QString& mode, const QString& caption)
{
    if (!plainCaption(caption)) {
        return {};
    }
    if (mode == QLatin1String("previous")) {
        return Recipe{muse::String::fromQString(caption), 0.0, false, true, TempoTextType::A_TEMPO};
    }
    if (mode == QLatin1String("initial")) {
        return Recipe{muse::String::fromQString(caption), 0.0, false, true, TempoTextType::TEMPO_PRIMO};
    }
    return {};
}

inline std::optional<Recipe> recipe(const QString& leftId, double bpm, const QString& caption, const QString& rightId)
{
    if (!caption.isEmpty()) {
        if (!leftId.isEmpty() || !rightId.isEmpty() || !plainCaption(caption) || !validBpm(bpm, 1.0)) {
            return {};
        }
        return Recipe{muse::String::fromQString(caption), bpm / 60.0, false, false};
    }
    const auto left = beat(leftId);
    if (!left) {
        return {};
    }
    const auto leftText = TempoText::duration2tempoTextString(*left);
    if (leftText.empty()) {
        return {};
    }
    const auto weight = quarterWeight(*left);
    if (!rightId.isEmpty()) {
        const auto right = beat(rightId);
        if (!right || bpm != 0.0) {
            return {};
        }
        const auto rightText = TempoText::duration2tempoTextString(*right);
        if (rightText.empty()) {
            return {};
        }
        return Recipe{leftText + muse::String(u" = ") + rightText, quarterWeight(*right) / weight, true, true};
    }
    if (!validBpm(bpm, weight)) {
        return {};
    }
    return Recipe{leftText + muse::String(u" = ") + muse::String::fromQString(bpmText(bpm)), bpm * weight / 60.0, false, true};
}

struct Existing {
    double weight = 1.0;
    double bpm = 0.0;
    bool printedBpm = false;
    QRegularExpressionMatch number;
};

inline std::optional<Existing> editable(const TempoText& tempo)
{
    if (!tempo.isNormal() || tempo.isRelative()) {
        return {};
    }
    const double printed = tempo.tempoBpm();
    if (printed > 0) {
        static const QRegularExpression trailing(QStringLiteral(R"(=\s*(\d+(?:\.\d+)?)(?:\s*)$)"));
        const auto number = trailing.match(tempo.xmlText().toQString());
        const auto weight = quarterWeight(tempo.duration());
        if (!number.hasMatch() || weight <= 0.0) {
            return {};
        }
        return Existing{weight, printed, true, number};
    }
    // Preserve named tempo text; do not treat an unrecognized equation as a name.
    if (tempo.xmlText().toQString().contains(QLatin1Char('='))) {
        return {};
    }
    return Existing{1.0, tempo.tempo().val * 60.0, false, {}};
}
}
}

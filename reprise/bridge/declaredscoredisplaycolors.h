// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>
#include <map>
#include <memory>
#include <utility>

#include <QMetaType>
#include <QSet>
#include <QRegularExpression>
#include <QVariantMap>

#include "extensions/extensionstypes.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/mscore.h"
#include "engraving/rendering/paintoptions.h"
#include "engraving/types/typesconv.h"

namespace reprise {
// The trusted manifest supplies categories, defaults and element selectors.
// This resolver changes default display ink only; it never edits the document.
class DeclaredScoreDisplayColors
{
    using ElementType = mu::engraving::ElementType;
    using BarLineType = mu::engraving::BarLineType;
    using Override = mu::engraving::rendering::PaintOptions::DefaultItemColorOverride;
    using Colors = std::map<ElementType, muse::Color>;

public:
    static Override from(const muse::extensions::Manifest& manifest, const QVariantMap& preference)
    {
        const auto enabled = preference.value(QStringLiteral("enabled"));
        if (preference.contains(QStringLiteral("enabled"))) {
            if (enabled.typeId() != QMetaType::Bool || !enabled.toBool()) return {};
        } else {
            // No saved choice: apply only an explicit, valid manifest default.
            const auto defaultOffer = manifest.contributes.find("scoreDisplayColorsDefault");
            if (defaultOffer == manifest.contributes.end() || defaultOffer->second.size() != 1) return {};
            const auto& row = defaultOffer->second.front();
            if (row.size() != 1 || !row.contains("enabled")) return {};
            const auto& value = row.at("enabled");
            if (value.type() != muse::Val::Type::Bool || !value.toBool()) return {};
        }
        const auto offered = manifest.contributes.find("scoreDisplayColors");
        if (offered == manifest.contributes.end() || offered->second.empty() || offered->second.size() > 32) return {};

        const auto overrides = preference.value(QStringLiteral("colors")).toMap();
        auto compiled = std::make_shared<DeclaredScoreDisplayColors>();
        QSet<QString> ids;
        static const QRegularExpression idPattern(QStringLiteral("^[a-zA-Z][a-zA-Z0-9]{0,31}$"));
        for (const auto& row : offered->second) {
            if (!row.contains("id") || !row.contains("color") || !row.contains("types")
                || row.size() != 3u + row.contains("voice") + row.contains("barlines") + row.contains("children")) return {};
            const auto id = row.at("id").toQString();
            if (!idPattern.match(id).hasMatch() || ids.contains(id)) return {};
            ids.insert(id);
            const auto fallback = color(row.at("color").toQString());
            if (!fallback.isValid()) return {};
            const auto custom = color(overrides.value(id).toString());
            const auto effective = custom.isValid() ? custom : fallback;

            const int voice = row.contains("voice") ? row.at("voice").toInt() : 0;
            if (row.contains("voice") && (voice < 1 || voice > int(compiled->m_voices.size())
                || row.contains("barlines") || row.contains("children"))) return {};
            std::vector<ElementType> children;
            if (row.contains("children")) {
                const auto declared = row.at("children").toList();
                if (declared.empty() || declared.size() > 8) return {};
                for (const auto& child : declared) {
                    const auto token = child.toQString().toLatin1();
                    if (token.size() > 48) return {};
                    const auto type = mu::engraving::TConv::fromXml(token.constData(), ElementType::INVALID, true);
                    if (type == ElementType::INVALID) return {};
                    children.push_back(type);
                }
            }
            auto& target = voice > 0 ? compiled->m_voices[size_t(voice - 1)] : compiled->m_types;
            const auto types = row.at("types").toList();
            if (types.empty() || types.size() > 48) return {};
            for (const auto& type : types) {
                const auto token = type.toQString().toLatin1();
                if (token.size() > 48) return {};
                const auto value = mu::engraving::TConv::fromXml(token.constData(), ElementType::INVALID, true);
                if (value == ElementType::INVALID || !target.emplace(value, effective).second) return {};
                for (const auto child : children) {
                    if (!compiled->m_children.emplace(std::make_pair(value, child), effective).second) return {};
                }
            }
            if (row.contains("barlines")) {
                const auto barlines = row.at("barlines").toList();
                if (barlines.empty() || barlines.size() > 12) return {};
                for (const auto& type : barlines) {
                    const auto token = type.toQString().toLatin1();
                    if (token.size() > 24) return {};
                    const auto invalid = static_cast<BarLineType>(0);
                    const auto value = mu::engraving::TConv::fromXml(token.constData(), invalid);
                    if (value == invalid || !compiled->m_barlines.emplace(value, effective).second) return {};
                }
            }
        }
        return [compiled](const auto& item, muse::Color normal, bool inverted) {
            return compiled->resolve(item, normal, inverted);
        };
    }

private:
    static muse::Color color(const QString& text)
    {
        static const QRegularExpression pattern(QStringLiteral("^#[a-fA-F0-9]{6}$"));
        if (!pattern.match(text).hasMatch()) return {};
        const auto rgb = text.sliced(1).toUInt(nullptr, 16);
        return muse::Color((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
    }

    muse::Color resolve(const mu::engraving::EngravingItem& item, muse::Color normal, bool inverted) const
    {
        const auto ink = [&](const muse::Color& value) {
            // Black defaults follow the native foreground when the score is inverted.
            return inverted ? (value == muse::Color::BLACK ? normal : value.inverted()) : value;
        };
        if (item.isBarLine()) {
            const auto found = m_barlines.find(mu::engraving::toBarLine(&item)->barLineType());
            if (found != m_barlines.end()) return ink(found->second);
        }
        if (!m_children.empty()) {
            const auto* owner = item.ownershipParentItem();
            const auto* layout = item.layoutParent();
            for (const auto* parent : {owner, layout}) {
                if (parent) {
                    const auto inherited = m_children.find({parent->type(), item.type()});
                    if (inherited != m_children.end()) return ink(inherited->second);
                }
            }
        }
        const auto found = m_types.find(item.type());
        if (found != m_types.end()) return ink(found->second);
        if (item.track() != muse::nidx && item.voice() < m_voices.size()) {
            const auto& voice = m_voices[item.voice()];
            const auto authored = voice.find(item.type());
            if (authored != voice.end()) return ink(authored->second);
        }
        return normal;
    }

    Colors m_types;
    std::map<std::pair<ElementType, ElementType>, muse::Color> m_children;
    std::array<Colors, mu::engraving::VOICES> m_voices;
    std::map<BarLineType, muse::Color> m_barlines;
};
}

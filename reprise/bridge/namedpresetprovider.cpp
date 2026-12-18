// SPDX-License-Identifier: GPL-3.0-only
#include "namedpresetoverrides.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "trustedbundlepaths.h"

namespace reprise {
namespace {
constexpr int MAX_PRESETS = 4;
constexpr int MAX_ASSET_ROWS = 64;
constexpr int MAX_OVERRIDE_ROWS = 256;
constexpr int MAX_STOCK_ROWS = 2048;
constexpr int MAX_SEQUENCES = 12;

std::optional<QJsonDocument> readBoundedJson(const QString& path, qint64 limit)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const auto bytes = file.read(limit + 1);
    if (bytes.size() > limit || file.error() != QFileDevice::NoError) return {};
    const auto parsed = QJsonDocument::fromJson(bytes);
    return parsed.isNull() ? std::nullopt : std::optional<QJsonDocument>(parsed);
}

bool validKeySequence(const QKeySequence& sequence)
{
    if (sequence.isEmpty() || sequence.count() > 4) return false;
    for (int i = 0; i < sequence.count(); ++i) {
        const auto key = sequence[i].key();
        if (key == Qt::Key_unknown || key == 0) return false;
    }
    return true;
}

bool validRowShape(const PresetShortcutRow& row)
{
    static const QRegularExpression scopePattern(QStringLiteral(R"(\A[A-Z][A-Z0-9_]{0,47}\z)"));
    if (!scopePattern.match(row.scope).hasMatch() || !row.command.startsWith(QStringLiteral("command://"))
        || row.command.size() > 200 || row.shortcuts.size() > MAX_SEQUENCES) return false;
    for (const auto& ch : row.command) {
        if (ch.isSpace() || ch.category() == QChar::Other_Control || ch.category() == QChar::Other_Format) return false;
    }
    for (auto it = row.shortcuts.cbegin(); it != row.shortcuts.cend(); ++it) {
        if (!validKeySequence(*it) || std::find(row.shortcuts.cbegin(), it, *it) != it) return false;
    }
    return true;
}

bool sameRow(const PresetShortcutRow& lhs, const PresetShortcutRow& rhs)
{
    return lhs.scope == rhs.scope && lhs.command == rhs.command;
}

bool validRows(const std::vector<PresetShortcutRow>& rows, std::size_t maximum)
{
    if (rows.size() > maximum) return false;
    for (auto it = rows.cbegin(); it != rows.cend(); ++it) {
        if (!validRowShape(*it) || std::find_if(rows.cbegin(), it, [&](const auto& prev) { return sameRow(prev, *it); }) != it) {
            return false;
        }
    }
    return true;
}

bool validId(const NamedPresetId& id)
{
    static const QRegularExpression owner(QStringLiteral(R"(\Aextension://[a-z0-9][a-z0-9-]{0,31}(?:/[a-z0-9][a-z0-9-]{0,31}){1,4}\z)"));
    static const QRegularExpression name(QStringLiteral(R"(\A[a-z0-9][a-z0-9-]{0,31}\z)"));
    return owner.match(id.ownerUri).hasMatch() && name.match(id.localId).hasMatch();
}

std::optional<std::vector<PresetShortcutRow>> readDelta(const QString& asset)
{
    const auto json = readBoundedJson(asset, 32 * 1024);
    if (!json || !json->isArray()) return {};
    std::vector<PresetShortcutRow> rows;
    for (const auto& member : json->array()) {
        if (!member.isObject()) return {};
        const auto group = member.toObject();
        const auto scope = group.value(QStringLiteral("scope"));
        const auto shortcuts = group.value(QStringLiteral("shortcuts"));
        if (group.size() != 2 || !scope.isString() || !shortcuts.isArray() || shortcuts.toArray().isEmpty()) return {};
        for (const auto& item : shortcuts.toArray()) {
            if (!item.isObject() || rows.size() >= MAX_ASSET_ROWS) return {};
            const auto shortcut = item.toObject();
            const auto command = shortcut.value(QStringLiteral("command"));
            const auto sequences = shortcut.value(QStringLiteral("sequences"));
            if (shortcut.size() != 2 || !command.isString() || !sequences.isArray()
                || sequences.toArray().size() > MAX_SEQUENCES) return {};
            PresetShortcutRow row { scope.toString(), command.toString(), {} };
            for (const auto& value : sequences.toArray()) {
                const auto portable = value.toString();
                if (!value.isString() || portable.isEmpty() || portable.size() > 96) return {};
                const auto sequence = QKeySequence::fromString(portable, QKeySequence::PortableText);
                // Reject silently truncated or normalized noncanonical input.
                if (sequence.toString(QKeySequence::PortableText) != portable) return {};
                row.shortcuts.push_back(sequence);
            }
            rows.push_back(std::move(row));
        }
    }
    return !rows.empty() && validRows(rows, MAX_ASSET_ROWS)
           ? std::optional<std::vector<PresetShortcutRow>>(std::move(rows)) : std::nullopt;
}

bool contains(const std::vector<QKeySequence>& sequences, const QKeySequence& sequence)
{
    return std::find(sequences.cbegin(), sequences.cend(), sequence) != sequences.cend();
}

bool clashes(const QKeySequence& a, const QKeySequence& b)
{
    return a.matches(b) != QKeySequence::NoMatch || b.matches(a) != QKeySequence::NoMatch;
}

bool replaceExistingSequences(std::vector<PresetShortcutRow>& target, const std::vector<PresetShortcutRow>& patch)
{
    for (const auto& row : patch) {
        const auto it = std::find_if(target.begin(), target.end(), [&](const auto& old) { return sameRow(old, row); });
        // Never introduce new commands, change scopes, or touch repeat semantics.
        if (it == target.end()) return false;
        it->shortcuts = row.shortcuts;
    }
    return true;
}

bool introducesAClash(const std::vector<PresetShortcutRow>& previous, const std::vector<PresetShortcutRow>& next)
{
    for (std::size_t i = 0; i < next.size(); ++i) {
        for (const auto& seq : next[i].shortcuts) {
            if (contains(previous[i].shortcuts, seq)) continue;
            for (std::size_t j = 0; j < next.size(); ++j) {
                for (const auto& other : next[j].shortcuts) {
                    if (i == j && seq == other) continue;
                    // Deliberately conservative: a new cross-scope exact or
                    // prefix match also needs native scope arbitration later.
                    if (clashes(seq, other)) return true;
                }
            }
        }
    }
    return false;
}
}

std::vector<NamedPresetCandidate> discoverNamedPresets(const QString& registryUri, const QString& registryManifest,
                                                     bool enabled, const QStringList& approvedInstalledRoots)
{
    if (!enabled) return {};
    const auto root = canonicalManifestBundle(registryManifest, approvedInstalledRoots);
    if (root.isEmpty()) return {};
    const auto document = readBoundedJson(QDir(root).filePath(QStringLiteral("manifest.json")), 64 * 1024);
    if (!document || !document->isObject()) return {};
    const auto manifest = document->object();
    const auto entries = manifest.value(QStringLiteral("shortcutPresets"));
    if (manifest.value(QStringLiteral("uri")).toString() != registryUri
        || manifest.value(QStringLiteral("apiversion")).toDouble() != 2
        || !entries.isArray() || entries.toArray().size() > MAX_PRESETS) return {};

    std::vector<NamedPresetCandidate> result;
    for (const auto& entry : entries.toArray()) {
        if (!entry.isObject()) return {};
        const auto offer = entry.toObject();
        const NamedPresetId id { registryUri, offer.value(QStringLiteral("id")).toString() };
        const auto title = offer.value(QStringLiteral("title")).toString();
        const auto initial = offer.value(QStringLiteral("initialDefault"));
        if ((!initial.isUndefined() && (!initial.isBool() || !initial.toBool()))
            || offer.size() != (initial.isUndefined() ? 3 : 4)
            || (initial.toBool() && std::any_of(result.cbegin(), result.cend(), [](const auto& row) {
                return row.initialDefault;
            })) || !validId(id) || title.isEmpty() || title != title.trimmed() || title.size() > 80
            || title.contains(QLatin1Char('<')) || title.contains(QLatin1Char('>'))
            || std::any_of(title.cbegin(), title.cend(), [](const auto& c) {
                return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format;
            })
            || std::any_of(result.cbegin(), result.cend(), [&](const auto& existing) { return existing.id == id; })) return {};
        const auto asset = containedBundleFile(root, offer.value(QStringLiteral("asset")).toString(), QStringLiteral("json"));
        auto delta = asset.isEmpty() ? std::nullopt : readDelta(asset);
        if (!delta) return {};
        result.push_back({id, title, std::move(*delta), initial.toBool()});
    }
    return result;
}

std::optional<std::vector<PresetShortcutRow>> previewNamedPreset(
    const std::vector<NamedPresetCandidate>& currentCatalog, const std::optional<NamedPresetId>& explicitSelection,
    const std::vector<PresetShortcutRow>& stock, const std::optional<NamedPresetOverrides>& savedOverrides)
{
    if (!explicitSelection || !validId(*explicitSelection) || !validRows(stock, MAX_STOCK_ROWS)
        || (savedOverrides && (savedOverrides->id != *explicitSelection
                              || !validRows(savedOverrides->rows, MAX_OVERRIDE_ROWS)))) return {};
    const auto entry = std::find_if(currentCatalog.cbegin(), currentCatalog.cend(),
                                    [&](const auto& candidate) { return candidate.id == *explicitSelection; });
    if (entry == currentCatalog.cend() || entry->delta.empty() || !validRows(entry->delta, MAX_ASSET_ROWS)
        || std::any_of(std::next(entry), currentCatalog.cend(),
                       [&](const auto& candidate) { return candidate.id == *explicitSelection; })) return {};
    auto preview = stock;
    if (!replaceExistingSequences(preview, entry->delta) || introducesAClash(stock, preview)) return {};
    if (!savedOverrides) return preview;
    auto customized = preview;
    if (!replaceExistingSequences(customized, savedOverrides->rows) || introducesAClash(preview, customized)) return {};
    return customized;
}


std::optional<QVariantMap> encodeNamedPresetOverrides(const NamedPresetOverrides& overrides)
{
    if (!validId(overrides.id) || !validRows(overrides.rows, MAX_OVERRIDE_ROWS)) return {};
    QVariantList rows;
    for (const auto& row : overrides.rows) {
        QVariantList sequences;
        for (const auto& shortcut : row.shortcuts) {
            sequences.push_back(shortcut.toString(QKeySequence::PortableText));
        }
        rows.push_back(QVariantMap{
            { QStringLiteral("scope"), row.scope },
            { QStringLiteral("command"), row.command },
            { QStringLiteral("sequences"), sequences }
        });
    }
    const QVariantMap stored {
        { QStringLiteral("schema"), 1 },
        { QStringLiteral("ownerUri"), overrides.id.ownerUri },
        { QStringLiteral("localId"), overrides.id.localId },
        { QStringLiteral("rows"), rows }
    };
    if (QJsonDocument::fromVariant(stored).toJson(QJsonDocument::Compact).size() > 16384) return {};
    return stored;
}

std::optional<NamedPresetOverrides> decodeNamedPresetOverrides(const NamedPresetId& expected, const QVariantMap& value)
{
    if (!validId(expected) || value.size() != 4) return {};
    const auto schema = value.value(QStringLiteral("schema"));
    const auto owner = value.value(QStringLiteral("ownerUri"));
    const auto localId = value.value(QStringLiteral("localId"));
    const auto rows = value.value(QStringLiteral("rows"));
    if (schema.typeId() != QMetaType::Int || schema.toInt() != 1
        || owner.typeId() != QMetaType::QString || owner.toString() != expected.ownerUri
        || localId.typeId() != QMetaType::QString || localId.toString() != expected.localId
        || rows.typeId() != QMetaType::QVariantList) return {};
    const auto rowValues = rows.toList();
    if (rowValues.size() > MAX_OVERRIDE_ROWS
        || QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact).size() > 16384) return {};
    NamedPresetOverrides result { expected, {} };
    for (const auto& row : rowValues) {
        if (row.typeId() != QMetaType::QVariantMap) return {};
        const auto fields = row.toMap();
        const auto scope = fields.value(QStringLiteral("scope"));
        const auto command = fields.value(QStringLiteral("command"));
        const auto keys = fields.value(QStringLiteral("sequences"));
        if (fields.size() != 3 || scope.typeId() != QMetaType::QString || command.typeId() != QMetaType::QString
            || keys.typeId() != QMetaType::QVariantList || keys.toList().size() > MAX_SEQUENCES) return {};
        PresetShortcutRow parsed { scope.toString(), command.toString(), {} };
        for (const auto& key : keys.toList()) {
            if (key.typeId() != QMetaType::QString) return {};
            const auto portable = key.toString();
            if (portable.isEmpty() || portable.size() > 96) return {};
            const auto sequence = QKeySequence::fromString(portable, QKeySequence::PortableText);
            if (sequence.toString(QKeySequence::PortableText) != portable) return {};
            parsed.shortcuts.push_back(sequence);
        }
        result.rows.push_back(std::move(parsed));
    }
    return validRows(result.rows, MAX_OVERRIDE_ROWS) ? std::optional<NamedPresetOverrides>(std::move(result)) : std::nullopt;
}
}

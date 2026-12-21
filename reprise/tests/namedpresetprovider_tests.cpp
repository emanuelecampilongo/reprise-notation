// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "namedpresetoverrides.h"
#include "scopedbundlesettings.h"
#include "scopednativefallback.h"

namespace reprise {
namespace {
bool writeFile(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(contents) == contents.size();
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QKeySequence key(const char* sequence)
{
    return QKeySequence::fromString(QString::fromLatin1(sequence), QKeySequence::PortableText);
}

const NamedPresetId ID { QStringLiteral("extension://fixture/notation"), QStringLiteral("alternate") };
const QByteArray MANIFEST = R"json({
    "uri":"extension://fixture/notation","apiversion":2,
    "shortcutPresets":[{"id":"alternate","title":"Fixture preset","asset":"keys.json"}]
})json";
const QByteArray DELTA = R"json([
    {"scope":"NOTATION","shortcuts":[{"command":"command://notation/a","sequences":["A"]}]},
    {"scope":"NOTATION_SELECTION","shortcuts":[{"command":"command://notation/b","sequences":["B","Num+9"]}]}
])json";

std::vector<PresetShortcutRow> stockShortcuts()
{
    return {
        { "NOTATION", "command://notation/a", {key("A"), key("Num+9")} },
        { "NOTATION_SELECTION", "command://notation/b", {key("B")} },
        { "NOTATION_TEXT_EDITING", "command://notation/c", {key("B")} }
    };
}
}

TEST(NamedPresetProvider, PlaybackLeaseOnlyUsesEffectiveMatchingAssignments)
{
    using namespace muse::shortcuts;
    const std::string native = "command://playback/play-toggle";
    EXPECT_EQ(scopedNativeFallback({}, native), std::optional<std::string>(std::string{}));
    Shortcut match;
    match.command = muse::rcommand::Command(native);
    match.scope = "NOTATION";
    EXPECT_EQ(scopedNativeFallback({match}, native), std::optional<std::string>(native));
    Shortcut other;
    other.command = muse::rcommand::Command("command://fixture/other");
    other.scope = "NOTATION_TEXT_EDITING";
    EXPECT_EQ(scopedNativeFallback({match, other}, native, "NOTATION_TEXT_EDITING"), std::optional<std::string>(native));
    EXPECT_FALSE(scopedNativeFallback({match, other}, native));
    other.scope = "NOTATION_SELECTION";
    EXPECT_FALSE(scopedNativeFallback({match, other}, native, "NOTATION_TEXT_EDITING"));
    EXPECT_FALSE(scopedNativeFallback({match}, std::string{}));

    muse::shortcuts::Shortcut navigation = match;
    navigation.command = muse::rcommand::Command("command://navigation/trigger-control");
    navigation.scope = "NAVIGATION";
    match.scope = "PLAYBACK";
    EXPECT_EQ(scopedNativeFallback({navigation, match}, native), std::optional<std::string>(native));
    EXPECT_FALSE(scopedNativeFallback({navigation}, native));
    EXPECT_FALSE(scopedNativeFallback({navigation, match, other}, native));
    navigation.scope = "NOTATION";
    EXPECT_FALSE(scopedNativeFallback({navigation, match}, native));
}

TEST(NamedPresetProvider, SelectionActivationOnlyShadowsTheExactStockBinding)
{
    using namespace muse::shortcuts;
    const auto row = [](const char* command, const char* scope, const char* sequence) {
        Shortcut result;
        result.command = muse::rcommand::Command(command);
        result.scope = scope;
        result.sequences = {sequence};
        return result;
    };
    const auto system = row("command://notation/toggle-system-break", "NOTATION", "Return");
    const auto navigation = row("command://navigation/trigger-control", "NAVIGATION", "Return");
    const auto editing = row("command://notation/editlyrics-add-verse", "NOTATION_TEXT_EDITING", "Return");
    const auto realtime = row("command://notation/realtime-advance", "NOTATION_NOTE_INPUT", "Enter");
    const auto custom = row("command://fixture/selected-action", "NOTATION_SELECTION", "Return");
    const auto prefix = row("command://fixture/prefix", "NOTATION", "Return, X");
    const auto keypadPrefix = row("command://fixture/keypad-prefix", "NOTATION", "Num+Enter, X");
    EXPECT_TRUE(scopedSelectionActivationBinding({system, navigation, editing}, {}, key("Return"), key("Return")));
    EXPECT_TRUE(scopedSelectionActivationBinding({system, realtime}, {}, key("Num+Enter"), key("Enter")));
    EXPECT_FALSE(scopedSelectionActivationBinding({navigation, editing}, {}, key("Return"), key("Return")));
    EXPECT_FALSE(scopedSelectionActivationBinding({system, custom}, {}, key("Return"), key("Return")));
    EXPECT_FALSE(scopedSelectionActivationBinding({system}, {prefix}, key("Return"), key("Return")));
    EXPECT_FALSE(scopedSelectionActivationBinding({system}, {keypadPrefix}, key("Num+Enter"), key("Enter")));
}

TEST(NamedPresetProvider, ItalianBeamAndKeypadBindingsRoundTripWithoutCollisions)
{
    const auto portable = [](const QString& name) { return QKeySequence::fromString(name, QKeySequence::PortableText); };
    const auto uGrave = QString(QChar(0x00d9));
    const auto keypadDivide = QStringLiteral("Num+/");
    const auto mainSlash = QStringLiteral("/");
    const auto shiftedSlash = QStringLiteral("Shift+/");
    const auto fitWidth = QStringLiteral("Ctrl+]");
    const auto fitPage = QStringLiteral("Ctrl+[");
    const auto customTuplet = QStringLiteral("Alt+Num+9");
    const auto upperNinth = QStringLiteral("Ctrl+Shift+9");
    for (const auto& name : {uGrave, keypadDivide, mainSlash, shiftedSlash, fitWidth, fitPage, customTuplet, upperNinth}) {
        const auto sequence = portable(name);
        ASSERT_EQ(sequence.count(), 1);
        ASSERT_NE(sequence[0].key(), Qt::Key_unknown);
        EXPECT_EQ(sequence.toString(QKeySequence::PortableText), name);
    }
    EXPECT_NE(portable(keypadDivide), portable(mainSlash));
    EXPECT_NE(portable(mainSlash), portable(shiftedSlash));
    EXPECT_NE(portable(keypadDivide), portable(shiftedSlash));
    EXPECT_EQ(portable(uGrave)[0].key(), Qt::Key_Ugrave);
}

TEST(NamedPresetProvider, ExplicitRoundTripWithScopedOverridesAndDisable)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString manifest = directory.filePath(QStringLiteral("manifest.json"));
    const QString asset = directory.filePath(QStringLiteral("keys.json"));
    const QString nativeUser = directory.filePath(QStringLiteral("native-user.json"));
    const QByteArray nativeSaved("untouched-native-custom-shortcuts");
    ASSERT_TRUE(writeFile(manifest, MANIFEST));
    ASSERT_TRUE(writeFile(asset, DELTA));
    ASSERT_TRUE(writeFile(nativeUser, nativeSaved));
    const auto root = QDir(directory.path()).canonicalPath();
    auto catalog = discoverNamedPresets(ID.ownerUri, manifest, true, { root });
    ASSERT_EQ(catalog.size(), 1);
    EXPECT_EQ(catalog[0].id, ID);
    const auto stock = stockShortcuts();
    EXPECT_FALSE(previewNamedPreset(catalog, {}, stock));
    const auto loaded = previewNamedPreset(catalog, ID, stock);
    ASSERT_TRUE(loaded);
    EXPECT_EQ(loaded->at(0).shortcuts, std::vector<QKeySequence>({key("A")}));
    EXPECT_EQ(loaded->at(1).shortcuts, std::vector<QKeySequence>({key("B"), key("Num+9")}));
    EXPECT_EQ(loaded->at(2).shortcuts, std::vector<QKeySequence>({key("B")})); // existing cross-scope alias
    const NamedPresetOverrides custom { ID, {{ "NOTATION_SELECTION", "command://notation/b", {key("Ctrl+9")} }} };
    const auto personalized = previewNamedPreset(catalog, ID, stock, custom);
    ASSERT_TRUE(personalized);
    EXPECT_EQ(personalized->at(1).shortcuts, std::vector<QKeySequence>({key("Ctrl+9")}));
    EXPECT_EQ(stock[0].shortcuts, std::vector<QKeySequence>({key("A"), key("Num+9")}));

    catalog = discoverNamedPresets(ID.ownerUri, manifest, false, { root });
    EXPECT_FALSE(previewNamedPreset(catalog, ID, stock, custom));
    EXPECT_EQ(readFile(nativeUser), nativeSaved);
    EXPECT_EQ(readFile(manifest), MANIFEST);
    EXPECT_EQ(readFile(asset), DELTA);
    catalog = discoverNamedPresets(ID.ownerUri, manifest, true, { root });
    EXPECT_TRUE(previewNamedPreset(catalog, ID, stock, custom));
}

TEST(NamedPresetProvider, RejectsClashesWrongOwnerUnknownTargetsAndDuplicateOffers)
{
    NamedPresetCandidate candidate { ID, QStringLiteral("Fixture"), {
        { "NOTATION_SELECTION", "command://notation/b", {key("Num+9")} }
    } };
    const auto stock = stockShortcuts();
    EXPECT_FALSE(previewNamedPreset({candidate}, ID, stock)); // Cannot steal Longa via add-only.
    candidate.delta.push_back({ "NOTATION", "command://notation/a", {key("A")} });
    ASSERT_TRUE(previewNamedPreset({candidate}, ID, stock));
    EXPECT_FALSE(previewNamedPreset({candidate, candidate}, ID, stock));
    const NamedPresetOverrides wrongOwner { { "extension://fixture/another", ID.localId }, candidate.delta };
    EXPECT_FALSE(previewNamedPreset({candidate}, ID, stock, wrongOwner));
    const NamedPresetOverrides prefix { ID, {{ "NOTATION", "command://notation/a", {key("Num+9, X")} }} };
    EXPECT_FALSE(previewNamedPreset({candidate}, ID, stock, prefix));
    const NamedPresetOverrides unknown { ID, {{ "NOTATION", "command://notation/not-registered", {key("Ctrl+K")} }} };
    EXPECT_FALSE(previewNamedPreset({candidate}, ID, stock, unknown));
    const NamedPresetId sameLocalOtherOwner { "extension://fixture/another", ID.localId };
    candidate.id = sameLocalOtherOwner;
    EXPECT_FALSE(previewNamedPreset({candidate}, ID, stock));
}

TEST(NamedPresetProvider, AssetDiscoveryRejectsUnapprovedTraversalUnsupportedOrOversizedAssets)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString manifest = directory.filePath(QStringLiteral("manifest.json"));
    const QString asset = directory.filePath(QStringLiteral("keys.json"));
    const auto root = QDir(directory.path()).canonicalPath();
    ASSERT_TRUE(writeFile(manifest, MANIFEST));
    ASSERT_TRUE(writeFile(asset, DELTA));
    EXPECT_TRUE(discoverNamedPresets(ID.ownerUri, manifest, true, {}).empty());
    EXPECT_TRUE(discoverNamedPresets(QStringLiteral("extension://fixture/wrong"), manifest, true, {root}).empty());
    ASSERT_TRUE(writeFile(manifest, QByteArray(MANIFEST).replace("keys.json", "../keys.json")));
    EXPECT_TRUE(discoverNamedPresets(ID.ownerUri, manifest, true, {root}).empty());
    ASSERT_TRUE(writeFile(manifest, MANIFEST));
    ASSERT_TRUE(writeFile(asset, QByteArray(32769, ' ')));
    EXPECT_TRUE(discoverNamedPresets(ID.ownerUri, manifest, true, {root}).empty());
    ASSERT_TRUE(writeFile(asset, QByteArray(DELTA).replace("Num+9", "DefinitelyNotAKey")));
    EXPECT_TRUE(discoverNamedPresets(ID.ownerUri, manifest, true, {root}).empty());
    ASSERT_TRUE(writeFile(asset, QByteArray(DELTA).replace("\"sequences\":[\"A\"]", "\"sequences\":[\"A\"],\"autorepeat\":false")));
    EXPECT_TRUE(discoverNamedPresets(ID.ownerUri, manifest, true, {root}).empty());
}


TEST(NamedPresetProvider, SeparateOverrideStoreRoundTripsWithoutChangingTheNativeSettings)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto stockPath = directory.filePath(QStringLiteral("shortcuts.json"));
    const auto nativeValue = QByteArrayLiteral("untouched custom binding");
    {
        QFile native(stockPath);
        ASSERT_TRUE(native.open(QIODevice::WriteOnly));
        ASSERT_EQ(native.write(nativeValue), nativeValue.size());
    }

    const auto customPath = directory.filePath(QStringLiteral("preset-sidecar.ini"));
    const NamedPresetOverrides custom{ ID, {
        { "NOTATION", "command://notation/a", {key("Ctrl+9")} },
        { "NOTATION_SELECTION", "command://notation/b", {} }
    } };
    const auto state = encodeNamedPresetOverrides(custom);
    ASSERT_TRUE(state);
    ScopedBundleSettings customStore(customPath);
    ASSERT_TRUE(customStore.compareAndSet({}, *state));
    ScopedBundleSettings reopened(customPath);
    const auto saved = reopened.read();
    const auto roundtrip = decodeNamedPresetOverrides(ID, saved.value(QStringLiteral("value")).toMap());
    ASSERT_TRUE(roundtrip);
    ASSERT_EQ(roundtrip->rows.size(), 2);
    EXPECT_EQ(roundtrip->rows.front().shortcuts, custom.rows.front().shortcuts);
    EXPECT_TRUE(roundtrip->rows.back().shortcuts.empty()); // An explicit unbind, not an absent override.
    EXPECT_FALSE(customStore.compareAndSet({}, {})); // CAS protects a concurrent edit.
    EXPECT_FALSE(decodeNamedPresetOverrides({ ID.ownerUri, QStringLiteral("other") }, *state));
    QFile native(stockPath);
    ASSERT_TRUE(native.open(QIODevice::ReadOnly));
    EXPECT_EQ(native.readAll(), nativeValue);
}

TEST(NamedPresetProvider, OverrideCodecRejectsForeignFieldsAndUnsafeShapes)
{
    const NamedPresetOverrides custom { ID, {{ "NOTATION", "command://notation/a", {key("Ctrl+9")} }} };
    const auto state = encodeNamedPresetOverrides(custom);
    ASSERT_TRUE(state);
    auto foreign = *state;
    foreign.insert(QStringLiteral("schema"), QStringLiteral("1"));
    EXPECT_FALSE(decodeNamedPresetOverrides(ID, foreign));
    foreign = *state;
    foreign.insert(QStringLiteral("extra"), false);
    EXPECT_FALSE(decodeNamedPresetOverrides(ID, foreign));
    auto duplicate = custom;
    duplicate.rows.push_back(duplicate.rows.front());
    EXPECT_FALSE(encodeNamedPresetOverrides(duplicate));
    const auto empty = encodeNamedPresetOverrides({ ID, {} });
    ASSERT_TRUE(empty);
    ASSERT_TRUE(decodeNamedPresetOverrides(ID, *empty));
    EXPECT_TRUE(decodeNamedPresetOverrides(ID, *empty)->rows.empty());
}
}

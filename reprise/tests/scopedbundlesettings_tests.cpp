// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>
#include <QTemporaryDir>
#include <QJSValue>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QtTest/QTest>
#include <QQuickItem>
#include <QQuickWindow>
#include <QCoreApplication>
#include <QGuiApplication>
#include <array>
#include <cmath>
#include <QFile>
#include <memory>
#include <filesystem>

#include "scopedbundlesettings.h"
#include "stockpaletteicons.h"
#include "scopededitoroffer.h"
#include "standaloneshortcutsoutcome.h"
#include "scopededitoroffer.h"
#include "trustedbundlepaths.h"
#include "installedmoduleasset.h"
#include "toolbarvisibilitypolicy.h"

#include "stubs/shortcuts_v2/shortcutsregisterstub.h"
#include "ui/api/themeapi.h"
#include "ui/internal/navigationcontroller.h"
#include "ui/internal/uiengine.h"
#include "ui/tests/mocks/uiconfigurationmock.h"
#include "ui/tests/mocks/mainwindowmock.h"
#include "ui/iwindowscontroller.h"
#include "interactive/tests/mocks/interactivemock.h"

namespace reprise {

namespace {
// Use the production QML engine, theme and navigation. The only substitute is
// the theme settings provider and shortcut register so no user profile is accessed.
class NativeEditorEngine
{
public:
    explicit NativeEditorEngine(QQuickWindow* window = nullptr)
    {
        using namespace muse::ui;
        using ::testing::_;
        using ::testing::Return;
        using ::testing::ReturnRef;

        m_colors.codeKey = LIGHT_THEME_CODE;
        for (auto key : { BACKGROUND_PRIMARY_COLOR, BACKGROUND_SECONDARY_COLOR, BACKGROUND_TERTIARY_COLOR,
                          BACKGROUND_QUARTERNARY_COLOR, POPUP_BACKGROUND_COLOR, TEXT_FIELD_COLOR, BUTTON_COLOR }) {
            m_colors.values.insert(key, QStringLiteral("#f0f0f0"));
        }
        for (auto key : { STROKE_COLOR, FONT_PRIMARY_COLOR, FONT_SECONDARY_COLOR, LINK_COLOR, FOCUS_COLOR, ACCENT_COLOR }) {
            m_colors.values.insert(key, QStringLiteral("#262626"));
        }
        for (auto key : { BORDER_WIDTH, NAVIGATION_CONTROL_BORDER_WIDTH, ACCENT_OPACITY_NORMAL, ACCENT_OPACITY_HOVER,
                          ACCENT_OPACITY_HIT, BUTTON_OPACITY_NORMAL, BUTTON_OPACITY_HOVER, BUTTON_OPACITY_HIT,
                          ITEM_OPACITY_DISABLED }) {
            m_colors.values.insert(key, 1.0);
        }

        auto config = std::make_shared<::testing::NiceMock<UiConfigurationMock>>();
        ON_CALL(*config, currentTheme()).WillByDefault(ReturnRef(m_colors));
        ON_CALL(*config, fontSize(_)).WillByDefault(Return(13));
        ON_CALL(*config, iconsFontSize(_)).WillByDefault(Return(16));
        ON_CALL(*config, musicalFontSize()).WillByDefault(Return(24));
        ON_CALL(*config, musicalTextFontSize()).WillByDefault(Return(13));
        ON_CALL(*config, flickableMaxVelocity()).WillByDefault(Return(1800));
        m_theme.configuration.set(config);
        m_theme.init();

        muse::modularity::ioc(m_context)->registerExport<INavigationController>(
            "editor-tests", std::make_shared<NavigationController>(m_context));
        // The Windows build uses the global command shortcut register (v2).
        auto* registry = muse::modularity::globalIoc();
        if (window) {
            class TestWindows final : public IWindowsController {
            public:
                void regWindow(WId) override {}
                void unregWindow(WId) override {}
                QRect mainWindowTitleBarMoveArea() const override { return {}; }
                void setMainWindowTitleBarMoveArea(const QRect&) override {}
            };
            auto main = std::make_shared<::testing::NiceMock<MainWindowMock>>();
            ON_CALL(*main, qWindow()).WillByDefault(Return(static_cast<QWindow*>(window)));
            ON_CALL(*main, screen()).WillByDefault([window] { return window->screen(); });
            auto interactive = std::make_shared<::testing::NiceMock<muse::InteractiveMock>>();
            ON_CALL(*interactive, topWindow()).WillByDefault(Return(static_cast<QWindow*>(window)));
            auto* context = muse::modularity::ioc(m_context);
            context->registerExport<IMainWindow>("editor-tests", main);
            context->registerExport<muse::IInteractive>("editor-tests", interactive);
            context->registerExport<IWindowsController>("editor-tests", std::make_shared<TestWindows>());
            if (!registry->resolve<IUiConfiguration>("editor-tests")) {
                m_uiConfiguration = config;
                registry->registerExport<IUiConfiguration>("editor-tests", config);
            }
        }
        if (!registry->resolve<muse::shortcuts::ICommandShortcutsRegister>("editor-tests")) {
            m_shortcuts = std::make_shared<muse::shortcuts::ShortcutsRegisterStub>();
            registry->registerExport<muse::shortcuts::ICommandShortcutsRegister>("editor-tests", m_shortcuts);
        }
        m_uiEngine = std::make_unique<UiEngine>(m_context);
        m_uiEngine->setTheme(&m_theme);
        m_uiEngine->init();
    }

    ~NativeEditorEngine()
    {
        m_uiEngine.reset();
        if (m_shortcuts) {
            muse::modularity::globalIoc()->unregisterIfRegistered<muse::shortcuts::ICommandShortcutsRegister>("editor-tests", m_shortcuts);
        }
        if (m_uiConfiguration) {
            muse::modularity::globalIoc()->unregisterIfRegistered<muse::ui::IUiConfiguration>("editor-tests", m_uiConfiguration);
        }
        muse::modularity::removeIoC(m_context);
    }

    QQmlEngine* engine() const { return m_uiEngine->qmlEngine(); }

private:
    muse::modularity::ContextPtr m_context = std::make_shared<muse::modularity::Context>(1001);
    muse::ui::ThemeInfo m_colors;
    muse::api::ThemeApi m_theme { nullptr };
    std::shared_ptr<muse::shortcuts::ICommandShortcutsRegister> m_shortcuts;
    std::unique_ptr<muse::ui::UiEngine> m_uiEngine;
    std::shared_ptr<muse::ui::IUiConfiguration> m_uiConfiguration;
};
}

TEST(ScopedBundleSettingsTests, StockPalettePortIsOptInReadOnlyAndRevocable)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto source = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Fixture.qml")));
    const auto storage = directory.filePath(QStringLiteral("prefs.ini"));
    const auto title = QStringLiteral("Fixture");
    ScopedEditorOffer offers;
    const auto binding = QList<ScopedEditorOffer::Binding> {
        { QStringLiteral("panelStorage"), storage, []() { return true; } }
    };
    const auto allowed = []() { return true; };
    const auto normal = ScopedEditorOffer::issueBound(source, title, binding, allowed);
    EXPECT_FALSE(offers.take(normal).value(QStringLiteral("ports")).toMap().contains(QStringLiteral("stockPalettes")));
    bool editorLive = true;
    const auto context = std::make_shared<muse::modularity::Context>(1);
    const auto scope = [&editorLive]() { return editorLive; };
    const auto ticket = ScopedEditorOffer::issueBound(source, title, binding, scope, false, context);
    ASSERT_FALSE(ticket.isEmpty());
    const auto ports = offers.take(ticket).value(QStringLiteral("ports")).toMap();
    auto* port = qobject_cast<StockPaletteIcons*>(ports.value(QStringLiteral("stockPalettes")).value<QObject*>());
    ASSERT_NE(port, nullptr);
    EXPECT_EQ(port->metaObject()->indexOfMethod("apply(QString,QString)"), -1);
    EXPECT_TRUE(port->icon(QStringLiteral("invalid"), QStringLiteral("slur"), {}).isEmpty());
    EXPECT_TRUE(offers.take(ticket).isEmpty());
    editorLive = false;
    EXPECT_TRUE(port->icon(QStringLiteral("lines"), QStringLiteral("slur"), {}).isEmpty());
    ScopedEditorOffer::revoke(ticket);
    EXPECT_TRUE(port->icon(QStringLiteral("lines"), QStringLiteral("slur"), {}).isEmpty());
}

TEST(ScopedBundleSettingsTests, StandaloneShortcutsOutcomeNeedsGrantedSuccessfulEditorAndExactBoolean)
{
    EXPECT_TRUE(requestsStandaloneShortcuts(true, true, muse::Val(true)));
    EXPECT_FALSE(requestsStandaloneShortcuts(false, true, muse::Val(true)));
    EXPECT_FALSE(requestsStandaloneShortcuts(true, false, muse::Val(true)));
    EXPECT_FALSE(requestsStandaloneShortcuts(true, true, muse::Val(false)));
    EXPECT_FALSE(requestsStandaloneShortcuts(true, true, muse::Val(1)));
    EXPECT_FALSE(requestsStandaloneShortcuts(true, true, muse::Val("shortcuts")));
}

TEST(ScopedBundleSettingsTests, StandaloneShortcutsCapabilityIsOptInAndSingleUse)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto source = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Settings.qml")));
    const auto storage = directory.filePath(QStringLiteral("prefs.ini"));
    const auto title = QStringLiteral("Fixture");
    ScopedEditorOffer offers;
    const auto normal = ScopedEditorOffer::issue(source, storage, title);
    ASSERT_FALSE(normal.isEmpty());
    EXPECT_FALSE(offers.take(normal).contains(QStringLiteral("shortcutNavigationAvailable")));
    const auto granted = ScopedEditorOffer::issue(source, storage, title, nullptr, true);
    ASSERT_FALSE(granted.isEmpty());
    EXPECT_TRUE(offers.take(granted).value(QStringLiteral("shortcutNavigationAvailable")).toBool());
    EXPECT_TRUE(offers.take(granted).isEmpty());
}

TEST(ScopedBundleSettingsTests, ReopensDurableValueAndRejectsStaleWrite)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString file = directory.filePath(QStringLiteral("scoped/config.ini"));
    ScopedBundleSettings first(file);
    const auto fresh = first.read();
    EXPECT_TRUE(fresh.value(QStringLiteral("revision")).toString().isEmpty());
    const QVariantMap assigned { { "A:Q", "S" } };
    ASSERT_TRUE(first.compareAndSet(fresh.value(QStringLiteral("revision")).toString(), assigned));

    ScopedBundleSettings reopened(file);
    const auto durable = reopened.read();
    EXPECT_EQ(durable.value(QStringLiteral("value")).toMap(), assigned);
    EXPECT_FALSE(first.compareAndSet(fresh.value(QStringLiteral("revision")).toString(), {}));
    EXPECT_EQ(reopened.read().value(QStringLiteral("value")).toMap(), assigned);
    EXPECT_TRUE(reopened.compareAndSet(durable.value(QStringLiteral("revision")).toString(), {}));
    EXPECT_TRUE(first.read().value(QStringLiteral("value")).toMap().isEmpty());
}

TEST(ScopedBundleSettingsTests, DeclarativeToolbarKeysPreserveVisibilityPrecedence)
{
    const auto keys = toolbarVisibilityKeys("hideAll", "overrides", "hiddenModuleActions");
    ASSERT_TRUE(keys);
    EXPECT_FALSE(toolbarVisibilityKeys("../foreign", "overrides", "hiddenModuleActions"));
    EXPECT_FALSE(toolbarVisibilityKeys("same", "same", "other"));
    EXPECT_FALSE(toolbarVisibilityKeys("hideAll", "overrides", QStringLiteral("bad\n")));

    const QVariantMap overrides {{QStringLiteral("show"), true}, {QStringLiteral("hide"), false},
                                {QStringLiteral("nonBoolean"), QStringLiteral("true")}};
    QVariantMap product {{keys->visibilityOverrides, overrides}};
    EXPECT_EQ(toolbarVisibilityOverride(product, "show", *keys), std::optional<bool>(false));
    EXPECT_EQ(toolbarVisibilityOverride(product, "hide", *keys), std::optional<bool>(true));
    EXPECT_FALSE(toolbarVisibilityOverride(product, "nonBoolean", *keys).has_value());
    EXPECT_FALSE(toolbarVisibilityOverride(product, "absent", *keys).has_value());
    product.insert(keys->hideAll, true);
    EXPECT_EQ(toolbarVisibilityOverride(product, "show", *keys), std::optional<bool>(true));

    const QVariantMap module {{keys->moduleHiddenActions, QVariantMap{{QStringLiteral("action"), true}}}};
    EXPECT_TRUE(toolbarButtonHidden(module, "action", keys->moduleHiddenActions));
    EXPECT_FALSE(toolbarButtonHidden(module, "action")); // Standalone pilot's own legacy key.
}

TEST(ScopedBundleSettingsTests, ToolbarPreferencesRoundTripThroughRealQmlAndStorage)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString file = directory.filePath(QStringLiteral("bundle.ini"));
    const QString code = QStringLiteral("computer-keyboard-toolbar");
    ScopedBundleSettings first(file);
    const QVariantMap initial {
        { QStringLiteral("hiddenToolbarActions"), QVariantMap {
                { QStringLiteral("another-action"), true }, { code, QStringLiteral("true") }
            } },
        { QStringLiteral("unrelated"), 42 }
    };
    ASSERT_TRUE(first.compareAndSet(QString(), initial));
    EXPECT_FALSE(toolbarButtonHidden(initial, code)); // Exact bool, not truthy.
    const auto editor = QUrl::fromLocalFile(QStringLiteral(reprise_bridge_tests_DATA_ROOT
                                                          "/../speed-entry/ToolbarPreferences.qml"));
    NativeEditorEngine fixture;
    QQmlEngine::setObjectOwnership(&first, QQmlEngine::CppOwnership);
    QQmlComponent component(fixture.engine(), editor);
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
    std::unique_ptr<QObject> dialog(component.createWithInitialProperties({{ "storage", QVariant::fromValue(&first) }}));
    ASSERT_TRUE(dialog) << component.errorString().toStdString();
    auto* button = dialog->findChild<QObject*>(QStringLiteral("showSpeedEntryButton"));
    ASSERT_TRUE(button);
    EXPECT_TRUE(button->property("checked").toBool());
    ASSERT_TRUE(button->setProperty("checked", false));
    ASSERT_TRUE(QMetaObject::invokeMethod(dialog.get(), "apply"));

    ScopedBundleSettings reopened(file);
    const auto persisted = reopened.read().value(QStringLiteral("value")).toMap();
    EXPECT_TRUE(toolbarButtonHidden(persisted, code));
    EXPECT_TRUE(toolbarButtonHidden(persisted, QStringLiteral("another-action")));
    EXPECT_FALSE(toolbarButtonHidden(persisted, QStringLiteral("computer-keyboard")));
    EXPECT_EQ(persisted.value(QStringLiteral("unrelated")).toInt(), 42);
}


TEST(ScopedBundleSettingsTests, ClefReorderSurvivesFirstWriteAndReopen)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString file = directory.filePath(QStringLiteral("extension-preferences/"
        "c908f616a627dda26a9578949cfad4f072a96cf6389605b2a4177f1f99761b42.ini"));
    ScopedBundleSettings storage(file);
    NativeEditorEngine fixture;
    QQmlEngine::setObjectOwnership(&storage, QQmlEngine::CppOwnership);
    QQmlComponent score(fixture.engine());
    score.setData(R"(import QtQml
        QtObject {
            function clefContext() { return {staffGroup: "standard", currentClef: "G"} }
            function clefMeasureCount() { return 1 }
        })", QUrl());
    ASSERT_TRUE(score.isReady()) << score.errorString().toStdString();
    const std::unique_ptr<QObject> scorePort(score.create());
    ASSERT_TRUE(scorePort) << score.errorString().toStdString();
    QQmlComponent component(fixture.engine(), QUrl::fromLocalFile(
                                QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../clef-picker/Picker.qml")));
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
    const auto editor = [&]() {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            { "storage", QVariant::fromValue(static_cast<QObject*>(&storage)) },
            { "scoreEdits", QVariant::fromValue(scorePort.get()) }
        }));
    };
    auto dialog = editor();
    ASSERT_TRUE(dialog) << component.errorString().toStdString();
    ASSERT_TRUE(QMetaObject::invokeMethod(dialog.get(), "reorderClefs",
        Q_ARG(QVariant, QVariant(false)), Q_ARG(QVariant, QVariant(QStringLiteral("G"))),
        Q_ARG(QVariant, QVariant(QStringLiteral("G8va")))));
    const QVariantMap committed = storage.read();
    EXPECT_FALSE(committed.value("revision").toString().isEmpty());
    const QVariantList order = committed.value("value").toMap().value("clefPrimaryOrder")
        .toMap().value("standard").toList();
    ASSERT_FALSE(order.isEmpty());
    EXPECT_NE(order.first().toString(), QStringLiteral("G"));
    EXPECT_TRUE(dialog->property("status").toString().isEmpty());
    dialog.reset();
    auto reopened = editor();
    ASSERT_TRUE(reopened);
    const auto visible = reopened->property("orderedPrimary").value<QJSValue>().property(0);
    EXPECT_EQ(visible.property("id").toString(), order.first().toString());
}


TEST(ScopedBundleSettingsTests, SmartShapeFavoritesSurviveRealQmlEditorAndSettingsReopen)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString file = directory.filePath(QStringLiteral("bundle.ini"));
    const auto editor = QUrl::fromLocalFile(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/Catalog.qml"));
    const QString id = QStringLiteral("fifteenth-below");
    {
        ScopedBundleSettings first(file);
        QQmlEngine engine;
        QQmlEngine::setObjectOwnership(&first, QQmlEngine::CppOwnership);
        QQmlComponent component(&engine, editor);
        ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
        std::unique_ptr<QObject> dialog(component.createWithInitialProperties({{ "storage", QVariant::fromValue(&first) }}));
        ASSERT_TRUE(dialog) << component.errorString().toStdString();
        ASSERT_TRUE(dialog->setProperty("chosen", id));
        ASSERT_TRUE(QMetaObject::invokeMethod(dialog.get(), "flipFavorite", Q_ARG(QVariant, QVariant(id))));
        ASSERT_TRUE(QMetaObject::invokeMethod(dialog.get(), "acceptSelection"));
        const auto persisted = first.read().value(QStringLiteral("value")).toMap();
        EXPECT_EQ(persisted.value(QStringLiteral("smartShapeChoice")).toString(), id);
        const auto favorites = persisted.value(QStringLiteral("smartShapeFavorites")).toList();
        ASSERT_EQ(favorites.size(), 14); // 13 historical defaults, plus fifteenth-below.
        EXPECT_EQ(favorites.constLast().toString(), id);
    }
    {
        ScopedBundleSettings reopened(file);
        QQmlEngine engine;
        QQmlEngine::setObjectOwnership(&reopened, QQmlEngine::CppOwnership);
        QQmlComponent component(&engine, editor);
        ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
        std::unique_ptr<QObject> dialog(component.createWithInitialProperties({{ "storage", QVariant::fromValue(&reopened) }}));
        ASSERT_TRUE(dialog) << component.errorString().toStdString();
        EXPECT_EQ(dialog->property("chosen").toString(), id);
        const auto favoriteProperty = dialog->property("favorites");
        const auto favorites = favoriteProperty.metaType() == QMetaType::fromType<QJSValue>()
                               ? favoriteProperty.value<QJSValue>().toVariant().toList() : favoriteProperty.toList();
        ASSERT_EQ(favorites.size(), 14); // 13 historical defaults, plus fifteenth-below.
        EXPECT_EQ(favorites.constLast().toString(), id);
        ASSERT_TRUE(QMetaObject::invokeMethod(dialog.get(), "flipFavorite", Q_ARG(QVariant, QVariant(id))));
        ASSERT_TRUE(QMetaObject::invokeMethod(dialog.get(), "acceptSelection"));
        EXPECT_EQ(reopened.read().value(QStringLiteral("value")).toMap().value(QStringLiteral("smartShapeFavorites")).toList().size(), 13);
    }
}

TEST(ScopedBundleSettingsTests, EditorOffersCanBeConsumedAtMostOnce)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    ScopedEditorOffer adapter;
    const auto ticket = ScopedEditorOffer::issue(QUrl::fromLocalFile(directory.filePath(QStringLiteral("Editor.qml"))),
                                                 directory.filePath(QStringLiteral("settings.ini")), QStringLiteral("Editor"));
    ASSERT_FALSE(ticket.isEmpty());
    EXPECT_FALSE(adapter.take(QStringLiteral("guess")).contains(QStringLiteral("storage")));
    EXPECT_TRUE(adapter.take(ticket).contains(QStringLiteral("storage")));
    EXPECT_TRUE(adapter.take(ticket).isEmpty());
}


TEST(ScopedBundleSettingsTests, BoundEditorOffersDenyBeforeConsumptionAndDoNotCreateFiles)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto source = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Settings.qml")));
    const auto path = directory.filePath(QStringLiteral("scope.ini"));
    const auto title = QStringLiteral("Fixture");
    bool editor = false;
    bool owner = true;
    const auto authorizeEditor = [&] { return editor; };
    const QList<ScopedEditorOffer::Binding> bindings {
        { QStringLiteral("firstStorage"), path, [&] { return owner; } }
    };
    EXPECT_TRUE(ScopedEditorOffer::issueBound(source, title, bindings, authorizeEditor).isEmpty());
    editor = true;
    ScopedEditorOffer adapter;
    const auto ticket = ScopedEditorOffer::issueBound(source, title, bindings, authorizeEditor);
    ASSERT_FALSE(ticket.isEmpty());
    owner = false;
    EXPECT_TRUE(adapter.take(ticket).isEmpty());
    owner = true;
    EXPECT_TRUE(adapter.take(ticket).isEmpty());
    EXPECT_FALSE(QFile::exists(path));
    EXPECT_TRUE(ScopedEditorOffer::issueBound(source, title, {
        bindings.first(), { QStringLiteral("secondStorage"), path, [&] { return owner; } }
    }, authorizeEditor).isEmpty());
}

TEST(ScopedBundleSettingsTests, DesktopShortcutCapabilityIsOptInAndRevocable)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto source = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Settings.qml")));
    const auto path = directory.filePath(QStringLiteral("scope.ini"));
    const auto title = QStringLiteral("Fixture");
    bool active = true;
    const auto authorize = [&] { return active; };
    const QList<ScopedEditorOffer::Binding> bindings {
        { QStringLiteral("productStorage"), path, authorize }
    };
    ScopedEditorOffer adapter;
    EXPECT_FALSE(adapter.repriseDesktopShortcutAvailable());
    const auto ordinary = ScopedEditorOffer::issueBound(source, title, bindings, authorize);
    ASSERT_FALSE(ordinary.isEmpty());
    EXPECT_FALSE(adapter.take(ordinary).isEmpty());
    EXPECT_FALSE(adapter.repriseDesktopShortcutAvailable());

    const auto approved = ScopedEditorOffer::issueBound(source, title, bindings, authorize, false, {}, true);
    ASSERT_FALSE(approved.isEmpty());
    EXPECT_FALSE(adapter.take(approved).isEmpty());
#ifdef Q_OS_WIN
    EXPECT_TRUE(adapter.repriseDesktopShortcutAvailable());
#else
    EXPECT_FALSE(adapter.repriseDesktopShortcutAvailable());
#endif
    active = false;
    EXPECT_FALSE(adapter.repriseDesktopShortcutAvailable());
    active = true;
    EXPECT_FALSE(adapter.repriseDesktopShortcutAvailable());
    EXPECT_FALSE(QFile::exists(path));
    // No action invocation; this test never creates a real Desktop shortcut.
}

TEST(ScopedBundleSettingsTests, BoundPortsPreserveLegacyDataAndFailClosedOnRevocation)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto firstFile = directory.filePath(QStringLiteral("first.ini"));
    const auto secondFile = directory.filePath(QStringLiteral("second.ini"));
    ScopedBundleSettings first(firstFile);
    ScopedBundleSettings second(secondFile);
    ASSERT_TRUE(first.compareAndSet({}, {{ QStringLiteral("legacy"), 11 }}));
    ASSERT_TRUE(second.compareAndSet({}, {{ QStringLiteral("legacy"), 22 }}));
    bool editor = true;
    bool firstOwner = true;
    const auto issue = [&] {
        return ScopedEditorOffer::issueBound(
            QUrl::fromLocalFile(directory.filePath(QStringLiteral("Editor.qml"))), QStringLiteral("Fixture"),
            {{ QStringLiteral("firstStorage"), firstFile, [&] { return firstOwner; } },
             { QStringLiteral("secondStorage"), secondFile, [] { return true; } }},
            [&] { return editor; });
    };
    ScopedEditorOffer adapter;
    const auto ticket = issue();
    ASSERT_FALSE(ticket.isEmpty());
    const auto result = adapter.take(ticket);
    EXPECT_FALSE(result.contains(QStringLiteral("storage")));
    const auto ports = result.value(QStringLiteral("ports")).toMap();
    auto* a = qobject_cast<ScopedBundleSettings*>(ports.value(QStringLiteral("firstStorage")).value<QObject*>());
    auto* b = qobject_cast<ScopedBundleSettings*>(ports.value(QStringLiteral("secondStorage")).value<QObject*>());
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    const auto oldFirst = a->read();
    const auto oldSecond = b->read();
    EXPECT_EQ(oldFirst.value("value").toMap().value("legacy").toInt(), 11);
    EXPECT_EQ(oldSecond.value("value").toMap().value("legacy").toInt(), 22);
    firstOwner = false;
    EXPECT_FALSE(a->compareAndSet(oldFirst.value("revision").toString(), {}));
    firstOwner = true;
    EXPECT_TRUE(a->read().isEmpty());
    EXPECT_EQ(b->read(), oldSecond);
    editor = false;
    EXPECT_TRUE(b->read().isEmpty());
    editor = true;
    EXPECT_FALSE(b->compareAndSet(oldSecond.value("revision").toString(), {}));
    EXPECT_EQ(first.read(), oldFirst);
    EXPECT_EQ(second.read(), oldSecond);

    const auto closing = issue();
    ASSERT_FALSE(closing.isEmpty());
    const auto closingPorts = adapter.take(closing).value("ports").toMap();
    auto* c = qobject_cast<ScopedBundleSettings*>(closingPorts.value("firstStorage").value<QObject*>());
    ASSERT_TRUE(c);
    EXPECT_EQ(c->read(), oldFirst);
    ScopedEditorOffer::revoke(closing);
    EXPECT_TRUE(c->read().isEmpty());
    EXPECT_EQ(first.read(), oldFirst);
}


TEST(TrustedBundlePathsTests, NestedAssetReturnsOnlyTheInstalledModuleStorageIdentity)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QDir root(directory.path());
    ASSERT_TRUE(root.mkdir(QStringLiteral("metatools")));
    ASSERT_TRUE(root.mkdir(QStringLiteral("speed-entry")));
    for (const auto& name : { QStringLiteral("metatools/Preferences.qml"),
                              QStringLiteral("speed-entry/Preferences.qml") }) {
        QFile file(root.filePath(name));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write("{}"), 2);
    }
    static constexpr InstalledModuleScope modules[] {
        { "metatools", "extension://fixture/metatools" },
        { "speed-entry", "extension://fixture/speed-entry" }
    };
    const auto resolve = [&](const QString& name, const QString& suffix = QStringLiteral("qml")) {
        return containedInstalledModuleAsset(root.canonicalPath(), name, suffix, modules);
    };
    const auto meta = resolve(QStringLiteral("metatools/Preferences.qml"));
    const auto speed = resolve(QStringLiteral("speed-entry/Preferences.qml"));
    ASSERT_TRUE(meta);
    ASSERT_TRUE(speed);
    EXPECT_NE(meta->canonicalPath, speed->canonicalPath);
    EXPECT_EQ(meta->storageId, QStringLiteral("extension://fixture/metatools"));
    EXPECT_EQ(speed->storageId, QStringLiteral("extension://fixture/speed-entry"));
    for (const auto& bad : { QStringLiteral("./metatools/Preferences.qml"),
                             QStringLiteral("metatools/../speed-entry/Preferences.qml"),
                             QStringLiteral("metatools\\Preferences.qml"),
                             QStringLiteral("unregistered/Preferences.qml"),
                             QStringLiteral("METATOOLS/Preferences.qml"),
                             QStringLiteral("./Preferences.qml"),
                             root.filePath(QStringLiteral("metatools/Preferences.qml")) }) {
        EXPECT_FALSE(resolve(bad));
    }
    EXPECT_FALSE(resolve(QStringLiteral("metatools/Preferences.qml"), QStringLiteral("js")));
    constexpr InstalledModuleScope duplicate[] {
        { "metatools", "first" }, { "metatools", "second" }
    };
    EXPECT_FALSE(containedInstalledModuleAsset(root.canonicalPath(), QStringLiteral("metatools/Preferences.qml"),
                                               QStringLiteral("qml"), duplicate));
}


TEST(TrustedBundlePathsTests, FrameworkResolvedActionMustBeTheExactInstalledScript)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QTemporaryDir outside;
    ASSERT_TRUE(outside.isValid());
    QDir root(directory.path());
    for (const auto* module : {"product-info", "unregistered"}) {
        ASSERT_TRUE(root.mkdir(QString::fromLatin1(module)));
    }
    const QDir bundle(root.canonicalPath());
    const auto action = bundle.filePath(QStringLiteral("product-info/normal-mode.js"));
    const auto other = bundle.filePath(QStringLiteral("unregistered/normal-mode.js"));
    const auto form = bundle.filePath(QStringLiteral("product-info/popup.qml"));
    const auto outsideScript = QDir(outside.path()).filePath(QStringLiteral("normal-mode.js"));
    for (const auto& path : {action, other, form, outsideScript}) {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write("{}"), 2);
    }
    static constexpr InstalledModuleScope modules[] {
        {"product-info", "extension://fixture/product-info"}
    };
    const auto resolve = [&](const QString& path) {
        return containedInstalledAction(bundle.path(), path, modules);
    };
    // Framework resolvePaths prefixes the installed directory, unlike the
    // path originally declared in the manifest JSON.
    const auto result = resolve(action);
    ASSERT_TRUE(result);
    EXPECT_EQ(result->canonicalPath, action);
    EXPECT_EQ(result->storageId, QStringLiteral("extension://fixture/product-info"));
    const auto loaded = QFileInfo(bundle.path()).dir().path() + QStringLiteral("//")
                        + bundle.dirName() + QStringLiteral("/product-info/normal-mode.js");
    const auto withRedundantSeparator = resolve(loaded);
    ASSERT_TRUE(withRedundantSeparator);
    EXPECT_EQ(withRedundantSeparator->canonicalPath, action);
    EXPECT_FALSE(resolve(QStringLiteral("product-info/normal-mode.js")));
    EXPECT_FALSE(resolve(other));
    EXPECT_FALSE(resolve(form));
    EXPECT_FALSE(resolve(outsideScript));
    EXPECT_FALSE(resolve(bundle.filePath(QStringLiteral("unregistered/../product-info/normal-mode.js"))));
}

TEST(TrustedBundlePathsTests, EngineEntryGrantsOnlyOwnModuleBasenames)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QDir root(directory.path());
    ASSERT_TRUE(root.mkdir(QStringLiteral("metatools")));
    ASSERT_TRUE(root.mkdir(QStringLiteral("speed-entry")));
    for (const auto& name : { QStringLiteral("metatools/action.js"),
                              QStringLiteral("metatools/Edit.qml"),
                              QStringLiteral("speed-entry/OnlySpeed.qml"),
                              QStringLiteral("outside.js") }) {
        QFile file(root.filePath(name));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write("{}"), 2);
    }
    static constexpr InstalledModuleScope modules[] {
        { "metatools", "extension://fixture/metatools" },
        { "speed-entry", "extension://fixture/speed-entry" }
    };
    const auto base = root.canonicalPath();
    const auto entry = QDir(base).filePath(QStringLiteral("metatools/action.js"));
    const auto lookup = [&](const QString& name) {
        return containedAssetForInstalledEntry(base, entry, name, QStringLiteral("qml"), modules);
    };
    const auto editor = lookup(QStringLiteral("Edit.qml"));
    ASSERT_TRUE(editor);
    EXPECT_EQ(editor->storageId, QStringLiteral("extension://fixture/metatools"));
    EXPECT_FALSE(lookup(QStringLiteral("OnlySpeed.qml")));
    EXPECT_FALSE(lookup(QStringLiteral("../speed-entry/OnlySpeed.qml")));
    EXPECT_FALSE(lookup(QStringLiteral("speed-entry\\OnlySpeed.qml")));
    EXPECT_FALSE(containedAssetForInstalledEntry(base, QDir(base).filePath(QStringLiteral("outside.js")),
                                                QStringLiteral("Edit.qml"), QStringLiteral("qml"), modules));
    EXPECT_FALSE(containedAssetForInstalledEntry(base, QStringLiteral("metatools/action.js"),
                                                QStringLiteral("Edit.qml"), QStringLiteral("qml"), modules));
}

TEST(TrustedBundlePathsTests, NestedModuleDirectoryCannotAliasAnotherModule)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QDir root(directory.path());
    ASSERT_TRUE(root.mkdir(QStringLiteral("other")));
    const auto target = root.filePath(QStringLiteral("other"));
    QFile file(QDir(target).filePath(QStringLiteral("Preferences.qml")));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write("{}"), 2);
    file.close();
    std::error_code error;
    std::filesystem::create_directory_symlink(target.toStdWString(),
                                              root.filePath(QStringLiteral("metatools")).toStdWString(), error);
    if (error) {
        GTEST_SKIP() << "Directory symlink creation unavailable in this test environment";
    }
    static constexpr InstalledModuleScope modules[] { { "metatools", "extension://fixture/metatools" } };
    EXPECT_FALSE(containedInstalledModuleAsset(root.canonicalPath(), QStringLiteral("metatools/Preferences.qml"),
                                               QStringLiteral("qml"), modules));
}

TEST(TrustedBundlePathsTests, Api2ManifestFileAuthorizesEditorAndGestureForOnlyItsCaller)
{
    QTemporaryDir trusted;
    QTemporaryDir other;
    ASSERT_TRUE(trusted.isValid() && other.isValid());
    for (const auto& fixture : { trusted.filePath(QStringLiteral("manifest.json")),
                                 trusted.filePath(QStringLiteral("Assignments.qml")),
                                 trusted.filePath(QStringLiteral("articulations.js")),
                                 other.filePath(QStringLiteral("manifest.json")),
                                 other.filePath(QStringLiteral("Escaped.qml")) }) {
        QFile file(fixture);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write("{}"), 2);
    }
    const QString allowed = QDir(trusted.path()).canonicalPath();
    const QStringList allowlist { allowed };
    const QString manifest = trusted.filePath(QStringLiteral("manifest.json"));
    const QString bundle = authorizedBundle(trusted.path(), manifest, allowlist);
    // Mirrors ExtensionsLoader::manifest.path and ExtensionSession::bundlePath.
    ASSERT_EQ(bundle, allowed);
    EXPECT_EQ(containedBundleFile(bundle, QStringLiteral("Assignments.qml"), QStringLiteral("qml")),
              QFileInfo(trusted.filePath(QStringLiteral("Assignments.qml"))).canonicalFilePath());
    EXPECT_FALSE(containedBundleFile(bundle, QStringLiteral("articulations.js"), QStringLiteral("js")).isEmpty());
    EXPECT_TRUE(authorizedBundle(other.path(), manifest, allowlist).isEmpty());
    EXPECT_TRUE(authorizedBundle(trusted.path(), other.filePath(QStringLiteral("manifest.json")), allowlist).isEmpty());
    EXPECT_TRUE(authorizedBundle(trusted.path(), trusted.path(), allowlist).isEmpty());
    EXPECT_TRUE(authorizedBundle(trusted.path(), trusted.filePath(QStringLiteral("Assignments.qml")), allowlist).isEmpty());
    EXPECT_TRUE(authorizedBundle(trusted.path(), manifest, {}).isEmpty());
    EXPECT_TRUE(containedBundleFile(bundle, other.filePath(QStringLiteral("Escaped.qml")), QStringLiteral("qml")).isEmpty());
    EXPECT_TRUE(containedBundleFile(bundle, QStringLiteral("../Escaped.qml"), QStringLiteral("qml")).isEmpty());
    EXPECT_TRUE(containedBundleFile(bundle, QStringLiteral("..\\Escaped.qml"), QStringLiteral("qml")).isEmpty());
    EXPECT_TRUE(containedBundleFile(bundle, QStringLiteral("Assignments.qml"), QStringLiteral("js")).isEmpty());
}

TEST(TrustedBundlePathsTests, SymlinkCannotRedirectAManifestOrEditorOutsideTheBundle)
{
    QTemporaryDir trusted;
    QTemporaryDir other;
    ASSERT_TRUE(trusted.isValid() && other.isValid());
    const QString manifest = trusted.filePath(QStringLiteral("manifest.json"));
    const QString outside = other.filePath(QStringLiteral("manifest.json"));
    {
        QFile target(outside);
        ASSERT_TRUE(target.open(QIODevice::WriteOnly));
    }

    std::error_code error;
    std::filesystem::create_symlink(outside.toStdWString(), manifest.toStdWString(), error);
    if (error) {
        GTEST_SKIP() << "Symlink creation unavailable in this test environment";
    }
    const QString bundle = QDir(trusted.path()).canonicalPath();
    EXPECT_TRUE(authorizedBundle(trusted.path(), manifest, { bundle }).isEmpty());

    const QString editor = trusted.filePath(QStringLiteral("Assignments.qml"));
    std::filesystem::create_symlink(outside.toStdWString(), editor.toStdWString(), error);
    ASSERT_FALSE(error);
    EXPECT_TRUE(containedBundleFile(bundle, QStringLiteral("Assignments.qml"), QStringLiteral("qml")).isEmpty());
}
TEST(ScopedBundleSettingsTests, ActualMetatoolsQmlImportsPolicyAndAppliesOnlyOnOk)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    ScopedBundleSettings storage(directory.filePath(QStringLiteral("metatools.ini")));
    QQmlEngine::setObjectOwnership(&storage, QQmlEngine::CppOwnership);
    NativeEditorEngine fixture;
    QQmlComponent component(fixture.engine(), QUrl::fromLocalFile(
                                QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../metatools/Assignments.qml")));
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();

    const auto editor = [&]() {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            { "storage", QVariant::fromValue(static_cast<QObject*>(&storage)) }
        }));
    };
    const auto assignStaccato = [](QObject& root, const QString& key) {
        const auto session = root.property("session").value<QJSValue>();
        auto assign = session.property(QStringLiteral("assign"));
        return assign.isCallable() && assign.call({ QStringLiteral("A"), key, QStringLiteral("S") }).toBool();
    };
    const auto findVisual = [](auto&& self, QQuickItem* item, const QString& name) -> QQuickItem* {
        if (!item || item->objectName() == name) {
            return item;
        }
        for (auto* child : item->childItems()) {
            if (auto* found = self(self, child, name)) {
                return found;
            }
        }
        return nullptr;
    };
    const auto click = [&findVisual](QObject& root, const QString& name) {
        // Flickable reparents children visually through its content item.
        auto* button = findVisual(findVisual, qobject_cast<QQuickItem*>(&root), name);
        EXPECT_NE(button, nullptr) << name.toStdString();
        // FlatButton exposes clicked(var mouse); these handlers do not use mouse metadata.
        return button && QMetaObject::invokeMethod(button, "clicked", Q_ARG(QVariant, QVariant()));
    };

    auto cancelled = editor();
    ASSERT_TRUE(cancelled) << component.errorString().toStdString();
    ASSERT_TRUE(assignStaccato(*cancelled, QStringLiteral("B")));
    EXPECT_TRUE(click(*cancelled, QStringLiteral("metatoolsCancel")));
    EXPECT_TRUE(storage.read().value(QStringLiteral("value")).toMap().isEmpty());
    cancelled.reset();

    auto accepted = editor();
    ASSERT_TRUE(accepted) << component.errorString().toStdString();
    ASSERT_TRUE(assignStaccato(*accepted, QStringLiteral("D")));
    EXPECT_TRUE(click(*accepted, QStringLiteral("metatoolsAccept")));
    EXPECT_EQ(storage.read().value(QStringLiteral("value")).toMap().value(QStringLiteral("A:D")).toString(),
              QStringLiteral("S"));
    accepted.reset();

    auto reopened = editor();
    ASSERT_TRUE(reopened) << component.errorString().toStdString();
    const auto draft = reopened->property("draft").value<QJSValue>();
    EXPECT_EQ(draft.property(QStringLiteral("A:D")).toString(), QStringLiteral("S"));
    EXPECT_TRUE(draft.property(QStringLiteral("A:B")).isUndefined());
}

TEST(ScopedBundleSettingsTests, ActualPassageCopyQmlRespectsNativeControlValues)
{
    NativeEditorEngine fixture;
    auto* engine = fixture.engine();
    QQmlComponent component(engine);
    component.setData(R"QML(
        import QtQuick
        Item {
            width: 510
            height: 410
            property alias writes: fake.writes
            QtObject {
                id: fake
                property var writes: []
                function markingsOnly() { return false; }
                function copyLimits() { return { following: 3, below: 1 }; }
                function copyMultiple(down, count) {
                    writes = [...writes, [down, count]];
                    return "applied";
                }
            }
            PassageCopy {
                objectName: "copyDialog"
                anchors.fill: parent
                scoreEdits: fake
                storage: ({})
                languageTag: "en"
            }
        }
    )QML", QUrl::fromLocalFile(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../product-info/PassageCopyFixture.qml")));
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();

    auto wrapper = std::unique_ptr<QObject>(component.create());
    ASSERT_TRUE(wrapper) << component.errorString().toStdString();
    auto* editor = wrapper->findChild<QObject*>(QStringLiteral("copyDialog"));
    ASSERT_TRUE(editor);
    EXPECT_EQ(editor->property("bundleDialogTitle").toString(), QStringLiteral("Paste multiple copies"));
    EXPECT_EQ(editor->property("capacity").toInt(), 3);
    auto* direction = editor->findChild<QObject*>(QStringLiteral("targetCopyDirection"));
    auto* count = editor->findChild<QObject*>(QStringLiteral("targetCopyCount"));
    auto* confirm = editor->findChild<QObject*>(QStringLiteral("confirmTargetCopy"));
    ASSERT_TRUE(direction && count && confirm);
    ASSERT_TRUE(QMetaObject::invokeMethod(direction, "activated", Q_ARG(int, 1), Q_ARG(QVariant, QVariant(true))));
    EXPECT_EQ(editor->property("capacity").toInt(), 1);
    ASSERT_TRUE(QMetaObject::invokeMethod(count, "valueEdited", Q_ARG(QVariant, QVariant(15))));
    EXPECT_EQ(editor->property("effectiveCopies").toInt(), 1);
    auto writes = wrapper->property("writes").value<QJSValue>();
    EXPECT_EQ(writes.property(QStringLiteral("length")).toInt(), 0);
    ASSERT_TRUE(QMetaObject::invokeMethod(confirm, "clicked", Q_ARG(QVariant, QVariant())));
    writes = wrapper->property("writes").value<QJSValue>();
    EXPECT_EQ(writes.property(QStringLiteral("length")).toInt(), 1);
    EXPECT_TRUE(writes.property(0).property(0).toBool());
    EXPECT_EQ(writes.property(0).property(1).toInt(), 1);
}
TEST(ScopedBundleSettingsTests, ActualExpressionBadgePassesClickAndFoldKeepsConcurrentSettings)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QQuickWindow window;
    window.resize(670, 730);
    NativeEditorEngine fixture(&window);
    ScopedBundleSettings settings(directory.filePath(QStringLiteral("metatools.ini")));
    QQmlEngine::setObjectOwnership(&settings, QQmlEngine::CppOwnership);
    ASSERT_TRUE(settings.compareAndSet(QString(), {{QStringLiteral("unrelated"), 42}}));
    QQmlComponent component(fixture.engine(), QUrl::fromLocalFile(
                                QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../metatools/ExpressionsPicker.qml")));
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
    const QVariantMap props{{QStringLiteral("storage"), QVariant::fromValue(static_cast<QObject*>(&settings))},
                            {QStringLiteral("scoreEdits"), QVariant::fromValue(fixture.engine()->evaluate(
                                QStringLiteral("({canApplySelectedMark: function(){return true;}, "
                                               "selectedTempoInfo: function(){return ({});}})")))}};
    const auto load = [&] {
        std::unique_ptr<QObject> object(component.createWithInitialProperties(props));
        if (auto* item = qobject_cast<QQuickItem*>(object.get())) {
            item->setParentItem(window.contentItem());
            item->setSize(QSizeF(645, 700));
            window.show();
            QCoreApplication::processEvents();
        }
        return object;
    };
    auto editor = load();
    auto* item = qobject_cast<QQuickItem*>(editor.get());
    ASSERT_TRUE(item) << component.errorString().toStdString();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(180); // Allow the initial 135 ms palette-fold polish.
    const auto findVisual = [](auto&& self, QQuickItem* parent, const QString& name) -> QQuickItem* {
        if (parent->objectName() == name) return parent;
        for (auto* child : parent->childItems()) {
            if (auto* found = self(self, child, name)) return found;
        }
        return nullptr;
    };
    auto* tile = findVisual(findVisual, item, QStringLiteral("dynamic_p"));
    ASSERT_TRUE(tile);
    ASSERT_TRUE(tile->isEnabled()) << "The score port must supply an eligible annotation target";
    auto* badge = findVisual(findVisual, tile, QStringLiteral("metatoolBadge"));
    ASSERT_TRUE(badge);
    ASSERT_TRUE(badge->isVisible());
    EXPECT_EQ(badge->property("text").toString(), QStringLiteral("7"));
    ASSERT_GT(badge->width(), 0);
    ASSERT_GT(badge->height(), 0);
    const auto click = [&](QQuickItem* target) {
        const auto pos = target->mapToScene(QPointF(target->width() / 2, target->height() / 2));
        EXPECT_TRUE(QRectF(0, 0, window.width(), window.height()).contains(pos));
        SCOPED_TRACE(::testing::Message() << target->objectName().toStdString()
            << " at " << pos.x() << "," << pos.y() << " (" << target->width() << "x" << target->height()
            << "), active=" << window.isActive() << ", exposed=" << window.isExposed());
        ASSERT_EQ(target->window(), &window);
        ASSERT_TRUE(target->isVisible());
        ASSERT_TRUE(target->isEnabled());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, pos.toPoint());
        QCoreApplication::processEvents();
    };
    click(badge);
    EXPECT_EQ(item->property("chosen").toString(), QStringLiteral("p"))
        << "Badge center " << badge->mapToScene(badge->boundingRect().center()).x() << ","
        << badge->mapToScene(badge->boundingRect().center()).y() << "; tile enabled=" << tile->isEnabled();

    const auto snapshot = settings.read();
    auto value = snapshot.value(QStringLiteral("value")).toMap();
    value.insert(QStringLiteral("E:7"), QString());
    value.insert(QStringLiteral("concurrent"), 17);
    ASSERT_TRUE(settings.compareAndSet(snapshot.value(QStringLiteral("revision")).toString(), value));
    auto* staleHeading = findVisual(findVisual, item, QStringLiteral("expressionSection_dynamic"));
    ASSERT_TRUE(staleHeading);
    click(staleHeading);
    EXPECT_TRUE(item->property("orderConflict").toBool());
    EXPECT_EQ(settings.read().value(QStringLiteral("value")).toMap(), value);
    QCoreApplication::processEvents();
    EXPECT_FALSE(badge->isVisible());
    EXPECT_TRUE(badge->property("text").toString().isEmpty());

    auto* heading = findVisual(findVisual, item, QStringLiteral("expressionSection_dynamic"));
    ASSERT_TRUE(heading);
    ASSERT_TRUE(heading->isVisible());
    ASSERT_TRUE(heading->isEnabled());
    click(heading);
    value.insert(QStringLiteral("expressionClosedGroups"), QVariantMap{{QStringLiteral("dynamic"), true}});
    EXPECT_EQ(settings.read().value(QStringLiteral("value")).toMap(), value);
    editor.reset();
    editor = load();
    item = qobject_cast<QQuickItem*>(editor.get());
    ASSERT_TRUE(item);
    auto* reopenedHeading = findVisual(findVisual, item, QStringLiteral("expressionSection_dynamic"));
    ASSERT_TRUE(reopenedHeading && reopenedHeading->parentItem());
    const auto expanded = reopenedHeading->parentItem()->property("expanded");
    ASSERT_TRUE(expanded.isValid());
    EXPECT_FALSE(expanded.toBool());
}


TEST(ScopedBundleSettingsTests, ActualIntegratedPreferencesTabsAndDialogsPreserveDurableProfile)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QQuickWindow window;
    window.resize(670, 730);
    NativeEditorEngine fixture(&window);
    constexpr std::array names = { "productStorage", "speedEntryStorage", "metatoolsStorage",
                                   "clefStorage", "meterStorage", "keyStorage" };
    std::array<std::unique_ptr<ScopedBundleSettings>, names.size()> stores;
    std::array<QString, names.size()> paths;
    std::array<QVariantMap, names.size()> baseline;
    QVariantMap initialProperties;
    for (size_t i = 0; i < names.size(); ++i) {
        paths[i] = directory.filePath(QString::fromLatin1(names[i]) + QStringLiteral(".ini"));
        QVariantMap seed {{ QStringLiteral("unrelated"), int(i) }};
        if (i == 0) {
            seed.insert(QStringLiteral("hideRepriseToolbar"), true);
            seed.insert(QStringLiteral("hideDuplicateDynamics"), true);
            seed.insert(QStringLiteral("scoreShortcuts"), QVariantMap {{ QStringLiteral("accidentalParentheses"),
                                                                          QStringLiteral("Ctrl+J") }});
        } else if (i == 1) {
            seed.insert(QStringLiteral("measureNavigation"), false);
        } else if (i == 2) {
            seed.insert(QStringLiteral("A:S"), QStringLiteral("A"));
        } else if (i == 3) {
            seed.insert(QStringLiteral("useSelectedMeasures"), false);
        } else if (i == 5) {
            seed.insert(QStringLiteral("doubleBarline"), false);
        }
        ScopedBundleSettings legacy(paths[i]);
        ASSERT_TRUE(legacy.compareAndSet(QString(), seed));
        stores[i] = std::make_unique<ScopedBundleSettings>(paths[i]);
        baseline[i] = stores[i]->read();
        ASSERT_FALSE(baseline[i].value(QStringLiteral("revision")).toString().isEmpty());
        QQmlEngine::setObjectOwnership(stores[i].get(), QQmlEngine::CppOwnership);
        initialProperties.insert(QString::fromLatin1(names[i]), QVariant::fromValue(static_cast<QObject*>(stores[i].get())));
    }
    const auto unchanged = [&] {
        for (size_t i = 0; i < names.size(); ++i) {
            EXPECT_EQ(ScopedBundleSettings(paths[i]).read(), baseline[i]) << names[i];
        }
    };
    initialProperties.insert(QStringLiteral("languageTag"), QStringLiteral("en_US"));
    initialProperties.insert(QStringLiteral("shortcutNavigationAvailable"), true);
    initialProperties.insert(QStringLiteral("captureShortcut"),
                             QVariant::fromValue(fixture.engine()->evaluate(QStringLiteral("(function(){ return ''; })"))));
    initialProperties.insert(QStringLiteral("lookupShortcut"), QVariant::fromValue(fixture.engine()->evaluate(
                                 QStringLiteral("(function(){ return {exact:[],prefixes:[]}; })"))));
    QQmlComponent component(fixture.engine(), QUrl::fromLocalFile(
                                QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../product-info/IntegratedPreferences.qml")));
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
    std::unique_ptr<QObject> editor(component.createWithInitialProperties(initialProperties));
    ASSERT_TRUE(editor) << component.errorString().toStdString();
    auto* item = qobject_cast<QQuickItem*>(editor.get());
    ASSERT_TRUE(item);
    item->setParentItem(window.contentItem());
    item->setWidth(645);
    window.show();
    QCoreApplication::processEvents();
    EXPECT_EQ(item->property("currentTab").toInt(), 0);
    const auto findVisual = [](auto&& self, QQuickItem* parent, const QString& name) -> QQuickItem* {
        if (parent->objectName() == name) return parent;
        for (auto* child : parent->childItems()) {
            if (auto* found = self(self, child, name)) return found;
        }
        return nullptr;
    };
    const auto findItem = [&](const QString& name) {
        // Repeater inserts its delegates as visual siblings. Also allow
        // regular QObject children for components with a nonvisual owner.
        if (auto* visual = findVisual(findVisual, item, name)) return visual;
        return item->findChild<QQuickItem*>(name);
    };
    auto* toolbar = findItem(QStringLiteral("showRepriseToolbar"));
    auto* speedNav = findItem(QStringLiteral("speedEntry_measureNavigation"));
    ASSERT_TRUE(toolbar) << "showRepriseToolbar control missing";
    ASSERT_TRUE(speedNav) << "speedEntry_measureNavigation delegate missing";
    EXPECT_FALSE(toolbar->property("checked").toBool());
    EXPECT_FALSE(speedNav->property("checked").toBool());
    unchanged();

    auto* tabBar = findItem(QStringLiteral("reprisePreferencesTabs"));
    ASSERT_TRUE(tabBar);
    EXPECT_EQ(tabBar->property("count").toInt(), 4);
    for (const int index : { 1, 2, 3, 0, 1 }) {
        ASSERT_TRUE(tabBar->setProperty("currentIndex", index));
        QCoreApplication::processEvents();
        EXPECT_EQ(item->property("currentTab").toInt(), index);
        EXPECT_TRUE(std::isfinite(item->implicitHeight()));
        unchanged();
    }
    const auto visibleEditor = [](const QString& name) -> QWindow* {
        // StyledDialogView is reparented into its own QQuickView. The
        // top-level window is the public handle, not a child of the editor.
        const auto expected = name + QStringLiteral("_WindowView_QQuickView");
        for (auto* top : QGuiApplication::topLevelWindows()) {
            if (top->objectName() == expected && top->isVisible()) return top;
        }
        return nullptr;
    };
    for (const auto& pair : { std::pair{"repriseShortcutsConfigure", "repriseShortcutsPanel"},
                              std::pair{"metatoolsConfigure", "repriseMetaToolsPanel"} }) {
        auto* opener = findItem(QString::fromLatin1(pair.first));
        const auto name = QString::fromLatin1(pair.second);
        const bool shortcuts = name == QStringLiteral("repriseShortcutsPanel");
        ASSERT_TRUE(opener) << pair.first;
        ASSERT_TRUE(opener->isVisible()) << pair.first;
        EXPECT_EQ(visibleEditor(name), nullptr);
        if (shortcuts) EXPECT_FALSE(item->property("shortcutsExpanded").toBool());
        ASSERT_TRUE(QMetaObject::invokeMethod(opener, "clicked", Q_ARG(QVariant, QVariant())));
        QCoreApplication::processEvents();
        if (shortcuts) EXPECT_TRUE(item->property("shortcutsExpanded").toBool());
        auto* dialog = visibleEditor(name);
        ASSERT_TRUE(dialog) << pair.second;
        unchanged();
        EXPECT_TRUE(dialog->close());
        QCoreApplication::processEvents();
        EXPECT_EQ(visibleEditor(name), nullptr);
        if (shortcuts) EXPECT_FALSE(item->property("shortcutsExpanded").toBool());
        unchanged();
    }
    item->setWidth(375);
    QCoreApplication::processEvents();
    EXPECT_TRUE(std::isfinite(item->implicitHeight()));
    EXPECT_GT(item->implicitHeight(), 0);
    unchanged();
    editor.reset();
    window.close();
    unchanged();
}
} // namespace reprise

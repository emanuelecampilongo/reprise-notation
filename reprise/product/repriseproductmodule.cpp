// SPDX-License-Identifier: GPL-3.0-only

#include "repriseproductmodule.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QtQml>

#include "extensions/iextensionsregister.h"
#include "interactive/iinteractiveuriregister.h"
#include "global/iglobalconfiguration.h"
#include "global/settings.h"
#include "log.h"
#include "preferences/ipreferencespageprovider.h"
#include "translation.h"

#include "reprisepreset.h"
#include "productsettings.h"
#include "../runtime/modules/product/cleftool.h"
#include "../runtime/modules/product/smartshapepalette.h"

static void initRepriseProductDialogs()
{
    Q_INIT_RESOURCE(repriseproductdialogs);
}

namespace reprise {
namespace {
constexpr auto MODULE = "reprise_product";
const muse::extensions::ExtensionUri PRODUCT_PLUGIN("extension://reprise/product");
constexpr auto PROFILE_SEEN = "profile/initialized";
constexpr auto PLUGIN_INITIALIZED = "plugin/initialized";
}

muse::async::Notification productSettingsChanged()
{
    static muse::async::Notification notification;
    return notification;
}

QSettings productSettings()
{
    auto configuration = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>(MODULE);
    // Keep the sidecar beside AppData so the native factory reset can remove AppData independently.
    const QString appData = QDir::cleanPath(configuration->userAppDataPath().toQString());
    return QSettings(appData + ".reprise.ini", QSettings::IniFormat);
}

namespace {
class ReprisePreferencePages final : public mu::preferences::IPreferencesPageProvider
{
public:
    QList<mu::preferences::PreferencePageContribution> pages() const override
    {
        const auto config = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>(MODULE);
        if (!config) {
            return {};
        }
        const QDir bundle(QDir(config->appDataPath().toQString()).filePath("extensions/reprise-product"));
        const QFileInfo page(bundle.filePath("Preferences.qml"));
        if (!page.isFile() || QFileInfo(page.canonicalFilePath()).absolutePath() != bundle.canonicalPath()) {
            return {};
        }
        return { { "reprise", muse::qtrc("reprise/preferences", "Reprise Notation Preferences"),
                   muse::ui::IconCode::Code::SETTINGS_COG, QUrl::fromLocalFile(page.canonicalFilePath()).toString(),
                   "qrc:/qml/Reprise/PreferencesIcon.svg" } };
    }
};

class ReprisePreferencesModel : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE QVariantMap load() const
    {
        QSettings settings = productSettings();
        return { { "panel", pluginOptionEnabled(settings, PANEL) },
                 { "button", pluginOptionEnabled(settings, BUTTON) },
                 { "hidePalette", pluginOptionEnabled(settings, HIDE_PALETTE) },
                 { "finale", pluginOptionEnabled(settings, FINALE) },
                 { "keyButton", pluginOptionEnabled(settings, KEY_BUTTON) },
                 { "hideKeys", pluginOptionEnabled(settings, KEY_HIDE_PALETTE) },
                 { "finaleKey", pluginOptionEnabled(settings, KEY_FINALE) },
                 { "keyNaturals", pluginOptionEnabled(settings, KEY_NATURALS) },
                 { "keyDoubleBarline", pluginOptionEnabled(settings, KEY_DOUBLE_BARLINE) },
                 { "timeButton", pluginOptionEnabled(settings, TIME_BUTTON) },
                 { "hideTimes", pluginOptionEnabled(settings, TIME_HIDE_PALETTE) },
                 { "finaleTime", pluginOptionEnabled(settings, TIME_FINALE) },
                 { "smartButton", pluginOptionEnabled(settings, SHAPE_BUTTON) },
                 { "hideShapes", pluginOptionEnabled(settings, SHAPE_HIDE_PALETTE) },
                 { "articulationButton", pluginOptionEnabled(settings, ARTICULATION_BUTTON) },
                 { "hideArticulations", pluginOptionEnabled(settings, ARTICULATION_HIDE_PALETTE) },
                 { "expressionButton", pluginOptionEnabled(settings, EXPRESSION_BUTTON) },
                 { "hideExpressions", pluginOptionEnabled(settings, EXPRESSION_HIDE_PALETTE) },
                 { "repeatButton", pluginOptionEnabled(settings, REPEAT_BUTTON) },
                 { "hideRepeats", pluginOptionEnabled(settings, REPEAT_HIDE_PALETTE) },
                 { "repeatContextMenu", pluginOptionEnabled(settings, REPEAT_CONTEXT_MENU) } };
    }

    Q_INVOKABLE bool save(const QVariantMap& changes) const
    {
        QSettings settings = productSettings();
        const auto writeChanged = [&settings, &changes](const char* name, const char* key) {
            if (const auto it = changes.constFind(QString::fromLatin1(name)); it != changes.cend()) {
                settings.setValue(key, it.value().toBool());
            }
        };
        writeChanged("panel", PANEL);
        writeChanged("button", BUTTON);
        writeChanged("hidePalette", HIDE_PALETTE);
        writeChanged("finale", FINALE);
        writeChanged("keyButton", KEY_BUTTON);
        writeChanged("hideKeys", KEY_HIDE_PALETTE);
        writeChanged("finaleKey", KEY_FINALE);
        writeChanged("keyNaturals", KEY_NATURALS);
        writeChanged("keyDoubleBarline", KEY_DOUBLE_BARLINE);
        writeChanged("timeButton", TIME_BUTTON);
        writeChanged("hideTimes", TIME_HIDE_PALETTE);
        writeChanged("finaleTime", TIME_FINALE);
        writeChanged("smartButton", SHAPE_BUTTON);
        writeChanged("hideShapes", SHAPE_HIDE_PALETTE);
        writeChanged("articulationButton", ARTICULATION_BUTTON);
        writeChanged("hideArticulations", ARTICULATION_HIDE_PALETTE);
        writeChanged("expressionButton", EXPRESSION_BUTTON);
        writeChanged("hideExpressions", EXPRESSION_HIDE_PALETTE);
        writeChanged("repeatButton", REPEAT_BUTTON);
        writeChanged("hideRepeats", REPEAT_HIDE_PALETTE);
        writeChanged("repeatContextMenu", REPEAT_CONTEXT_MENU);
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            return false;
        }
        productSettingsChanged().notify();
        return true;
    }

    Q_INVOKABLE bool reapplyPreset()
    {
        return applyPreset();
    }
};

class ClefToolModel : public QObject, public muse::Contextable
{
    Q_OBJECT
    Q_PROPERTY(bool panelEnabled READ panelEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool buttonEnabled READ buttonEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(bool keyButtonEnabled READ keyButtonEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool keyActive READ keyActive NOTIFY stateChanged)
    Q_PROPERTY(bool timeButtonEnabled READ timeButtonEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool timeActive READ timeActive NOTIFY stateChanged)
    Q_PROPERTY(bool smartActive READ smartActive NOTIFY stateChanged)
    Q_PROPERTY(bool smartButtonEnabled READ smartButtonEnabled NOTIFY stateChanged)
    Q_PROPERTY(QObject* smartPalette READ smartPalette NOTIFY stateChanged)
    Q_PROPERTY(bool articulationActive READ articulationActive NOTIFY stateChanged)
    Q_PROPERTY(bool expressionActive READ expressionActive NOTIFY stateChanged)
    Q_PROPERTY(bool repeatActive READ repeatActive NOTIFY stateChanged)
    Q_PROPERTY(bool repeatButtonEnabled READ repeatButtonEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool expressionButtonEnabled READ expressionButtonEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool articulationButtonEnabled READ articulationButtonEnabled NOTIFY stateChanged)
    Q_PROPERTY(QObject* articulationPalette READ articulationPalette NOTIFY stateChanged)

public:
    explicit ClefToolModel(QObject* parent = nullptr)
        : QObject(parent), Contextable(muse::iocCtxForQmlObject(this)) {}

    Q_INVOKABLE void init()
    {
        const auto provider = muse::modularity::ioc(iocContext())->resolve<mu::appshell::INotationToolPanelProvider>(MODULE);
        m_tool = dynamic_cast<ClefTool*>(provider.get());
        if (m_tool) {
            connect(m_tool, &ClefTool::stateChanged, this, &ClefToolModel::stateChanged);
            emit stateChanged();
        }
    }

    bool panelEnabled() const { return m_tool && m_tool->panelEnabled(); }
    bool buttonEnabled() const { return m_tool && m_tool->buttonEnabled(); }
    bool active() const { return m_tool && m_tool->clefActive(); }
    bool keyButtonEnabled() const { return m_tool && m_tool->keyButtonEnabled(); }
    bool keyActive() const { return m_tool && m_tool->keyActive(); }
    bool timeButtonEnabled() const { return m_tool && m_tool->timeButtonEnabled(); }
    bool timeActive() const { return m_tool && m_tool->timeActive(); }
    bool smartActive() const { return m_tool && m_tool->smartActive(); }
    bool smartButtonEnabled() const { return m_tool && m_tool->smartButtonEnabled(); }
    QObject* smartPalette() const { return smartActive() ? m_tool->smartPalette() : nullptr; }
    Q_INVOKABLE void toggle() { if (m_tool) { m_tool->toggleClef(); } }
    Q_INVOKABLE void toggleKey() { if (m_tool) { m_tool->toggleKey(); } }
    Q_INVOKABLE void toggleTime() { if (m_tool) { m_tool->toggleTime(); } }
    Q_INVOKABLE void toggleSmart() { if (m_tool) { m_tool->toggleSmart(); } }
    bool articulationActive() const { return m_tool && m_tool->articulationActive(); }
    bool articulationButtonEnabled() const { return m_tool && m_tool->articulationButtonEnabled(); }
    bool repeatActive() const { return m_tool && m_tool->repeatActive(); }
    bool repeatButtonEnabled() const { return m_tool && m_tool->repeatButtonEnabled(); }
    Q_INVOKABLE void toggleRepeat() { if (m_tool) { m_tool->toggleRepeat(); } }
    Q_INVOKABLE QVariantList repeatOptions(bool graphics) const { return m_tool ? m_tool->repeatOptions(graphics) : QVariantList(); }
    Q_INVOKABLE QString repeatTargetLabel() const { return m_tool ? m_tool->repeatTargetLabel() : QString(); }
    Q_INVOKABLE bool repeatCustom() const { return m_tool && m_tool->repeatCustom(); }
    Q_INVOKABLE QString applyRepeat(const QString& id, const QString& passes, bool open)
    {
        return m_tool ? m_tool->applyRepeat(id, passes, open) : muse::qtrc("reprise/repeats", "Repeats are unavailable.");
    }
    bool expressionActive() const { return m_tool && m_tool->expressionActive(); }
    bool expressionButtonEnabled() const { return m_tool && m_tool->expressionButtonEnabled(); }
    Q_INVOKABLE void toggleExpression() { if (m_tool) { m_tool->toggleExpression(); } }
    QObject* articulationPalette() const
    {
        return expressionActive() ? m_tool->expressionPalette() : articulationActive() ? m_tool->articulationPalette() : nullptr;
    }
    Q_INVOKABLE QUrl articulationSource() const { return m_tool ? m_tool->articulationSource() : QUrl(); }
    Q_INVOKABLE void toggleArticulation() { if (m_tool) { m_tool->toggleArticulation(); } }
    Q_INVOKABLE QVariantMap expressionTempoInfo(const QString& groupId, const QString& toolId)
    {
        return m_tool ? m_tool->expressionTempoInfo(groupId, toolId) : QVariantMap();
    }
    Q_INVOKABLE bool applyArticulation(const QString& groupId, const QString& toolId, double tempoBpm = 0)
    {
        return m_tool && m_tool->applyArticulation(groupId, toolId, tempoBpm);
    }
    Q_INVOKABLE QObject* picker() const { return m_tool ? m_tool->picker() : nullptr; }
    Q_INVOKABLE QUrl pickerSource() const { return m_tool ? m_tool->pickerSource() : QUrl(); }

signals:
    void stateChanged();

private:
    QPointer<ClefTool> m_tool;
};

class RepriseProductContext final : public muse::modularity::IContextSetup
{
public:
    RepriseProductContext(const muse::modularity::ContextPtr& context, bool newProfile)
        : IContextSetup(context), m_newProfile(newProfile) {}

    void registerExports() override
    {
        m_clef = std::make_shared<ClefTool>(iocContext());
        ioc()->registerExport<mu::appshell::INotationToolPanelProvider>(MODULE, m_clef);
        ioc()->registerExport<mu::palette::IPaletteVisibilityFilter>(MODULE, m_clef);
        if (!qEnvironmentVariableIsSet("REPRISE_DEV_BUNDLE_DIR")
            && qEnvironmentVariableIntValue("REPRISE_INPUT_DIAGNOSTIC") != 1) {
            ioc()->registerExport<mu::notation::INotationViewInputHookProvider>(MODULE, m_clef);
        }
    }

    void onInit(const muse::IApplication::RunMode& mode) override
    {
        if (mode == muse::IApplication::RunMode::GuiApp) {
            m_clef->init();
        }
    }

    void onAllInited(const muse::IApplication::RunMode& mode) override
    {
        if (mode != muse::IApplication::RunMode::GuiApp) {
            return;
        }

        QSettings settings = productSettings();
        if (!settings.value(PROFILE_SEEN, false).toBool()) {
            if (m_newProfile && !applyPreset()) {
                LOGE() << "Unable to apply the initial Reprise preset";
            }
            settings.setValue(PROFILE_SEEN, true);
        }

        auto extensions = muse::modularity::globalIoc()->resolve<muse::extensions::IExtensionsRegister>(MODULE);
        if (extensions && extensions->exists(PRODUCT_PLUGIN) && !extensions->manifest(PRODUCT_PLUGIN).isRemovable
            && !settings.value(PLUGIN_INITIALIZED, false).toBool()) {
            extensions->setEnabled(PRODUCT_PLUGIN, true);
            settings.setValue(PLUGIN_INITIALIZED, true);
        }
        settings.sync();
    }

private:
    const bool m_newProfile;
    std::shared_ptr<ClefTool> m_clef;
};
}

std::string RepriseProductModule::moduleName() const
{
    return MODULE;
}

void RepriseProductModule::registerExports()
{
    globalIoc()->registerExport<mu::preferences::IPreferencesPageProvider>(MODULE, new ReprisePreferencePages);
}

void RepriseProductModule::resolveImports()
{
    auto registry = globalIoc()->resolve<muse::interactive::IInteractiveUriRegister>(MODULE);
    if (registry) {
        registry->registerQmlUri(ClefTool::pickerUri(), QStringLiteral("Reprise/ClefPickerHost.qml"));
        registry->registerQmlUri(ClefTool::articulationUri(), QStringLiteral("Reprise/ArticulationDialogHost.qml"));
        registry->registerQmlUri(ClefTool::repeatUri(), QStringLiteral("Reprise/RepeatDialog.qml"));
    }
}

void RepriseProductModule::registerResources()
{
    initRepriseProductDialogs();
}

void RepriseProductModule::registerUiTypes()
{
    qmlRegisterType<ReprisePreferencesModel>("Reprise.Product", 1, 0, "PreferencesModel");
    qmlRegisterType<ClefToolModel>("Reprise.Product", 1, 0, "ClefToolModel");
}

void RepriseProductModule::onPreInit(const muse::IApplication::RunMode& mode)
{
    if (mode == muse::IApplication::RunMode::GuiApp) {
        m_newProfile = !QFileInfo::exists(muse::settings()->filePath().toQString());
    }
}

muse::modularity::IContextSetup* RepriseProductModule::newContext(const muse::modularity::ContextPtr& context) const
{
    return new RepriseProductContext(context, m_newProfile);
}
}

#include "repriseproductmodule.moc"

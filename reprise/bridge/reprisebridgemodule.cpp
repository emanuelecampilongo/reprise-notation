// SPDX-License-Identifier: GPL-3.0-only
#include "reprisebridgemodule.h"
#include "bundledformatreader.h"
#include "bundlepreferencespolicy.h"
#include "toolbarvisibilitypolicy.h"
#include "appshell/iextensiontoolbarvisibility.h"
#include "appshell/iextensioninlinepanel.h"
#include "appshell/iextensioninputactivity.h"
#include "appshell/iinstalledextensiondefaults.h"
#include "preferences/ipreferencespageprovider.h"
#include "standaloneshortcutsoutcome.h"
#include "trustedformatreader.h"
#include "../runtime/installed-preference-layout.h"

#include <algorithm>
#include <functional>
#include <vector>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QQuickItem>
#include <QResource>
#include <QStringList>
#include <QtQml/qqml.h>

#include "api/iapiregister.h"
#include "extensions/extensionscommands.h"
#include "iglobalconfiguration.h"
#include "log.h"
#include "notation/inotationconfiguration.h"
#include "notationscene/notationcommands.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/icommandsregister.h"
#include "notationscene/imeasurecontextmenucontributions.h"
#include "languages/ilanguagesconfiguration.h"
#include <QLocale>
#include <QRegularExpression>
#include "playback/iplaybackcontroller.h"
#include "pointertoolrouter.h"
#include "scriptedpointertool.h"
#include "interactive/iinteractive.h"
#include "interactive/iinteractiveuriregister.h"
#include "scopedbundlesettings.h"
#include "scopededitoroffer.h"
#include "trustedbundlepaths.h"
#include "staffnotationedits.h"
#include "declaredscoredisplaycolors.h"
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
#include "installedpaletteviewfilter.h"
#endif
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
#include "midi/imidiinport.h"
#include "midiremote/imidiremote.h"
#endif
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
#include "installedshortcutprofiles.h"
#include "shortcuts_v2/icommandshortcutsregister.h"
#endif

static void initNotationPluginHostResources()
{
    Q_INIT_RESOURCE(notationpluginhost);
}

namespace reprise {
namespace {
class DiagnosticTool final : public PointerTool
{
public:
    bool begin(const QMouseEvent& event) override
    {
        if (event.modifiers() != Qt::AltModifier) {
            return false;
        }
        LOGI() << "Reprise input diagnostic: press captured";
        return true;
    }

    void move(const QMouseEvent&) override {}
    void finish(const QMouseEvent&) override { LOGI() << "Reprise input diagnostic: release captured"; }
    void cancel() override { LOGI() << "Reprise input diagnostic: gesture cancelled"; }
};

class ViewRouter final : public mu::notation::INotationViewInputHook
{
public:
    struct State {
        mu::notation::IControlledView& view;
        PointerToolRouter router;
        std::shared_ptr<ScriptedPointerTool> rhythmic;
        bool customInputOverlay = false;
        std::function<bool(bool)> escape;
        std::shared_ptr<ScriptedPointerTool> profile;
        std::function<void()> releasePointerOnNoteEntry;
        bool ordinaryPointer = false;
        mu::engraving::rendering::PaintOptions::DefaultItemColorOverride displayColors;
        Qt::MouseButtons rectangleButtons;
        std::function<bool(const QKeyEvent&)> profileCancel;
        PointerToolRouter entryAudition;

        void setProfile(std::shared_ptr<ScriptedPointerTool> tool)
        {
            entryAudition.setTool(tool);
            profile = std::move(tool);
        }
    };

    explicit ViewRouter(std::shared_ptr<State> state)
        : m_state(std::move(state))
    {
    }

    bool handleEvent(QEvent& event, bool eligible) override
    {
        if (eligible && (event.type() == QEvent::ShortcutOverride || event.type() == QEvent::KeyPress)
            && (handleProfileCancel(static_cast<const QKeyEvent&>(event))
                || handleToolEscape(static_cast<const QKeyEvent&>(event)))) return true;
        const auto type = event.type();
        const auto profile = m_state->profile;
        if (m_noteEntryContext && profile) {
            if (type == QEvent::KeyRelease && profile->profileAuditionKey(static_cast<const QKeyEvent&>(event))) return true;
            const bool mouse = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick
                               || type == QEvent::MouseMove || type == QEvent::MouseButtonRelease;
            auto& audition = m_state->entryAudition;
            // Do not hand a captured release to note input even if Space was released first.
            if (mouse && (profile->isProfileAuditionTracking() || audition.ownsPointerSequence())
                && audition.handleEvent(event, true)) return true;
        }
        if (profile
            && profile->profileNoteInputPointer(event, m_noteEntryContext && !m_state->rhythmic)) return true;
        if (m_noteEntryContext) {
            if (m_state->rhythmic && m_state->rhythmic->allowsPointerInNoteInput()
                && (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick
                    || type == QEvent::MouseMove || type == QEvent::MouseButtonRelease)) {
                return m_state->router.handleEvent(event, true);
            }
            const bool focusChanged = event.type() == QEvent::FocusOut || event.type() == QEvent::WindowDeactivate;
            // The view-owned modal result is never itself a score edit. Only
            // its owner retains the pending lease across this focus handoff.
            if (focusChanged && m_state->rhythmic && m_state->rhythmic->ownsScopedInputDialog()) return false;
            // The score owns normal note-entry pointer events. Sending every
            // key release and mouse event through the inactive pointer router
            // would reset the same profile's live keyboard state.
            if (!focusChanged || (profile && profile->ownsScopedInputDialog())) return false;
            m_state->entryAudition.suspend();
        }
        if (m_state->router.handleEvent(event, eligible)) return true;
        // An armed tool (including a contextual MetaTool assignment) has first refusal.
        return eligible && m_state->profile
               && (event.type() == QEvent::ShortcutOverride || event.type() == QEvent::KeyPress)
               && (m_state->profile->profileNoteKey(static_cast<const QKeyEvent&>(event), false)
                   || m_state->profile->profileEntryCommand(static_cast<const QKeyEvent&>(event),
                                                          !m_state->ordinaryPointer && !m_state->rhythmic,
                                                          !m_state->rhythmic && bool(m_state->releasePointerOnNoteEntry)));
    }
    mu::engraving::rendering::PaintOptions::DefaultItemColorOverride scoreDisplayColors() const override
    {
        return m_state->displayColors;
    }

    void setNoteEntryContext(bool active) override
    {
        if (m_noteEntryContext && !active) {
            m_state->entryAudition.suspend();
            if (m_state->rhythmic) m_state->rhythmic->resetInputState();
        }
        m_noteEntryContext = active;
    }
    void noteEntryModeChanged(bool active) override
    {
        const bool entering = active && !m_nativeNoteEntry;
        const bool leaving = !active && m_nativeNoteEntry;
        m_nativeNoteEntry = active;
        if (leaving && m_state->profile) m_state->profile->resetInputState();
        if (entering && m_state->ordinaryPointer) {
            // Cancel captured gestures even when the owner didn't request disarm.
            // Normal note input doesn't dispatch new gestures to ordinary pointer tools.
            // The release can refresh the views and replace its own callback.
            const auto release = m_state->releasePointerOnNoteEntry;
            m_state->router.suspend();
            if (release) release();
        }
    }
    bool handleNoteEntryKey(const QKeyEvent& event) override
    {
        if (m_state->profile && m_state->profile->profileAuditionKey(event)) return true;
        if (handleProfileCancel(event) || handleToolEscape(event)) return true;
        const auto tool = m_state->rhythmic;
        if (tool && tool->rhythmicKey(event)) return true;
        return m_state->profile && (m_state->profile->profileNoteKey(event, bool(tool))
                                    || (!tool && m_state->profile->profileEntryCommand(event)));
    }
    mu::notation::NoteInputPointerPolicy noteInputPointerPolicy() override
    {
        const auto tool = m_state->rhythmic;
        return tool && tool->useCursorOnlyPointerInNoteInput()
               ? mu::notation::NoteInputPointerPolicy::CursorOnly : mu::notation::NoteInputPointerPolicy::Native;
    }
    bool noteInputPreviewHeadOnly() override
    {
        return !m_state->rhythmic && m_state->profile && m_state->profile->profileNoteInputPreviewHeadOnly();
    }
    bool noteInputPreviewFollowsPointer() override
    {
        return !m_state->rhythmic && m_state->profile && m_state->profile->profileNoteInputPreviewFollowsPointer();
    }
    bool handleNoteInputPreview(const muse::PointF& pos) override
    {
        return !m_state->rhythmic && m_state->profile && m_state->profile->profileNoteInputPreviewAt(pos);
    }
    bool noteInputPreviewUsesPointerStaff() override
    {
        return !m_state->rhythmic && m_state->profile
               && m_state->profile->profileNoteInputPreviewOption(QStringLiteral("vertical"), QStringLiteral("pointer-staff"));
    }
    std::vector<muse::RectF> noteInputOverlay(const mu::notation::NoteInputOverlayGeometry& geometry) override
    {
        const auto tool = m_state->rhythmic;
        return tool && m_state->customInputOverlay ? tool->renderInputOverlay(geometry) : std::vector<muse::RectF>{};
    }
    Qt::MouseButtons rectangleSelectionButtons() const override { return m_state->rectangleButtons; }
    mu::notation::SelectedItemOverlayFilter selectedItemOverlayFilter() const override
    {
        if (!m_state->ordinaryPointer || m_noteEntryContext) return {};
        return m_state->router.selectedItemOverlayFilter();
    }
    void cancelGesture() override { m_state->entryAudition.suspend(); m_state->router.cancelGesture(); }
    void mouseUngrabbed() override { m_state->entryAudition.mouseUngrabbed(); m_state->router.mouseUngrabbed(); }

private:
    bool handleProfileCancel(const QKeyEvent& event)
    {
        static const bool keyQa = QCoreApplication::arguments().contains(QStringLiteral("--debug"));
        const bool trace = keyQa && event.keyCombination() == QKeyCombination(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_A);
        const bool focused = m_state->view.asItem()->hasActiveFocus();
        const bool modal = QGuiApplication::modalWindow() != nullptr;
        if (!m_state->profileCancel || !focused || modal) {
            if (trace) LOGI() << "Range QA: profile cancel unavailable; callback=" << bool(m_state->profileCancel)
                              << "; focus=" << focused << "; modal=" << modal;
            return false;
        }
        const auto interaction = m_state->view.notationInteraction();
        if (!interaction || interaction->isTextEditingStarted() || interaction->isEditingElement()
            || interaction->isGripEditStarted() || interaction->isDragStarted()) {
            if (trace) LOGI() << "Range QA: profile cancel blocked during editing";
            return false;
        }
        // The authorized macro can synchronously exit note entry or disarm the active lease.
        const auto cancel = m_state->profileCancel;
        const bool handled = cancel && cancel(event);
        if (trace) LOGI() << "Range QA: profile cancel; event=" << int(event.type()) << "; handled=" << handled;
        return handled;
    }

    bool handleToolEscape(const QKeyEvent& event)
    {
        if ((m_nativeNoteEntry && m_state->ordinaryPointer)
            || event.key() != Qt::Key_Escape || event.modifiers() != Qt::NoModifier
            || !m_state->view.asItem()->hasActiveFocus()) return false;
        // The callback can disarm the lease and replace itself during the call.
        const auto escape = m_state->escape;
        return escape && escape(event.type() == QEvent::KeyPress && !event.isAutoRepeat());
    }

    std::shared_ptr<State> m_state;
    bool m_noteEntryContext = false;
    bool m_nativeNoteEntry = false;
};

class InputHookProvider final : public mu::notation::INotationViewInputHookProvider,
                                public mu::appshell::IExtensionInlinePanel,
                                public mu::appshell::IExtensionInputActivity,
                                public mu::preferences::IPreferencesPageProvider, public muse::async::Asyncable,
                                public std::enable_shared_from_this<InputHookProvider>
{
public:
    InputHookProvider(QStringList trustedBundles, bool diagnostic)
        : m_trustedBundles(std::move(trustedBundles)), m_diagnostic(diagnostic)
    {
    }

    ~InputHookProvider() override
    {
        if (m_configuration) m_configuration->setNoteEntryMarkTargetOverride(this, std::nullopt);
        if (!m_inlineTicket.isEmpty()) ScopedEditorOffer::revoke(m_inlineTicket);
    }

    void init(const muse::modularity::ContextPtr& context)
    {
        auto* ioc = muse::modularity::ioc(context);
        m_extensions = ioc->resolve<muse::extensions::IExtensionsProvider>("reprise_bridge");
        m_project = ioc->resolve<mu::project::IProjectSession>("reprise_bridge");
        m_commands = ioc->resolve<muse::rcommand::ICommandDispatcher>("reprise_bridge");
        m_configuration = muse::modularity::globalIoc()->resolve<mu::notation::INotationConfiguration>("reprise_bridge");
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        auto* global = muse::modularity::globalIoc();
        m_shortcuts = global->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
        m_profiles = std::dynamic_pointer_cast<InstalledShortcutProfiles>(
            global->resolve<muse::shortcuts::IExternalShortcutPresets>("reprise_bridge"));
        if (m_shortcuts) m_shortcuts->currentPresetNameChanged().onReceive(this, [this](const std::string&) {
            refreshProfileViews();
        });
        if (m_profiles) m_profiles->availabilityChanged().onNotify(this, [this]() {
            refreshProfileViews();
        });
#endif
        scopedBundleSettingsChanged().onNotify(this, [this]() { refreshScoreDisplayColors(); });
        if (m_project) {
            m_project->currentNotationChanged().onNotify(this, [this]() { closeInlinePanel(); });
        }
        if (m_extensions) {
            m_extensions->enabledChanged().onReceive(this, [this](const muse::Uri& uri) {
                m_preferenceLeases.remove(QString::fromStdString(uri.toString()));
                if (uri.toString() == installedProduct.uri) refreshScoreDisplayColors();
                if (uri == m_inlineUri && !m_extensions->isEnabled(uri)) closeInlinePanel();
                if (uri == m_activeUri && !m_extensions->isEnabled(uri)) {
                    disarm();
                } else if (!m_activeUri.isValid()) {
                    refreshViews();
                }
            });
            m_extensions->manifestListChanged().onNotify(this, [this]() {
                m_preferenceLeases.clear();
                refreshScoreDisplayColors();
                closeInlinePanel();
                disarm();
                if (!m_activeUri.isValid()) refreshViews();
            });
        }
        refreshNoteInputMarkTarget();
    }

    std::unique_ptr<mu::notation::INotationViewInputHook> create(mu::notation::IControlledView& view) override
    {
        refreshNoteInputMarkTarget();
        auto state = std::make_shared<ViewRouter::State>(ViewRouter::State { view, {}, {}, false, {}, {}, {}, false, scoreDisplayColors(), rectangleSelectionButtons(), {}, {} });
        std::erase_if(m_views, [](const auto& weak) { return weak.expired(); });
        m_views.push_back(state);
        apply(*state);
        return std::make_unique<ViewRouter>(std::move(state));
    }

    bool handleNoteInputToolbarCommand(const QString& command) override
    {
        for (const auto& weak : m_views) {
            if (const auto state = weak.lock(); state && !state->rhythmic && state->profile) {
                // Retain a local lease: switching the input method may synchronously refresh the views.
                const auto profile = state->profile;
                if (profile->profileNoteInputToolbarCommand(command)) return true;
            }
        }
        return false;
    }

    bool noteInputDurationIndicatorHidden() override
    {
        for (const auto& weak : m_views) {
            if (const auto state = weak.lock(); state && !state->rhythmic && state->profile
                && state->profile->profileNoteInputDurationIndicatorHidden()) return true;
        }
        return false;
    }

    enum class PointerNoteInputPolicy { Native, Release, Exclusive };

    static bool contributionPreferenceEnabled(const muse::extensions::Manifest& manifest, const char* contribution,
                                               const muse::Uri& owner)
    {
        const auto rule = manifest.contributes.find(contribution);
        if (rule == manifest.contributes.end() || rule->second.size() != 1) return false;
        const auto& row = rule->second.front();
        if (row.size() == 1) return row.contains("behavior"); // Legacy unconditional declaration.
        if (row.size() != 2 || !row.contains("behavior") || !row.contains("setting")) return false;
        return scopedBooleanPreferenceEnabled(scopedBundleSettingsPath(owner.toString()), row.at("setting").toQString());
    }

    static PointerNoteInputPolicy pointerNoteInputPolicy(const muse::extensions::Manifest& manifest)
    {
        const auto transition = manifest.contributes.find("pointerOnNoteInput");
        if (transition == manifest.contributes.end() || transition->second.size() != 1) return PointerNoteInputPolicy::Native;
        const auto& row = transition->second.front();
        if (!row.contains("behavior") || row.size() > 2 || (row.size() == 2 && !row.contains("setting")))
            return PointerNoteInputPolicy::Native;
        const auto behavior = row.at("behavior").toQString();
        if (behavior == QStringLiteral("release")) return PointerNoteInputPolicy::Release;
        if (behavior == QStringLiteral("exclusive")) return PointerNoteInputPolicy::Exclusive;
        return PointerNoteInputPolicy::Native;
    }

    bool activate(const muse::api::ApiContext& caller, const QString& script, const QString& toolOption, bool toggle,
                  ScriptInputSource inputSource = ScriptInputSource::Pointer, bool customInputOverlay = false)
    {
        const auto uri = trustedCaller(caller);
        const auto asset = scopedAsset(caller, uri, script, QStringLiteral("js"));
        if (!asset || !m_project || !m_configuration || toolOption.size() > 64) {
            LOGW() << "Notation gesture lease denied: unauthorized bundle or script";
            return false;
        }
        if (!m_inlineTicket.isEmpty() && (m_inlineUri != uri || m_inlineStorageScope != asset->storageId)) closeInlinePanel();
        if (m_activeUri == uri && m_script.toQString() == asset->relative && m_toolOption == toolOption
            && m_inputSource == inputSource && m_customInputOverlay == customInputOverlay) {
            if (toggle) disarm();
            return !toggle;
        }
        if (inputSource == ScriptInputSource::Pointer
            && pointerNoteInputPolicy(m_extensions->manifest(uri)) == PointerNoteInputPolicy::Exclusive
            && contributionPreferenceEnabled(m_extensions->manifest(uri), "pointerOnNoteInput", uri)) {
            // End native entry only for an authorized, newly armed ordinary pointer tool.
            // Unlike dispatching repeated Escape, this preserves the score selection.
            const auto notation = m_project->currentNotation();
            const auto interaction = notation ? notation->interaction() : nullptr;
            const auto input = interaction ? interaction->noteInput() : nullptr;
            if (input && input->isNoteInputMode()) {
                input->endNoteInput();
                if (input->isNoteInputMode()) return false;
            }
        }
        m_activeUri = uri;
        m_script = muse::io::path_t(asset->relative);
        m_storageScope = asset->storageId;
        m_toolOption = toolOption;
        m_inputSource = inputSource;
        m_customInputOverlay = customInputOverlay;
        refreshViews();
        LOGI() << "Reprise tool armed: " << uri.toString();
        return true;
    }

    bool releaseOwnTool(const muse::api::ApiContext& caller)
    {
        const auto uri = trustedCaller(caller);
        if (!uri.isValid() || uri != m_activeUri) {
            return false;
        }
        if (uri == m_inlineUri && m_storageScope == m_inlineStorageScope) closeInlinePanel();
        else disarm();
        return true;
    }

    bool deactivate(const muse::api::ApiContext& caller, const QString& script)
    {
        const auto uri = trustedCaller(caller);
        const auto asset = scopedAsset(caller, uri, script, QStringLiteral("js"));
        if (!asset || uri != m_activeUri || asset->relative != m_script.toQString()) return false;
        if (uri == m_inlineUri && m_storageScope == m_inlineStorageScope) closeInlinePanel();
        else disarm();
        return true;
    }

    QString inlinePanelTicket() const override { return m_inlineTicket; }
    QString inlinePanelTitle() const override { return m_inlineTitle; }
    muse::async::Notification inlinePanelChanged() const override { return m_inlinePanelChanged; }

    void closeInlinePanel() override
    {
        if (m_inlineTicket.isEmpty()) return;
        const auto ticket = std::exchange(m_inlineTicket, QString());
        m_inlineTitle.clear();
        ScopedEditorOffer::revoke(ticket);
        if (m_activeUri == m_inlineUri && m_storageScope == m_inlineStorageScope) disarm();
        m_inlineUri = muse::Uri();
        m_inlineStorageScope.clear();
        m_inlinePanelChanged.notify();
    }

    bool showInlineTool(const muse::api::ApiContext& caller, const QString& file, const QString& title,
                        const QString& script, const QString& option, const muse::modularity::ContextPtr& context,
                        bool stockPaletteIcons)
    {
        const auto uri = trustedCaller(caller);
        const auto panel = scopedAsset(caller, uri, file, QStringLiteral("qml"));
        const auto entry = scopedAsset(caller, uri, script, QStringLiteral("js"));
        if (!panel || !entry || panel->storageId != entry->storageId || !m_project || !m_project->currentNotation()) return false;
        if (!m_inlineTicket.isEmpty() && m_inlineUri == uri && isActiveTool(uri, entry->relative) && m_toolOption == option) {
            closeInlinePanel();
            return true;
        }
        const auto authorizedRoot = canonicalManifestBundle(m_extensions->manifest(uri).path.toQString(), m_trustedBundles);
        const std::weak_ptr<muse::extensions::IExtensionsProvider> registry = m_extensions;
        const auto live = [registry, uri, authorizedRoot]() {
            const auto extensions = registry.lock();
            if (!extensions || authorizedRoot.isEmpty() || !extensions->isEnabled(uri)) return false;
            const auto manifest = extensions->manifest(uri);
            return manifest.isValid() && canonicalManifestBundle(manifest.path.toQString(), {authorizedRoot}) == authorizedRoot;
        };
        const auto ticket = ScopedEditorOffer::issueBound(QUrl::fromLocalFile(panel->canonicalPath), title,
            {{QStringLiteral("panelStorage"), scopedBundleSettingsPath(panel->storageId), live}}, live, false,
            stockPaletteIcons ? context : muse::modularity::ContextPtr());
        if (ticket.isEmpty()) return false;
        closeInlinePanel();
        if (!activate(caller, script, option, false)) {
            ScopedEditorOffer::revoke(ticket);
            return false;
        }
        m_inlineUri = uri;
        m_inlineStorageScope = panel->storageId;
        m_inlineTicket = ticket;
        m_inlineTitle = title;
        m_inlinePanelChanged.notify();
        return true;
    }

    bool openEditor(const muse::api::ApiContext& caller, const QString& file, const QString& title,
                    const muse::modularity::ContextPtr& context, bool selectedStaff = false, bool selectedEnding = false,
                    bool selectedMeasureInterval = false, bool selectedMarkRange = false,
                    bool selectedCompleteMeasureSpan = false, bool selectedAnnotationAnchor = false)
    {
        const auto uri = trustedCaller(caller);
        const auto asset = scopedAsset(caller, uri, file, QStringLiteral("qml"));
        if (!asset) {
            LOGW() << "Notation plugin editor denied: unauthorized bundle or editor";
            return false;
        }

        const auto& source = asset->canonicalPath;
        const auto interactive = muse::modularity::ioc(context)->resolve<muse::IInteractive>("reprise_bridge");
        if (!interactive) {
            LOGW() << "Notation plugin editor unavailable: no interactive context";
            return false;
        }
        std::unique_ptr<StaffNotationEdits> scoreEdits;
        if (selectedStaff || selectedEnding || selectedMeasureInterval || selectedMarkRange || selectedCompleteMeasureSpan || selectedAnnotationAnchor) {
            if (selectedAnnotationAnchor) {
                scoreEdits = std::make_unique<StaffNotationEdits>(m_project, StaffSelectionScope::AnnotationAnchor);
            } else if (selectedCompleteMeasureSpan) {
                scoreEdits = std::make_unique<StaffNotationEdits>(m_project, StaffSelectionScope::CompleteMeasureSpan);
            } else if (selectedMarkRange) {
                scoreEdits = std::make_unique<StaffNotationEdits>(m_project, StaffSelectionScope::MarkRange);
            } else if (selectedMeasureInterval) {
                // A selected interval allows meter edits, not playback.
                scoreEdits = std::make_unique<StaffNotationEdits>(m_project, StaffSelectionScope::MeasureInterval);
            } else {
                auto playback = selectedStaff && !selectedEnding
                                ? muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
                scoreEdits = std::make_unique<StaffNotationEdits>(m_project, selectedEnding, std::move(playback));
            }
            if (!scoreEdits->available()) {
                if (qEnvironmentVariableIsSet("REPRISE_RANGE_QA") && (selectedMarkRange || selectedAnnotationAnchor))
                    LOGI() << "Range QA: marking editor rejected its selection scope";
                return false;
            }
            scoreEdits->setStockPaletteContext(context);
        }
        const muse::Uri preferencesUri("muse://preferences");
        const auto prefsAvailable = [&]() {
            const auto openState = interactive->isOpened(preferencesUri);
            return openState.ret.success() && !openState.val;
        };
        const bool shortcutsGranted = !selectedStaff && !selectedEnding && !selectedMeasureInterval
                                      && !selectedMarkRange && !selectedCompleteMeasureSpan && !selectedAnnotationAnchor && approvedStandaloneShortcuts(uri, source) && prefsAvailable();
        const auto ticket = ScopedEditorOffer::issue(QUrl::fromLocalFile(source), scopedBundleSettingsPath(asset->storageId), title,
                                                    scoreEdits.get(), shortcutsGranted);
        if (ticket.isEmpty()) {
            LOGW() << "Notation plugin editor unavailable: could not issue scoped offer";
            return false;
        }
        muse::UriQuery query("muse://notation-plugins/bundle-editor");
        query.addParam("ticket", muse::Val(ticket));
        const auto outcome = interactive->openSync(query);
        const auto result = outcome.ret;
        ScopedEditorOffer::revoke(ticket);
        if (requestsStandaloneShortcuts(shortcutsGranted, result.success(), outcome.val)
            && trustedCaller(caller) == uri && approvedStandaloneShortcuts(uri, source) && prefsAvailable()) {
            muse::UriQuery shortcuts(preferencesUri);
            shortcuts.addParam("currentPageId", muse::Val("shortcuts"));
            interactive->open(shortcuts);
        }
        if (!result && result.code() != muse::make_ret(muse::Ret::Code::Cancel).code()) {
            LOGW() << "Notation plugin editor could not open: " << result.code();
        }
        const bool selectionEditor = selectedStaff || selectedEnding || selectedMeasureInterval || selectedMarkRange
                                     || selectedCompleteMeasureSpan || selectedAnnotationAnchor;
        return result.success() || (selectionEditor && result.code() == muse::make_ret(muse::Ret::Code::Cancel).code());
    }

    QList<mu::preferences::PreferencePageContribution> pages() override
    {
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
        const auto owner = installedPreferenceAuthority(installedProduct);
        if (!owner.check || !owner.check() || !containedInstalledModuleAsset(
                owner.root, QStringLiteral("product-info/IntegratedPreferences.qml"), QStringLiteral("qml"), installedProductModules)) {
            return {};
        }
        return {{QStringLiteral("extension.reprise"), QStringLiteral("Reprise Notation"),
                 muse::ui::IconCode::Code::NONE,
                 QUrl(QStringLiteral("qrc:/qml/NotationPluginHost/ScopedPreferencesPage.qml")),
                 QUrl(QStringLiteral("qrc:/qml/NotationPluginHost/ReprisePreferencesSymbol.svg"))}};
#else
        return {};
#endif
    }

    QVariantMap initialProperties(const QString& id) override
    {
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
        if (id != QStringLiteral("extension.reprise")) return {};
        const auto owner = installedPreferenceAuthority(installedProduct);
        if (!owner.check || !owner.check()) return {};
        const auto component = containedInstalledModuleAsset(
            owner.root, QStringLiteral("product-info/IntegratedPreferences.qml"), QStringLiteral("qml"), installedProductModules);
        if (!component) return {};
        QList<ScopedEditorOffer::Binding> bindings;
        for (const auto& binding : installedPreferenceBindings) {
            bindings.push_back({QString::fromLatin1(binding.property),
                                scopedBundleSettingsPath(binding.owner.uri), owner.check});
        }
        for (const auto& binding : installedMeasurePreferenceBindings) {
            bindings.push_back({QString::fromLatin1(binding.property),
                                scopedBundleSettingsPath(binding.owner.uri), owner.check});
        }
        bindings.push_back({QStringLiteral("productStorage"), scopedBundleSettingsPath(installedProduct.uri), owner.check});
        ScopedEditorOffer::ShortcutLookup lookup;

        auto commands = muse::modularity::globalIoc()->resolve<muse::rcommand::ICommandsRegister>("reprise_bridge");
        if (m_shortcuts && commands) {
            lookup = [shortcuts = m_shortcuts, commands](const QString& sequence) {
                const auto key = QKeySequence::fromString(sequence, QKeySequence::PortableText);
                if (key.isEmpty() || key.count() != 1) return QVariantMap();
                QStringList exact;
                QStringList prefixes;
                for (const auto& shortcut : shortcuts->shortcuts()) {
                    const auto& info = commands->commandInfo(shortcut.command);
                    if (!info.isValid()) continue;
                    auto name = info.title.qTranslatedWithoutMnemonic();
                    if (name.isEmpty()) name = QString::fromStdString(shortcut.command.toString());
                    for (const auto& binding : shortcut.sequences) {
                        auto match = key.matches(QKeySequence::fromString(QString::fromStdString(binding), QKeySequence::PortableText));
                        if (match == QKeySequence::ExactMatch && !exact.contains(name)) exact.push_back(name);
                        if (match == QKeySequence::PartialMatch && !prefixes.contains(name)) prefixes.push_back(name);
                    }
                }
                return QVariantMap{{QStringLiteral("exact"), exact}, {QStringLiteral("prefixes"), prefixes}};
            };
        }

        const auto ticket = ScopedEditorOffer::issueBound(QUrl::fromLocalFile(component->canonicalPath),
                                                           QString::fromLatin1(installedPreferencesTitle),
                                                           std::move(bindings), owner.check, true, {}, true, std::move(lookup));
        if (ticket.isEmpty()) return {};
        return {{QStringLiteral("ticket"), ticket},
                {QStringLiteral("bundledReaderPreference"), bundledReaderPreference(QString::fromLatin1(installedProduct.uri))}};
#else
        Q_UNUSED(id)
        return {};
#endif
    }

    QVariantMap scopedToolPreferences(const muse::api::ApiContext& caller, const QString& script)
    {
        const auto uri = trustedCaller(caller);
        const auto asset = scopedAsset(caller, uri, script, QStringLiteral("js"));
        if (!asset) return {};
        return ScopedBundleSettings(scopedBundleSettingsPath(asset->storageId)).read().value(QStringLiteral("value")).toMap();
    }

    std::unique_ptr<StaffNotationEdits> activeMeasureEdits(const muse::api::ApiContext& caller, const QString& script)
    {
        const auto uri = trustedCaller(caller);
        const auto asset = scopedAsset(caller, uri, script, QStringLiteral("js"));
        if (!asset || !isActiveTool(uri, asset->relative)) return {};
        auto edits = std::make_unique<StaffNotationEdits>(m_project, StaffSelectionScope::CompleteMeasureSpan);
        if (!edits->available()) return {};
        return edits;
    }

    bool hasCompatibleMidiInput(const muse::api::ApiContext& caller, const muse::modularity::ContextPtr& context) const
    {
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
        if (!trustedCaller(caller).isValid() || qEnvironmentVariableIsSet("REPRISE_DEV_BUNDLE_DIR")
            || !m_configuration || !m_configuration->isMidiInputEnabled() || m_configuration->midiUseWrittenPitch().val) {
            return false;
        }
        const auto remote = muse::modularity::ioc(context)->resolve<muse::midiremote::IMidiRemote>("reprise_bridge");
        const auto port = muse::modularity::globalIoc()->resolve<muse::midi::IMidiInPort>("reprise_bridge");
        if (!port || !port->isConnected() || !remote || remote->isSettingMode()) return false;
        const auto& mappings = remote->midiMappings();
        return std::none_of(mappings.cbegin(), mappings.cend(), [](const auto& mapping) {
            return mapping.isValid() && mapping.event.type == muse::midiremote::RemoteEventType::Note;
        });
#else
        Q_UNUSED(caller)
        Q_UNUSED(context)
        return false;
#endif
    }

    bool openConfiguredPreferences(const muse::api::ApiContext& caller, const muse::modularity::ContextPtr& context)
    {
#if (defined(MUE_INSTALL_REPRISE_METATOOLS_PILOT) && defined(MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT)) \
    || defined(MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW)
        const auto uri = trustedCaller(caller);
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
        const bool consolidated = uri == muse::Uri(installedProduct.uri);
        const auto callerModule = scopedAsset(caller, uri, QStringLiteral("PreferencesSection.qml"), QStringLiteral("qml"));
        if (!consolidated || !callerModule || callerModule->storageId != installedPreferencesEditor.uri) return false;
#else
        constexpr bool consolidated = false;
#endif
        if (!consolidated && uri != muse::Uri(installedPreferencesEditor.uri)) {
            return false;
        }
        const auto editor = installedPreferenceAuthority(consolidated ? installedProduct : installedPreferencesEditor);
        if (!editor.check || !editor.check()) {
            return false;
        }
        const auto composed = consolidated
                              ? containedInstalledModuleAsset(editor.root, QStringLiteral("product-info/ProductPreferences.qml"),
                                                             QStringLiteral("qml"), installedProductModules)
                              : std::nullopt;
        const auto source = consolidated ? (composed ? composed->canonicalPath : QString())
                            : containedBundleFile(editor.root, QString::fromLatin1(installedPreferencesComponent),
                                                  QStringLiteral("qml"));
        if (source.isEmpty()) {
            return false;
        }
        QList<ScopedEditorOffer::Binding> bindings;
        for (const auto& binding : installedPreferenceBindings) {
            const auto owner = consolidated ? editor : installedPreferenceAuthority(binding.owner);
            if (!owner.check || !owner.check()) {
                return false;
            }
            bindings.push_back({ QString::fromLatin1(binding.property),
                                 scopedBundleSettingsPath(binding.owner.uri), owner.check });
        }
        if (consolidated) {
            bindings.push_back({QStringLiteral("productStorage"), scopedBundleSettingsPath(installedProduct.uri), editor.check});
        }
        const auto interactive = muse::modularity::ioc(context)->resolve<muse::IInteractive>("reprise_bridge");
        if (!interactive) {
            return false;
        }
        const muse::Uri preferencesUri("muse://preferences");
        const auto openState = interactive->isOpened(preferencesUri);
        const bool shortcuts = openState.ret.success() && !openState.val;
        const auto ticket = ScopedEditorOffer::issueBound(QUrl::fromLocalFile(source),
                                                          QString::fromLatin1(installedPreferencesTitle),
                                                          bindings, editor.check, shortcuts);
        if (ticket.isEmpty()) {
            return false;
        }
        muse::UriQuery query("muse://notation-plugins/bundle-editor");
        query.addParam("ticket", muse::Val(ticket));
        const auto outcome = interactive->openSync(query);
        ScopedEditorOffer::revoke(ticket);
        if (requestsStandaloneShortcuts(shortcuts, outcome.ret.success(), outcome.val) && editor.check()) {
            const auto again = interactive->isOpened(preferencesUri);
            if (again.ret.success() && !again.val) {
                muse::UriQuery navigation(preferencesUri);
                navigation.addParam("currentPageId", muse::Val("shortcuts"));
                interactive->open(navigation);
            }
        }
        return true; // An opened (and possibly cancelled) dialog must not trigger the fallback.
#else
        Q_UNUSED(caller);
        Q_UNUSED(context);
        return false;
#endif
    }

    void disarm()
    {
        if (m_activeUri.isValid()) {
            LOGI() << "Reprise tool disarmed: " << m_activeUri.toString();
            m_activeUri = muse::Uri();
            m_script = muse::io::path_t();
            m_storageScope.clear();
            m_toolOption.clear();
            m_inputSource = ScriptInputSource::Pointer;
            m_customInputOverlay = false;
            refreshViews();
        }
    }

private:
    muse::Uri trustedCaller(const muse::api::ApiContext& caller) const
    {
        if (!m_extensions || caller.apiversion != 2 || caller.bundlePath.empty()) {
            return {};
        }
        const muse::Uri uri(caller.scopeId);
        const auto& manifest = m_extensions->manifest(uri);
        if (!manifest.isValid() || !m_extensions->isEnabled(uri)
            || authorizedBundle(caller.bundlePath.toQString(), manifest.path.toQString(), m_trustedBundles).isEmpty()) {
            return {};
        }
        return uri;
    }

    struct InstalledPreferenceAuthority {
        QString root;
        std::function<bool()> check;
    };

    InstalledPreferenceAuthority installedPreferenceAuthority(const InstalledBundleId& registered)
    {
        if (!m_extensions || qEnvironmentVariableIsSet("REPRISE_DEV_BUNDLE_DIR")) {
            return {};
        }
        const auto config = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>("reprise_bridge");
        const auto resources = config ? QDir(config->appDataPath().toQString()).canonicalPath() : QString();
        if (resources.isEmpty()) {
            return {};
        }
        const auto expected = QDir(resources).filePath(QStringLiteral("extensions/") + QString::fromLatin1(registered.folder));
        if (!m_trustedBundles.contains(expected) || QDir(expected).canonicalPath() != expected) {
            return {};
        }
        const muse::Uri uri(registered.uri);
        const auto key = QString::fromStdString(uri.toString());
        auto& current = m_preferenceLeases[key];
        if (!current) {
            current = std::make_shared<int>(0);
        }
        const std::weak_ptr<int> lease = current;
        const std::weak_ptr<muse::extensions::IExtensionsProvider> registry = m_extensions;
        return { expected, [lease, registry, uri, expected]() {
                    const auto provider = registry.lock();
                    if (lease.expired() || !provider || !provider->isEnabled(uri)) {
                        return false;
                    }
                    const auto& winner = provider->manifest(uri);
                    return winner.isValid() && canonicalManifestBundle(winner.path.toQString(), { expected }) == expected;
                } };
    }

    bool approvedStandaloneShortcuts(const muse::Uri& uri, const QString& source) const
    {
        if (!m_extensions || !m_extensions->isEnabled(uri) || qEnvironmentVariableIsSet("REPRISE_DEV_BUNDLE_DIR")) {
            return false;
        }
        const auto config = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>("reprise_bridge");
        const auto resources = config ? QDir(config->appDataPath().toQString()).canonicalPath() : QString();
        const auto manifest = m_extensions->manifest(uri).path.toQString();
        const auto root = canonicalManifestBundle(manifest, m_trustedBundles);
        if (resources.isEmpty() || root.isEmpty()
            || QFileInfo(root).dir().absolutePath() != QDir(resources).filePath(QStringLiteral("extensions"))) {
            return false;
        }
        const auto contribution = describeBundlePreferences(QString::fromStdString(uri.toString()), manifest,
                                                             true, { root }, true);
        return contribution && contribution->shortcutsNavigation && contribution->source.toLocalFile() == source;
    }

    struct ScopedAsset {
        QString canonicalPath;
        QString relative;
        std::string storageId;
    };

    std::optional<ScopedAsset> scopedAsset(const muse::api::ApiContext& caller, const muse::Uri& uri,
                                           const QString& name, const QString& suffix)
    {
        if (!uri.isValid() || !m_extensions || !m_extensions->isEnabled(uri)) {
            return {};
        }
        const auto root = canonicalManifestBundle(m_extensions->manifest(uri).path.toQString(), m_trustedBundles);
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
        if (uri == muse::Uri(installedProduct.uri)) {
            const auto authority = installedPreferenceAuthority(installedProduct);
            if (!authority.check || !authority.check() || authority.root != root) {
                return {};
            }
            const auto asset = containedAssetForInstalledEntry(root, caller.entryPath.toQString(), name, suffix,
                                                               installedProductModules);
            if (!asset) return {};
            return ScopedAsset { asset->canonicalPath, QDir(root).relativeFilePath(asset->canonicalPath),
                                 asset->storageId.toStdString() };
        }
#else
        Q_UNUSED(caller);
#endif
        const auto file = containedBundleFile(root, name, suffix);
        if (file.isEmpty()) return {};
        return ScopedAsset { file, name, uri.toString() };
    }
    bool hasActiveTool() const override { return m_activeUri.isValid(); }
    bool isActiveTool(const muse::Uri& owner, const QString& script) const override
    {
        return owner.isValid() && owner == m_activeUri && m_script.toQString() == script;
    }
    muse::async::Notification activeToolChanged() const override { return m_activeToolChanged; }

    mu::engraving::rendering::PaintOptions::DefaultItemColorOverride scoreDisplayColors()
    {
        const auto owner = installedPreferenceAuthority(installedProduct);
        if (!owner.check || !owner.check() || !m_extensions) return {};
        const auto uri = muse::Uri(installedProduct.uri);
        const auto snapshot = ScopedBundleSettings(scopedBundleSettingsPath(installedProduct.uri)).read();
        if (!snapshot.contains(QStringLiteral("revision"))) return {}; // Unavailable storage is not a new profile.
        const auto settings = snapshot.value(QStringLiteral("value")).toMap();
        return DeclaredScoreDisplayColors::from(m_extensions->manifest(uri), settings.value(QStringLiteral("scoreDisplayColors")).toMap());
    }

    Qt::MouseButtons rectangleSelectionButtons()
    {
        const auto owner = installedPreferenceAuthority(installedProduct);
        if (!owner.check || !owner.check() || !m_extensions) return {};
        const muse::Uri uri(installedProduct.uri);
        const auto& manifest = m_extensions->manifest(uri);
        Qt::MouseButtons buttons;
        if (contributionPreferenceEnabled(manifest, "leftRectangleSelection", uri)) buttons |= Qt::LeftButton;
        if (contributionPreferenceEnabled(manifest, "rightRectangleSelection", uri)) buttons |= Qt::RightButton;
        return buttons;
    }

    void refreshNoteInputMarkTarget()
    {
        if (!m_configuration) return;
        std::optional<bool> next;
        const auto owner = installedPreferenceAuthority(installedProduct);
        if (owner.check && owner.check() && m_extensions) {
            const muse::Uri uri(installedProduct.uri);
            const auto& manifest = m_extensions->manifest(uri);
            const auto rule = manifest.contributes.find("noteInputMarkTarget");
            if (rule != manifest.contributes.end() && rule->second.size() == 1
                && contributionPreferenceEnabled(manifest, "noteInputMarkTarget", uri)) {
                const auto& row = rule->second.front();
                const auto target = row.at("behavior").toQString();
                if (target == QStringLiteral("previous")) next = false;
                else if (target == QStringLiteral("next")) next = true;
            }
        }
        m_configuration->setNoteEntryMarkTargetOverride(this, next);
    }

    void refreshScoreDisplayColors()
    {
        refreshNoteInputMarkTarget();
        const auto colors = scoreDisplayColors();
        const auto rectangleButtons = rectangleSelectionButtons();
        for (const auto& weak : m_views) {
            if (const auto state = weak.lock()) {
                state->rectangleButtons = rectangleButtons;
                if (!colors && !state->displayColors) continue;
                state->displayColors = colors;
                state->view.scheduleRedraw();
            }
        }
    }

    void refreshViews()
    {
        m_activeToolChanged.notify();
        std::erase_if(m_views, [](const auto& weak) { return weak.expired(); });
        for (const auto& weak : m_views) {
            if (auto state = weak.lock()) {
                apply(*state);
            }
        }
    }

#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    void refreshProfileViews()
    {
        if (!m_activeUri.isValid()) { refreshViews(); return; }
        for (const auto& weak : m_views) {
            if (const auto state = weak.lock()) state->setProfile(profilePointer(*state));
        }
    }

    std::shared_ptr<ScriptedPointerTool> profilePointer(ViewRouter::State& state)
    {
        state.profileCancel = {};
        if (!m_shortcuts || !m_profiles || !m_configuration || !m_project) return {};
        const auto authority = installedPreferenceAuthority(installedProduct);
        if (!authority.check || !authority.check()) return {};
        const muse::Uri uri(installedProduct.uri);
        const auto winner = m_extensions->manifest(uri);
        const auto it = winner.contributes.find("reprise.profile-pointer.v1");
        if (it == winner.contributes.end() || it->second.size() != 1) return {};
        const auto& row = it->second.front();
        const bool hasCancel = row.contains("cancelShortcut") && row.contains("cancelAction");
        if (row.size() != (hasCancel ? 5 : 3)
            || !row.contains("profile") || !row.contains("script") || !row.contains("modifiers")) return {};
        const auto profile = row.at("profile").toQString();
        const auto script = row.at("script").toQString();
        if (row.at("modifiers").toQString() != QStringLiteral("score")) return {};
        const auto asset = containedInstalledModuleAsset(authority.root, script, QStringLiteral("js"), installedProductModules);
        if (!asset) return {};
        const NamedPresetId id{QString::fromStdString(uri.toString()), profile};
        const auto token = m_shortcuts->currentPresetName();
        if (!m_profiles->isActiveOffer(id, token)) return {};
        auto tool = std::make_shared<ScriptedPointerTool>(state.view, *m_configuration, m_project, m_extensions,
            uri, muse::io::path_t(script), QString(), asset->storageId.toStdString(), ScriptInputSource::Pointer);
        const std::weak_ptr<muse::shortcuts::ICommandShortcutsRegister> shortcuts = m_shortcuts;
        const auto live = [check = authority.check, shortcuts, token]() {
            const auto binding = shortcuts.lock();
            return binding && binding->currentPresetName() == token && check();
        };
        tool->enableProfileGestures(live);
        static const bool keyInstallQa = QCoreApplication::arguments().contains(QStringLiteral("--debug"));
        if (keyInstallQa) LOGI() << "Range QA: profile registration; cancel declared=" << hasCancel;
        if (hasCancel) {
            const auto text = row.at("cancelShortcut").toQString();
            const auto key = QKeySequence::fromString(text, QKeySequence::PortableText);
            const auto action = row.at("cancelAction").toQString().toStdString();
            const auto target = winner.action(action);
            const bool validKey = key.count() == 1 && key.toString(QKeySequence::PortableText) == text
                                  && key != QKeySequence(Qt::Key_Escape);
            const bool macro = target.isValid() && target.type == muse::extensions::ExtensionType::Macros && !target.modal;
            const auto actionAsset = containedInstalledAction(authority.root, target.path.toQString(), installedProductModules);
            if (keyInstallQa) {
                LOGI() << "Range QA: profile cancel registration; shortcut=" << validKey << "; macro=" << macro
                       << "; installed script=" << bool(actionAsset)
                       << "; relative script=" << QDir(authority.root).relativeFilePath(target.path.toQString());
            }
            if (validKey && macro && actionAsset) {
                state.profileCancel = [live, shortcuts, key, sequence = text.toStdString(),
                                       weak = weak_from_this(), uri, action, manifestPath = winner.path,
                                       actionPath = target.path](const QKeyEvent& event) {
                    if (QKeySequence(event.keyCombination()) != key || !live()) return false;
                    const auto binding = shortcuts.lock();
                    const auto self = weak.lock();
                    if (!binding || !self) return false;
                    // Do not register this chord globally: native Cancel also acts in text editing.
                    // A live (including user-defined) shortcut or multi-stroke prefix wins.
                    if (!binding->shortcutsForSequence(sequence).empty()) return false;
                    for (const auto& shortcut : binding->shortcuts()) {
                        for (const auto& registered : shortcut.sequences) {
                            const auto candidate = QKeySequence::fromString(QString::fromStdString(registered), QKeySequence::PortableText);
                            if (key.matches(candidate) == QKeySequence::PartialMatch
                                || candidate.matches(key) == QKeySequence::PartialMatch) return false;
                        }
                    }
                    const auto& active = self->m_extensions->manifest(uri);
                    if (!active.isValid() || active.path != manifestPath || active.action(action).path != actionPath) return false;
                    if (event.type() == QEvent::KeyPress && !event.isAutoRepeat()) self->m_extensions->perform(uri, action);
                    return true;
                };
            }
        }
        return tool;
    }
#endif

    void apply(ViewRouter::State& state)
    {
        const bool hadMeasureCursor = state.customInputOverlay;
        state.rhythmic.reset();
        state.customInputOverlay = false;
        state.escape = {};
        state.releasePointerOnNoteEntry = {};
        state.ordinaryPointer = false;
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        state.setProfile(profilePointer(state));
#endif
        if (m_activeUri.isValid()) {
            const auto& manifest = m_extensions->manifest(m_activeUri);
            state.ordinaryPointer = m_inputSource == ScriptInputSource::Pointer;
            // Only the already-authorized active lease may request release.
            if (state.ordinaryPointer && pointerNoteInputPolicy(manifest) != PointerNoteInputPolicy::Native) {
                state.releasePointerOnNoteEntry = [weak = weak_from_this(), owner = m_activeUri, script = m_script]() {
                    const auto self = weak.lock();
                    if (!self || self->m_activeUri != owner || self->m_script != script
                        || self->m_inputSource != ScriptInputSource::Pointer || !self->m_extensions->isEnabled(owner)
                        || !contributionPreferenceEnabled(self->m_extensions->manifest(owner), "pointerOnNoteInput", owner)) return;
                    // Closing a corresponding inline dock is distinct from touching a modal editor.
                    if (self->m_inlineUri == self->m_activeUri && self->m_inlineStorageScope == self->m_storageScope) {
                        self->closeInlinePanel();
                    } else {
                        self->disarm();
                    }
                };
            }
            const auto offer = manifest.contributes.find("toolEscape");
            if (m_commands && offer != manifest.contributes.end() && offer->second.size() == 1) {
                const auto& policy = offer->second.front();
                const auto behavior = policy.find("behavior");
                if ((policy.size() == 1 || (policy.size() == 2 && policy.contains("setting")))
                    && behavior != policy.end() && behavior->second.toQString() == QStringLiteral("release-and-clear")) {
                    state.escape = [weak = weak_from_this(), owner = m_activeUri](bool pressed) {
                        const auto self = weak.lock();
                        if (!self || self->m_activeUri != owner
                            || !contributionPreferenceEnabled(self->m_extensions->manifest(owner), "toolEscape", owner)) return false;
                        if (pressed) {
                            if (self->m_inlineUri == owner && self->m_inlineStorageScope == self->m_storageScope) self->closeInlinePanel();
                            else self->disarm();
                            // Reuse the stock command: first exit note/grip entry, then clear the selection.
                            for (int i = 0; i < 3; ++i) self->m_commands->dispatch(mu::notation::CANCEL_COMMAND);
                        }
                        return true;
                    };
                }
            }
            auto tool = std::make_shared<ScriptedPointerTool>(state.view, *m_configuration, m_project, m_extensions,
                                                              m_activeUri, m_script, m_toolOption, m_storageScope, m_inputSource);
            if (m_inputSource != ScriptInputSource::Pointer) {
                state.rhythmic = tool;
                state.customInputOverlay = m_customInputOverlay;
            }
            state.router.setTool(std::move(tool));
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        } else if (auto tool = state.profile) {
            state.router.setTool(std::move(tool));
#endif
        } else if (m_diagnostic) {
            state.router.setTool(std::make_shared<DiagnosticTool>());
        } else {
            state.router.setTool(nullptr);
        }
        state.view.setToolHoverTracking(state.ordinaryPointer);
        if (state.customInputOverlay != hadMeasureCursor) state.view.scheduleRedraw();
    }

    QHash<QString, std::shared_ptr<int>> m_preferenceLeases;
    std::shared_ptr<muse::rcommand::ICommandDispatcher> m_commands;
    QStringList m_trustedBundles;
    QString m_inlineTicket;
    QString m_inlineTitle;
    muse::Uri m_inlineUri;
    std::string m_inlineStorageScope;
    muse::async::Notification m_inlinePanelChanged;
    muse::async::Notification m_activeToolChanged;
    bool m_diagnostic;
    muse::Uri m_activeUri;
    muse::io::path_t m_script;
    std::string m_storageScope;
    QString m_toolOption;
    ScriptInputSource m_inputSource = ScriptInputSource::Pointer;
    bool m_customInputOverlay = false;
    std::vector<std::weak_ptr<ViewRouter::State> > m_views;
    std::shared_ptr<muse::extensions::IExtensionsProvider> m_extensions;
    std::shared_ptr<mu::project::IProjectSession> m_project;
    std::shared_ptr<mu::notation::INotationConfiguration> m_configuration;
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    std::shared_ptr<muse::shortcuts::ICommandShortcutsRegister> m_shortcuts;
    std::shared_ptr<InstalledShortcutProfiles> m_profiles;
#endif
};

class NotationGesturesApi final : public muse::api::ApiObject
{
    Q_OBJECT

public:
    using ApiObject::ApiObject;

    Q_INVOKABLE bool toggle(const QString& script)
    {
        return toggle(script, QString());
    }

    Q_INVOKABLE bool toggle(const QString& script, const QString& toolOption)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto repriseProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return repriseProvider && repriseProvider->activate(engine()->apiContext(), script, toolOption, true);
    }

    Q_INVOKABLE bool toggleRhythmicTool(const QString& script, const QString& source, const QString& toolOption)
    {
        return toggleRhythmicToolWithCursor(script, source, toolOption, QStringLiteral("native"));
    }

    Q_INVOKABLE bool toggleRhythmicToolWithCursor(const QString& script, const QString& source, const QString& toolOption,
                                                const QString& cursorPresentation)
    {
        const bool customInputOverlay = cursorPresentation == QStringLiteral("plugin-overlay") || cursorPresentation == QStringLiteral("measure-frame");
        if (cursorPresentation != QStringLiteral("native") && !customInputOverlay) return false;
        ScriptInputSource inputSource;
        if (source == QStringLiteral("keyboard")) {
            inputSource = ScriptInputSource::KeyboardRhythm;
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
        } else if (source == QStringLiteral("physical-midi") && !qEnvironmentVariableIsSet("REPRISE_DEV_BUNDLE_DIR")) {
            inputSource = ScriptInputSource::PhysicalMidiRhythm;
#endif
        } else {
            return false;
        }
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return scoped && scoped->activate(engine()->apiContext(), script, toolOption, true, inputSource,
                                          customInputOverlay);
    }

    Q_INVOKABLE bool arm(const QString& script, const QString& toolOption)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return scoped && scoped->activate(engine()->apiContext(), script, toolOption, false);
    }

    Q_INVOKABLE bool releaseOwnTool()
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return scoped && scoped->releaseOwnTool(engine()->apiContext());
    }

    Q_INVOKABLE bool disarm(const QString& script)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return scoped && scoped->deactivate(engine()->apiContext(), script);
    }

    Q_INVOKABLE bool openSelectedStaffEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext(), true);
    }
    Q_INVOKABLE bool showInlineTool(const QString& file, const QString& title, const QString& script, const QString& option,
                                     bool stockPaletteIcons = false)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->showInlineTool(engine()->apiContext(), file, title, script, option, iocContext(), stockPaletteIcons);
    }

    Q_INVOKABLE bool openSelectedAnnotationEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext(), false, false, false, false, false, true);
    }

    Q_INVOKABLE bool openSelectedMarkEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext(), false, false, false, true);
    }
    Q_INVOKABLE bool openSelectedMeasureEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext(), false, false, true);
    }
    Q_INVOKABLE bool setSelectedMeasureSpanRepeatBoundaries(const QString& script, bool startBefore, bool endAfter, bool startAfter)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        auto edits = scoped ? scoped->activeMeasureEdits(engine()->apiContext(), script) : nullptr;
        return edits && edits->setSelectedRepeatSpanBoundaries(startBefore, endAfter, startAfter);
    }

    Q_INVOKABLE bool insertSelectedPairedRepeatEndings(const QString& script)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        auto edits = scoped ? scoped->activeMeasureEdits(engine()->apiContext(), script) : nullptr;
        return edits && edits->createPairedEndings();
    }

    Q_INVOKABLE bool openSelectedWholeMeasureEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext(), false, false, false, false, true);
    }
    Q_INVOKABLE bool openSelectedRepeatEndingEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext(), false, true);
    }

    Q_INVOKABLE QVariantMap scopedToolPreferences(const QString& script)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return scoped ? scoped->scopedToolPreferences(engine()->apiContext(), script) : QVariantMap();
    }

    Q_INVOKABLE bool hasCompatibleMidiInput()
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto scoped = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return scoped && scoped->hasCompatibleMidiInput(engine()->apiContext(), iocContext());
    }

    Q_INVOKABLE bool openConfiguredPreferences()
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openConfiguredPreferences(engine()->apiContext(), iocContext());
    }

    Q_INVOKABLE bool openEditor(const QString& file, const QString& title)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto trustedProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return trustedProvider && trustedProvider->openEditor(engine()->apiContext(), file, title, iocContext());
    }
};

class ScopedToolbarVisibility final : public mu::appshell::IExtensionToolbarVisibility
{
public:
    ScopedToolbarVisibility(const muse::modularity::ContextPtr& context, const QStringList& trustedBundles)
        : m_context(context), m_trustedBundles(trustedBundles) {}

    bool isHidden(const muse::Uri& uri, const std::string& action) const override
    {
        const auto context = m_context.lock();
        if (!context) {
            return false;
        }
        const auto provider = muse::modularity::ioc(context)->resolve<muse::extensions::IExtensionsProvider>("reprise_bridge");
        if (!provider || !provider->isEnabled(uri)) {
            return false;
        }
        const auto manifest = provider->manifest(uri);
        const auto root = canonicalManifestBundle(manifest.path.toQString(), m_trustedBundles);
        if (!manifest.isValid() || root.isEmpty()) {
            return false;
        }
        const auto declaration = manifest.action(action);
        if (!declaration.isValid() || !declaration.showOnToolbar) return false;
        const QString localCode = QString::fromStdString(action);
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
        if (uri == muse::Uri(installedProduct.uri)) {
            // The declaration names fields only; it cannot select a bundle, settings file or scope.
            const auto config = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>("reprise_bridge");
            const auto resources = config ? QDir(config->appDataPath().toQString()).canonicalPath() : QString();
            if (resources.isEmpty() || manifest.isRemovable
                || root != QDir(resources).filePath(QStringLiteral("extensions/") + QString::fromLatin1(installedProduct.folder))) return false;
            const auto policy = manifest.contributes.find("toolbarVisibility");
            if (policy == manifest.contributes.end() || policy->second.size() != 1) return false;
            const auto& row = policy->second.front();
            if (row.size() != 3 || !row.contains("hideAllKey") || !row.contains("actionOverridesKey")
                || !row.contains("moduleHiddenActionsKey")) return false;
            for (const auto& [_, value] : row) if (value.type() != muse::Val::Type::String) return false;
            const auto keys = toolbarVisibilityKeys(row.at("hideAllKey").toQString(), row.at("actionOverridesKey").toQString(),
                                                    row.at("moduleHiddenActionsKey").toQString());
            if (!keys) return false;
            const auto productPrefs = ScopedBundleSettings(scopedBundleSettingsPath(installedProduct.uri)).read();
            const auto state = productPrefs.value(QStringLiteral("value")).toMap();
            if (const auto hidden = toolbarVisibilityOverride(state, localCode, *keys)) return *hidden;
            const auto relative = QDir(root).relativeFilePath(declaration.path.toQString());
            const auto scoped = containedInstalledModuleAsset(root, relative, QStringLiteral("js"), installedProductModules);
            const auto prefix = relative.section(QLatin1Char('/'), 0, 0) + QLatin1Char('-');
            if (!scoped || !localCode.startsWith(prefix)) return false;
            const auto modulePrefs = ScopedBundleSettings(scopedBundleSettingsPath(scoped->storageId.toStdString())).read();
            return toolbarButtonHidden(modulePrefs.value(QStringLiteral("value")).toMap(), localCode.mid(prefix.size()),
                                       keys->moduleHiddenActions);
        }
#endif
        const QVariantMap prefs = ScopedBundleSettings(scopedBundleSettingsPath(uri.toString())).read();
        return toolbarButtonHidden(prefs.value(QStringLiteral("value")).toMap(), localCode);
    }

    muse::async::Notification changed() const override { return scopedBundleSettingsChanged(); }

private:
    std::weak_ptr<muse::modularity::Context> m_context;
    std::shared_ptr<muse::rcommand::ICommandDispatcher> m_commands;
    QStringList m_trustedBundles;
};

#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
class ScopedMeasureMenu final : public mu::notation::IMeasureContextMenuContributions
{
public:
    ScopedMeasureMenu(const muse::modularity::ContextPtr& context, const QStringList& trustedBundles)
        : m_context(context), m_trustedBundles(trustedBundles) {}

    Menu menu() const override
    {
        const auto context = m_context.lock();
        if (!context) return {};
        const auto ioc = muse::modularity::ioc(context);
        const auto extensions = ioc->resolve<muse::extensions::IExtensionsProvider>("reprise_bridge");
        const auto activity = ioc->resolve<mu::appshell::IExtensionInputActivity>("reprise_bridge");
        const auto project = ioc->resolve<mu::project::IProjectSession>("reprise_bridge");
        if (!extensions || !activity || !activity->hasActiveTool() || !project) return {};

        StaffNotationEdits edits(project, StaffSelectionScope::CompleteMeasureSpan);
        const auto numbers = edits.selectedWholeMeasureNumbers();
        if (numbers.isEmpty()) return {};
        struct MeasureContext { int first; int last; int next; };
        const MeasureContext selection { numbers.value(QStringLiteral("first")).toInt(),
                                         numbers.value(QStringLiteral("last")).toInt(),
                                         numbers.value(QStringLiteral("next")).toInt() };
        const auto [first, last, next] = selection;

        const auto language = muse::modularity::globalIoc()->resolve<muse::languages::ILanguagesConfiguration>("reprise_bridge");
        const QString configured = language ? language->currentLanguageCode().val : QString();
        const QLocale locale = configured.isEmpty() || configured == QStringLiteral("system") ? QLocale() : QLocale(configured);
        const QStringList locales { locale.bcp47Name().toLower(), locale.name().section(QLatin1Char('_'), 0, 0).toLower(),
                                    QStringLiteral("default") };
        // Declarative text only: no script execution in the native menu path.
        const auto localized = [&locales](const auto& values, const char* field) {
            for (const auto& languageTag : locales) {
                const auto key = QString::fromLatin1(field) + QLatin1Char(':') + languageTag;
                const auto it = values.find(key.toStdString());
                if (it != values.end()) return it->second.toQString();
            }
            return QString();
        };
        const QRegularExpression unsafe(QStringLiteral(R"([<>\p{Cc}\p{Cf}])"));
        const auto safeText = [&unsafe](const QString& value) {
            return !value.isEmpty() && value.size() <= 80 && value == value.trimmed() && !unsafe.match(value).hasMatch();
        };

        // An active tool contributes at most one menu. A disabled or
        // unsupported contribution leaves the native context menu in place.
        for (const auto& manifest : extensions->manifestList(muse::extensions::Filter::Enabled)) {
            const auto group = manifest.contributes.find("measureContextMenu");
            const auto policy = manifest.contributes.find("measureContextPolicy");
            if (group == manifest.contributes.end() || group->second.empty() || group->second.size() > 8
                || policy == manifest.contributes.end() || policy->second.size() != 1) continue;
            const auto root = canonicalManifestBundle(manifest.path.toQString(), m_trustedBundles);
            if (!manifest.isValid() || root.isEmpty() || manifest.isRemovable) continue;
            const auto& options = policy->second.front();
            if (!options.contains("whenTool") || !options.contains("setting")
                || !options.contains("defaultVisible") || !options.contains("replaceDefault")) continue;
            const auto script = options.at("whenTool").toQString();
            if (!activity->isActiveTool(manifest.uri, script)
                || !containedInstalledModuleAsset(root, script, QStringLiteral("js"), installedProductModules)) continue;
            const auto settings = ScopedBundleSettings(scopedBundleSettingsPath(manifest.uri.toString())).read();
            if (!settings.contains(QStringLiteral("revision"))) continue;
            const auto overrides = settings.value(QStringLiteral("value")).toMap().value(QStringLiteral("measureContextActions")).toMap();
            const auto setting = overrides.value(options.at("setting").toQString());
            const bool show = setting.metaType().id() == QMetaType::Bool ? setting.toBool() : options.at("defaultVisible").toBool();
            if (!show) continue;

            const bool single = first == last;
            QString header = localized(options, single ? "single" : "span");
            if (!safeText(header) || header.count(QStringLiteral("{first}")) != 1
                || header.count(QStringLiteral("{last}")) != (single ? 0 : 1)) continue;
            header.replace(QStringLiteral("{first}"), QString::number(first));
            header.replace(QStringLiteral("{last}"), QString::number(last));
            if (!safeText(header) || header.contains(QLatin1Char('{')) || header.contains(QLatin1Char('}'))) continue;
            Menu result;
            result.heading = muse::String::fromQString(header);
            result.replacesDefault = options.at("replaceDefault").toBool();
            for (const auto& row : group->second) {
                if (!row.contains("code") || !row.contains("requiresNext") || !row.contains("separatorBefore")) continue;
                const auto code = row.at("code").toString();
                const auto declaration = manifest.action(code);
                if (!declaration.isValid() || declaration.showOnToolbar || declaration.showOnAppmenu) continue;
                const bool requiresNext = row.at("requiresNext").toBool();
                const bool numbered = requiresNext && next > 0;
                QString title = localized(row, numbered ? "with-next" : "title");
                if (!safeText(title) || title.count(QStringLiteral("{next}")) != (numbered ? 1 : 0)) continue;
                if (numbered) title.replace(QStringLiteral("{next}"), QString::number(next));
                if (!safeText(title) || title.contains(QLatin1Char('{')) || title.contains(QLatin1Char('}'))) continue;
                const auto command = muse::extensions::makeCommand(manifest.uri, code);
                if (std::none_of(result.actions.cbegin(), result.actions.cend(), [&command](const auto& action) {
                        return action.command == command;
                    })) {
                    result.actions.push_back({command, muse::String::fromQString(title), !requiresNext || next > 0,
                                              row.at("separatorBefore").toBool()});
                }
            }
            if (!result.actions.empty()) return result;
        }
        return {};
    }

private:
    std::weak_ptr<muse::modularity::Context> m_context;
    std::shared_ptr<muse::rcommand::ICommandDispatcher> m_commands;
    QStringList m_trustedBundles;
};

class InstalledProductDefaults final : public mu::appshell::IInstalledExtensionDefaults
{
public:
    bool restoreInstalledDefaults() override
    {
        // Only the modules pinned in the installed bundle composition may
        // supply a settings key. No enumeration or deletion of other stores.
        for (const auto& module : installedProductModules) {
            const QString path = scopedBundleSettingsPath(module.storageId);
            const QFileInfo target(path);
            if (path.isEmpty() || target.isSymLink()) return false;
            if (!target.exists()) continue;
            const auto directory = target.dir();
            if (!target.isFile() || directory.canonicalPath() != directory.absolutePath()) return false;
            ScopedBundleSettings store(path);
            const auto state = store.read();
            if (!state.contains(QStringLiteral("revision"))) return false;
            if (!state.value(QStringLiteral("value")).toMap().isEmpty()
                && !store.compareAndSet(state.value(QStringLiteral("revision")).toString(), {})) return false;
        }
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        const auto shortcuts = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
        if (!shortcuts || !shortcuts->restoreInitialExternalPreset()) return false;
#endif
        return true;
    }
};
#endif

class RepriseBridgeContext final : public muse::modularity::IContextSetup
{
public:
    using IContextSetup::IContextSetup;

    void registerExports() override
    {
        const bool diagnostic = qEnvironmentVariableIntValue("REPRISE_INPUT_DIAGNOSTIC") == 1;
        const QString path = qEnvironmentVariable("REPRISE_DEV_BUNDLE_DIR");
        QStringList trustedBundles;
        if (QDir::isAbsolutePath(path)) {
            const auto directory = QDir(path).canonicalPath();
            if (!directory.isEmpty()) {
                trustedBundles.append(directory);
            }
        }
#if defined(MUE_INSTALL_REPRISE_SMART_SLUR_PILOT) || defined(MUE_INSTALL_REPRISE_METATOOLS_PILOT) || defined(MUE_INSTALL_REPRISE_CLEF_PILOT) || defined(MUE_INSTALL_REPRISE_METER_PILOT) || defined(MUE_INSTALL_REPRISE_KEY_PILOT) || defined(MUE_INSTALL_REPRISE_VOLTA_PILOT) || defined(MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT) || defined(MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW)
        if (path.isEmpty()) {
            const auto configuration = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>("reprise_bridge");
            if (configuration) {
                const QString root = QDir(configuration->appDataPath().toQString()).canonicalPath();
                const auto trustInstalled = [&trustedBundles, &root](const QString& name) {
                    if (root.isEmpty()) {
                        return;
                    }
                    const QString expected = QDir(root).filePath(QStringLiteral("extensions/") + name);
                    const QDir bundle(expected);
                    if (bundle.canonicalPath() == expected && QFileInfo(bundle.filePath(QStringLiteral("manifest.json"))).isFile()) {
                        trustedBundles.append(expected);
                    }
                };
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
                trustInstalled(QString::fromLatin1(installedProduct.folder));
#endif
#ifdef MUE_INSTALL_REPRISE_SMART_SLUR_PILOT
                trustInstalled(QStringLiteral("smart-slur"));
#endif
#ifdef MUE_INSTALL_REPRISE_METATOOLS_PILOT
                trustInstalled(QStringLiteral("metatools"));
#endif
#ifdef MUE_INSTALL_REPRISE_KEY_PILOT
                trustInstalled(QStringLiteral("key-picker"));
#endif
#ifdef MUE_INSTALL_REPRISE_VOLTA_PILOT
                trustInstalled(QStringLiteral("volta-picker"));
#endif
#ifdef MUE_INSTALL_REPRISE_METER_PILOT
                trustInstalled(QStringLiteral("meter-picker"));
#endif
#ifdef MUE_INSTALL_REPRISE_CLEF_PILOT
                trustInstalled(QStringLiteral("clef-picker"));
#endif
#ifdef MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT
                trustInstalled(QStringLiteral("speed-entry"));
#endif
            }
        }
#endif
        if (diagnostic || !trustedBundles.isEmpty()) {
            ioc()->registerExport<mu::appshell::IExtensionToolbarVisibility>(
                "reprise_bridge", std::make_shared<ScopedToolbarVisibility>(iocContext(), trustedBundles));
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
            ioc()->registerExport<mu::notation::IMeasureContextMenuContributions>(
                "reprise_bridge", std::make_shared<ScopedMeasureMenu>(iocContext(), trustedBundles));
            m_paletteFilter = std::make_shared<InstalledPaletteViewFilter>();
            m_paletteRoots = trustedBundles;
            ioc()->registerExport<mu::palette::IPaletteViewFilter>("reprise_bridge", m_paletteFilter);
#endif
            m_provider = std::make_shared<InputHookProvider>(std::move(trustedBundles), diagnostic);
            ioc()->registerExport<mu::notation::INotationViewInputHookProvider>("reprise_bridge", m_provider);
            ioc()->registerExport<mu::appshell::IExtensionInlinePanel>("reprise_bridge", m_provider);
            ioc()->registerExport<mu::appshell::IExtensionInputActivity>("reprise_bridge", m_provider);
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
            ioc()->registerExport<mu::preferences::IPreferencesPageProvider>("reprise_bridge", m_provider);
#endif
            if (diagnostic) {
                LOGI() << "Reprise input diagnostic: registered";
            }
        }
    }

    void onInit(const muse::IApplication::RunMode&) override
    {
        if (m_provider) {
            m_provider->init(iocContext());
        }
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
        if (m_paletteFilter) {
            m_paletteFilter->init(ioc()->resolve<muse::extensions::IExtensionsProvider>("reprise_bridge"),
                                  muse::Uri(installedProduct.uri), m_paletteRoots);
        }
#endif
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        auto service = muse::modularity::globalIoc()->resolve<muse::shortcuts::IExternalShortcutPresets>("reprise_bridge");
        m_shortcutProfiles = std::dynamic_pointer_cast<InstalledShortcutProfiles>(service);
        const auto configuration = muse::modularity::globalIoc()->resolve<muse::IGlobalConfiguration>("reprise_bridge");
        const auto registry = ioc()->resolve<muse::extensions::IExtensionsProvider>("reprise_bridge");
        if (m_shortcutProfiles && configuration && registry) {
            const auto root = QDir(configuration->appDataPath().toQString()).canonicalPath();
            const auto expected = QDir(root).filePath(QStringLiteral("extensions/") + QString::fromLatin1(installedProduct.folder));
            if (!root.isEmpty() && QDir(expected).canonicalPath() == expected) {
                const muse::Uri productUri(installedProduct.uri);
                if (configuration->startedWithNewUserProfile() && registry->exists(productUri)
                    && m_shortcutProfiles->claimFirstProfileInitialization() && !registry->isEnabled(productUri)) {
                    const auto manifest = registry->manifest(productUri);
                    const auto entries = discoverNamedPresets(QString::fromLatin1(installedProduct.uri),
                                                             manifest.path.toQString(), true, {expected});
                    if (manifest.isValid() && !manifest.isRemovable
                        && std::any_of(entries.cbegin(), entries.cend(), [](const auto& entry) { return entry.initialDefault; })) {
                        registry->setEnabled(productUri, true);
                    }
                }
                m_shortcutProfiles->bind(this, registry, expected);
            }
        }
#endif
    }

    void onDeinit() override
    {
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        if (m_shortcutProfiles) m_shortcutProfiles->unbind(this);
#endif
        if (m_provider) {
            m_provider->closeInlinePanel();
            m_provider->disarm();
        }
    }

private:
    std::shared_ptr<InputHookProvider> m_provider;
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
    std::shared_ptr<InstalledPaletteViewFilter> m_paletteFilter;
    QStringList m_paletteRoots;
#endif
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    std::shared_ptr<InstalledShortcutProfiles> m_shortcutProfiles;
#endif
};
}

RepriseBridgeModule::RepriseBridgeModule() = default;
RepriseBridgeModule::~RepriseBridgeModule() = default;

void RepriseBridgeModule::onAllInited(const muse::IApplication::RunMode&)
{
    m_readerRegistration = installBundledReader();
}

void RepriseBridgeModule::onDeinit()
{
    m_readerRegistration.reset();
}

std::string RepriseBridgeModule::moduleName() const
{
    return "reprise_bridge";
}

void RepriseBridgeModule::registerResources()
{
    initNotationPluginHostResources();
}

void RepriseBridgeModule::registerUiTypes()
{
    qmlRegisterType<ScopedEditorOffer>("Notation.PluginHost", 1, 0, "ScopedEditorOffer");
}

void RepriseBridgeModule::resolveImports()
{
    if (const auto registry = globalIoc()->resolve<muse::interactive::IInteractiveUriRegister>(moduleName())) {
        registry->registerQmlUri(muse::Uri("muse://notation-plugins/bundle-editor"),
                                 QStringLiteral("NotationPluginHost/ScopedBundleEditor.qml"));
    }
}

void RepriseBridgeModule::registerExports()
{
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
    globalIoc()->registerExport<mu::appshell::IInstalledExtensionDefaults>(moduleName(), std::make_shared<InstalledProductDefaults>());
#endif
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    globalIoc()->registerExport<muse::shortcuts::IExternalShortcutPresets>(
        moduleName(), std::make_shared<InstalledShortcutProfiles>());
#endif
}

void RepriseBridgeModule::registerApi()
{
    if (auto registry = globalIoc()->resolve<muse::api::IApiRegister>(moduleName())) {
        registry->regApi<NotationGesturesApi>(moduleName(), "MuseApi.NotationGestures");
    }
}

muse::modularity::IContextSetup* RepriseBridgeModule::newContext(const muse::modularity::ContextPtr& context) const
{
    return new RepriseBridgeContext(context);
}
}

#include "reprisebridgemodule.moc"

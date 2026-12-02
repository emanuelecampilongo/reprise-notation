// SPDX-License-Identifier: GPL-3.0-only
#include "reprisebridgemodule.h"

#include <vector>

#include <QDir>
#include <QFileInfo>
#include <QMouseEvent>

#include "api/iapiregister.h"
#include "log.h"
#include "notation/inotationconfiguration.h"
#include "pointertoolrouter.h"
#include "scriptedpointertool.h"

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
    };

    explicit ViewRouter(std::shared_ptr<State> state)
        : m_state(std::move(state))
    {
    }

    bool handleEvent(QEvent& event, bool eligible) override { return m_state->router.handleEvent(event, eligible); }
    void cancelGesture() override { m_state->router.cancelGesture(); }
    void mouseUngrabbed() override { m_state->router.mouseUngrabbed(); }

private:
    std::shared_ptr<State> m_state;
};

class InputHookProvider final : public mu::notation::INotationViewInputHookProvider, public muse::async::Asyncable
{
public:
    InputHookProvider(QString trustedBundle, bool diagnostic)
        : m_trustedBundle(std::move(trustedBundle)), m_diagnostic(diagnostic)
    {
    }

    void init(const muse::modularity::ContextPtr& context)
    {
        auto* ioc = muse::modularity::ioc(context);
        m_extensions = ioc->resolve<muse::extensions::IExtensionsProvider>("reprise_bridge");
        m_project = ioc->resolve<mu::project::IProjectSession>("reprise_bridge");
        m_configuration = muse::modularity::globalIoc()->resolve<mu::notation::INotationConfiguration>("reprise_bridge");
        if (m_extensions) {
            m_extensions->enabledChanged().onReceive(this, [this](const muse::Uri& uri) {
                if (uri == m_activeUri && !m_extensions->isEnabled(uri)) {
                    disarm();
                }
            });
            m_extensions->manifestListChanged().onNotify(this, [this]() { disarm(); });
        }
    }

    std::unique_ptr<mu::notation::INotationViewInputHook> create(mu::notation::IControlledView& view) override
    {
        auto state = std::make_shared<ViewRouter::State>(ViewRouter::State { view, {} });
        std::erase_if(m_views, [](const auto& weak) { return weak.expired(); });
        m_views.push_back(state);
        apply(*state);
        return std::make_unique<ViewRouter>(std::move(state));
    }

    bool toggle(const muse::api::ApiContext& caller, const QString& script)
    {
        if (!m_extensions || !m_project || !m_configuration || m_trustedBundle.isEmpty() || caller.apiversion != 2
            || caller.bundlePath.empty() || QDir(caller.bundlePath.toQString()).canonicalPath() != m_trustedBundle) {
            return false;
        }

        const muse::Uri uri(caller.scopeId);
        const auto& manifest = m_extensions->manifest(uri);
        if (!manifest.isValid() || !m_extensions->isEnabled(uri)
            || QFileInfo(manifest.path.toQString()).canonicalPath() != m_trustedBundle) {
            return false;
        }
        if (m_activeUri == uri) {
            disarm();
            return false;
        }

        // Only an explicitly trusted development bundle gets access to the score bridge.
        const QFileInfo scriptFile(QDir(m_trustedBundle).filePath(script));
        if (script != scriptFile.fileName() || scriptFile.suffix() != QStringLiteral("js") || !scriptFile.isFile()
            || QFileInfo(scriptFile.canonicalFilePath()).absolutePath() != m_trustedBundle) {
            return false;
        }

        m_activeUri = uri;
        m_script = muse::io::path_t(script);
        refreshViews();
        LOGI() << "Reprise tool armed: " << uri.toString();
        return true;
    }

    void disarm()
    {
        if (m_activeUri.isValid()) {
            LOGI() << "Reprise tool disarmed: " << m_activeUri.toString();
            m_activeUri = muse::Uri();
            m_script = muse::io::path_t();
            refreshViews();
        }
    }

private:
    void refreshViews()
    {
        std::erase_if(m_views, [](const auto& weak) { return weak.expired(); });
        for (const auto& weak : m_views) {
            if (auto state = weak.lock()) {
                apply(*state);
            }
        }
    }

    void apply(ViewRouter::State& state) const
    {
        if (m_activeUri.isValid()) {
            state.router.setTool(std::make_shared<ScriptedPointerTool>(state.view, *m_configuration, m_project, m_extensions,
                                                                      m_activeUri, m_script));
        } else if (m_diagnostic) {
            state.router.setTool(std::make_shared<DiagnosticTool>());
        } else {
            state.router.setTool(nullptr);
        }
    }

    QString m_trustedBundle;
    bool m_diagnostic;
    muse::Uri m_activeUri;
    muse::io::path_t m_script;
    std::vector<std::weak_ptr<ViewRouter::State> > m_views;
    std::shared_ptr<muse::extensions::IExtensionsProvider> m_extensions;
    std::shared_ptr<mu::project::IProjectSession> m_project;
    std::shared_ptr<mu::notation::INotationConfiguration> m_configuration;
};

class ToolsApi final : public muse::api::ApiObject
{
    Q_OBJECT

public:
    using ApiObject::ApiObject;

    Q_INVOKABLE bool toggle(const QString& script)
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<mu::notation::INotationViewInputHookProvider>("reprise_bridge");
        auto repriseProvider = std::dynamic_pointer_cast<InputHookProvider>(provider);
        return repriseProvider && repriseProvider->toggle(engine()->apiContext(), script);
    }
};

class RepriseBridgeContext final : public muse::modularity::IContextSetup
{
public:
    using IContextSetup::IContextSetup;

    void registerExports() override
    {
        const bool diagnostic = qEnvironmentVariableIntValue("REPRISE_INPUT_DIAGNOSTIC") == 1;
        const QString path = qEnvironmentVariable("REPRISE_DEV_BUNDLE_DIR");
        const QString trustedBundle = QDir::isAbsolutePath(path) ? QDir(path).canonicalPath() : QString();
        if (diagnostic || !trustedBundle.isEmpty()) {
            m_provider = std::make_shared<InputHookProvider>(trustedBundle, diagnostic);
            ioc()->registerExport<mu::notation::INotationViewInputHookProvider>("reprise_bridge", m_provider);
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
    }

    void onDeinit() override
    {
        if (m_provider) {
            m_provider->disarm();
        }
    }

private:
    std::shared_ptr<InputHookProvider> m_provider;
};
}

std::string RepriseBridgeModule::moduleName() const
{
    return "reprise_bridge";
}

void RepriseBridgeModule::registerApi()
{
    if (auto registry = globalIoc()->resolve<muse::api::IApiRegister>(moduleName())) {
        registry->regApi<ToolsApi>(moduleName(), "MuseApi.RepriseTools");
    }
}

muse::modularity::IContextSetup* RepriseBridgeModule::newContext(const muse::modularity::ContextPtr& context) const
{
    return new RepriseBridgeContext(context);
}
}

#include "reprisebridgemodule.moc"

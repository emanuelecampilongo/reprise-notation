// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>

#include "extensions/iextensionsprovider.h"
#include "extensions/iextensionsession.h"
#include "notationanchors.h"
#include "pointertoolrouter.h"
#include "project/iprojectsession.h"

namespace reprise {
class SlurPreview;

class GestureHost final : public QObject
{
    Q_OBJECT

public:
    GestureHost(mu::notation::IControlledView& view, const mu::notation::INotationConfiguration& config);
    ~GestureHost() override;

    void open(const mu::notation::INotationPtr& notation);
    void setReleasePhase();
    void clear();

    Q_INVOKABLE bool captureStart(qreal x, qreal y);
    Q_INVOKABLE bool showSlurPreview(qreal x, qreal y);
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE bool commitSlur(qreal x, qreal y);

private:
    enum class Phase { Idle, Press, Move, Release };

    mu::notation::IControlledView& m_view;
    NotationAnchors m_anchors;
    std::optional<NotationAnchors::ChordAnchor> m_start;
    std::unique_ptr<SlurPreview> m_preview;
    Phase m_phase = Phase::Idle;
};

class ScriptedPointerTool final : public PointerTool
{
public:
    ScriptedPointerTool(mu::notation::IControlledView& view, const mu::notation::INotationConfiguration& config,
                        std::shared_ptr<mu::project::IProjectSession> project,
                        std::shared_ptr<muse::extensions::IExtensionsProvider> extensions,
                        muse::extensions::ExtensionUri uri, muse::io::path_t script);

    bool begin(const QMouseEvent& event) override;
    void move(const QMouseEvent& event) override;
    void finish(const QMouseEvent& event) override;
    void cancel() override;

private:
    bool call(const QString& function, const QMouseEvent& event, QJSValue* result = nullptr);

    GestureHost m_host;
    std::shared_ptr<mu::project::IProjectSession> m_project;
    std::shared_ptr<muse::extensions::IExtensionsProvider> m_extensions;
    muse::extensions::ExtensionUri m_uri;
    muse::io::path_t m_script;
    std::unique_ptr<muse::extensions::IExtensionSession> m_session;
    QJSValue m_callbacks;
    QJSValue m_hostApi;
    bool m_loadFailed = false;
    bool m_moveFailed = false;
};
}

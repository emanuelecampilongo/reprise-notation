// SPDX-License-Identifier: GPL-3.0-only
#include "scriptedpointertool.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QQuickPaintedItem>

#include "log.h"
#include "notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.h"

using mu::notation::IControlledView;
using mu::notation::INotationConfiguration;

namespace reprise {
class SlurPreview final : public QQuickPaintedItem
{
public:
    explicit SlurPreview(IControlledView& view)
        : QQuickPaintedItem(view.asItem()), m_view(view)
    {
        setAcceptedMouseButtons(Qt::NoButton);
        setAcceptHoverEvents(false);
        setClip(true);
        setZ(20);
        setVisible(false);
        const auto resize = [this]() { setSize(QSizeF(m_view.width(), m_view.height())); };
        connect(parentItem(), &QQuickItem::widthChanged, this, resize);
        connect(parentItem(), &QQuickItem::heightChanged, this, resize);
        if (auto* notationView = qobject_cast<mu::notation::AbstractNotationPaintView*>(parentItem())) {
            connect(notationView, &mu::notation::AbstractNotationPaintView::matrixChanged, this, [this]() {
                if (isVisible()) {
                    update();
                }
            });
        }
        resize();
    }

    void showCurve(const muse::PointF& start, const muse::PointF& end)
    {
        m_start = start;
        m_end = end;
        setVisible(true);
        update();
    }

    void paint(QPainter* painter) override
    {
        const QPointF start = m_view.fromLogical(m_start).toQPointF();
        const QPointF end = m_view.fromLogical(m_end).toQPointF();
        const QPointF span = end - start;
        const qreal height = qBound(8.0, qAbs(span.x()) * 0.2, 30.0);
        QPainterPath path(start);
        path.cubicTo(start + span * 0.3 - QPointF(0, height), start + span * 0.7 - QPointF(0, height), end);
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(QPen(QColor(33, 120, 210, 220), 2));
        painter->drawPath(path);
    }

private:
    IControlledView& m_view;
    muse::PointF m_start;
    muse::PointF m_end;
};

GestureHost::GestureHost(IControlledView& view, const INotationConfiguration& config)
    : m_view(view), m_anchors(view, config)
{
}

GestureHost::~GestureHost() = default;

void GestureHost::open(const mu::notation::INotationPtr& notation)
{
    clear();
    m_anchors.begin(notation, [this]() {
        clearPreview();
        m_phase = Phase::Idle;
    });
    m_phase = Phase::Press;
}

bool GestureHost::captureStart(qreal x, qreal y)
{
    if (m_phase != Phase::Press) {
        return false;
    }
    m_start = m_anchors.hitChord(QPointF(x, y));
    m_phase = Phase::Move;
    return m_start.has_value();
}

bool GestureHost::showSlurPreview(qreal x, qreal y)
{
    if (m_phase != Phase::Move || !m_start || !m_anchors.isValid(*m_start) || !qIsFinite(x) || !qIsFinite(y)) {
        clearPreview();
        return false;
    }
    if (!m_preview) {
        m_preview = std::make_unique<SlurPreview>(m_view);
    }
    const QPointF position(x, y);
    const auto end = m_anchors.hitChord(position);
    m_preview->showCurve(m_start->position(), end ? end->position() : m_view.toLogical(position));
    return true;
}

void GestureHost::clearPreview()
{
    if (m_preview) {
        m_preview->setVisible(false);
    }
}

void GestureHost::setReleasePhase()
{
    m_phase = Phase::Release;
}

bool GestureHost::commitSlur(qreal x, qreal y)
{
    if (m_phase != Phase::Release || !m_start) {
        return false;
    }
    m_phase = Phase::Idle;
    const auto end = m_anchors.hitChord(QPointF(x, y));
    return end && m_anchors.addSlur(*m_start, *end);
}

void GestureHost::clear()
{
    clearPreview();
    m_anchors.clear();
    m_start.reset();
    m_phase = Phase::Idle;
}

ScriptedPointerTool::ScriptedPointerTool(IControlledView& view, const INotationConfiguration& config,
                                         std::shared_ptr<mu::project::IProjectSession> project,
                                         std::shared_ptr<muse::extensions::IExtensionsProvider> extensions,
                                         muse::extensions::ExtensionUri uri, muse::io::path_t script)
    : m_host(view, config), m_project(std::move(project)), m_extensions(std::move(extensions)),
    m_uri(std::move(uri)), m_script(std::move(script))
{
}

bool ScriptedPointerTool::begin(const QMouseEvent& event)
{
    if (m_loadFailed || event.modifiers() != Qt::NoModifier || !m_extensions->isEnabled(m_uri)) {
        return false;
    }
    if (!m_session) {
        m_session = m_extensions->newSession(m_uri, m_script);
        if (!m_session || !m_session->evaluate()) {
            LOGE() << "Reprise tool session could not load: " << m_uri.toString();
            m_session.reset();
            m_loadFailed = true;
            return false;
        }
        m_callbacks = m_session->exports();
        if (!m_callbacks.property(QStringLiteral("begin")).isCallable()
            || !m_callbacks.property(QStringLiteral("move")).isCallable()
            || !m_callbacks.property(QStringLiteral("finish")).isCallable()) {
            LOGE() << "Reprise tool script must export begin, move and finish";
            m_loadFailed = true;
            return false;
        }
        m_hostApi = m_session->wrapQObject(&m_host);
        LOGI() << "Reprise tool script loaded: " << m_uri.toString();
    }

    m_host.open(m_project->currentNotation());
    m_moveFailed = false;
    QJSValue result;
    if (call(QStringLiteral("begin"), event, &result) && result.isBool() && result.toBool()) {
        return true;
    }
    m_host.clear();
    return false;
}

void ScriptedPointerTool::move(const QMouseEvent& event)
{
    if (!m_moveFailed && !call(QStringLiteral("move"), event)) {
        m_moveFailed = true;
        m_host.clear();
    }
}

void ScriptedPointerTool::finish(const QMouseEvent& event)
{
    if (!m_moveFailed) {
        m_host.setReleasePhase();
        call(QStringLiteral("finish"), event);
    }
    m_host.clear();
}

void ScriptedPointerTool::cancel()
{
    m_host.clear();
}

bool ScriptedPointerTool::call(const QString& function, const QMouseEvent& event, QJSValue* result)
{
    if (!m_extensions->isEnabled(m_uri)) {
        return false;
    }
    const QPointF position = event.position();
    const QJSValue value = m_callbacks.property(function).call({ m_hostApi, position.x(), position.y() });
    if (value.isError()) {
        LOGE() << "Reprise tool callback failed: " << value.toString();
        m_loadFailed = true;
        return false;
    }
    if (result) {
        *result = value;
    }
    return true;
}
}

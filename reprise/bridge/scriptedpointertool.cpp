// SPDX-License-Identifier: GPL-3.0-only
#include "scriptedpointertool.h"
#include "markmarqueehit.h"
#include "chordmarkings.h"
#include "passagecopyeditor.h"
#include "scopededitoroffer.h"
#include "durationreflow.h"
#include "scopedheldmidiadmission.h"
#include "../runtime/installed-preference-layout.h"
#include "staffnotationedits.h"
#include "preparedurationtransition.h"
#include <QJSEngine>
#include <QThread>
#include <unordered_map>
#include <unordered_set>
#include "trustedbundlepaths.h"
#include "interactive/iinteractive.h"

#include <QGuiApplication>
#include <QCursor>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QTimer>
#include <QMouseEvent>
#include <QStyleHints>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>
#include <QQuickPaintedItem>
#include <QQuickWindow>

#include "log.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"
#include "notation/inotationselection.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/page.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/mscore.h"
#include "scopedkeyevent.h"
#include "scopedkeyboardplatform.h"
#include "scopedrhythmickey.h"
#include "scopedrhythmicrequest.h"
#include "notation/inotationconfiguration.h"
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
#include "midi/imidiinport.h"
#include "midiremote/imidiremote.h"
#endif
#include "engraving/dom/input.h"
#include "engraving/dom/inputposition.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/property.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stringdata.h"
#include "engraving/editing/navigation.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationelements.h"
#include "notation/inotationundostack.h"
#include "anchoredmark.h"
#include "onsetaudition.h"
#include "audio/main/iplayback.h"
#include "notation/imasternotation.h"
#include "notation/inotationplayback.h"
#include "playback/iplaybackcontroller.h"
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
#include "playback/playbackcommands.h"
#include "shortcuts_v2/icommandshortcutsregister.h"
#include "scopednativefallback.h"
#endif
#include "scopedbundlesettings.h"
#include "notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.h"
#include "notationscene/qml/MuseScore/NotationScene/noteinputcursor.h"

using mu::notation::IControlledView;
using mu::notation::INotationConfiguration;

namespace reprise {
namespace {
std::optional<NotationAnchors::SpanKind> spanKind(const QString& name)
{
    if (name == QStringLiteral("slur")) {
        return NotationAnchors::SpanKind::Slur;
    }
    if (name == QStringLiteral("crescendo")) {
        return NotationAnchors::SpanKind::Crescendo;
    }
    if (name == QStringLiteral("octave-above")) {
        return NotationAnchors::SpanKind::OctaveAbove;
    }
    if (name == QStringLiteral("octave-below")) return NotationAnchors::SpanKind::OctaveBelow;
    if (name == QStringLiteral("fifteenth-above")) return NotationAnchors::SpanKind::FifteenthAbove;
    if (name == QStringLiteral("fifteenth-below")) return NotationAnchors::SpanKind::FifteenthBelow;
    if (name == QStringLiteral("twenty-second-above")) return NotationAnchors::SpanKind::TwentySecondAbove;
    if (name == QStringLiteral("twenty-second-below")) return NotationAnchors::SpanKind::TwentySecondBelow;
    if (name == QStringLiteral("crescendo-line")) return NotationAnchors::SpanKind::CrescendoLine;
    if (name == QStringLiteral("diminuendo-line")) return NotationAnchors::SpanKind::DiminuendoLine;
    if (name == QStringLiteral("trill")) return NotationAnchors::SpanKind::Trill;
    if (name == QStringLiteral("up-prall")) return NotationAnchors::SpanKind::UpPrall;
    if (name == QStringLiteral("down-prall")) return NotationAnchors::SpanKind::DownPrall;
    if (name == QStringLiteral("prall-prall")) return NotationAnchors::SpanKind::PrallPrall;
    if (name == QStringLiteral("pedal-star")) return NotationAnchors::SpanKind::PedalStar;
    if (name == QStringLiteral("pedal-hooks")) return NotationAnchors::SpanKind::PedalHooks;
    if (name == QStringLiteral("pedal-end-angle")) return NotationAnchors::SpanKind::PedalEndAngle;
    if (name == QStringLiteral("pedal-angles")) return NotationAnchors::SpanKind::PedalAngles;
    if (name == QStringLiteral("pedal-start-angle")) return NotationAnchors::SpanKind::PedalStartAngle;
    if (name == QStringLiteral("guitar-vibrato-wide")) return NotationAnchors::SpanKind::GuitarVibratoWide;
    if (name == QStringLiteral("sawtooth-vibrato")) return NotationAnchors::SpanKind::SawtoothVibrato;
    if (name == QStringLiteral("sawtooth-vibrato-wide")) return NotationAnchors::SpanKind::SawtoothVibratoWide;
    if (name == QStringLiteral("wavy-glissando")) return NotationAnchors::SpanKind::WavyGlissando;
    if (name == QStringLiteral("let-ring")) return NotationAnchors::SpanKind::LetRing;
    if (name == QStringLiteral("palm-mute")) return NotationAnchors::SpanKind::PalmMute;
    if (name == QStringLiteral("staff-line")) return NotationAnchors::SpanKind::StaffLine;
    if (name == QStringLiteral("system-line")) return NotationAnchors::SpanKind::SystemLine;
    if (name == QStringLiteral("plain-line")) return NotationAnchors::SpanKind::PlainLine;
    if (name == QStringLiteral("right-arrow")) return NotationAnchors::SpanKind::RightArrow;
    if (name == QStringLiteral("left-arrow")) return NotationAnchors::SpanKind::LeftArrow;
    if (name == QStringLiteral("barre-line")) return NotationAnchors::SpanKind::BarreLine;
    if (name == QStringLiteral("ritardando")) return NotationAnchors::SpanKind::Ritardando;
    if (name == QStringLiteral("rallentando")) return NotationAnchors::SpanKind::Rallentando;
    if (name == QStringLiteral("accelerando")) return NotationAnchors::SpanKind::Accelerando;
    if (name == QStringLiteral("allargando")) return NotationAnchors::SpanKind::Allargando;
    if (name == QStringLiteral("calando")) return NotationAnchors::SpanKind::Calando;
    if (name == QStringLiteral("lentando")) return NotationAnchors::SpanKind::Lentando;
    if (name == QStringLiteral("morendo")) return NotationAnchors::SpanKind::Morendo;
    if (name == QStringLiteral("precipitando")) return NotationAnchors::SpanKind::Precipitando;
    if (name == QStringLiteral("smorzando")) return NotationAnchors::SpanKind::Smorzando;
    if (name == QStringLiteral("sostenuto")) return NotationAnchors::SpanKind::Sostenuto;
    if (name == QStringLiteral("stringendo")) return NotationAnchors::SpanKind::Stringendo;
    if (name == QStringLiteral("glissando")) return NotationAnchors::SpanKind::Glissando;
    if (name == QStringLiteral("pedal")) return NotationAnchors::SpanKind::Pedal;
    if (name == QStringLiteral("guitar-vibrato")) return NotationAnchors::SpanKind::GuitarVibrato;
    if (name == QStringLiteral("diminuendo")) {
        return NotationAnchors::SpanKind::Diminuendo;
    }
    return {};
}
}

class SpanPreview final : public QQuickPaintedItem
{
public:
    explicit SpanPreview(IControlledView& view)
        : QQuickPaintedItem(view.asItem()), m_view(view)
    {
        setAcceptedMouseButtons(Qt::NoButton);
        setAcceptHoverEvents(false);
        setClip(true);
        setZ(20);
        setVisible(false);
        const auto resize = [this]() {
            setSize(QSizeF(m_view.width(), m_view.height()));
            if (isVisible()) refreshGeometry();
        };
        connect(this, &QQuickItem::visibleChanged, this, [this]() {
            if (isVisible()) refreshGeometry();
        });
        connect(parentItem(), &QQuickItem::widthChanged, this, resize);
        connect(parentItem(), &QQuickItem::heightChanged, this, resize);
        if (auto* notationView = qobject_cast<mu::notation::AbstractNotationPaintView*>(parentItem())) {
            connect(notationView, &mu::notation::AbstractNotationPaintView::matrixChanged, this, [this]() {
                if (isVisible()) {
                    refreshGeometry();
                }
            });
        }
        resize();
    }

    void showSpan(NotationAnchors::SpanKind kind, const muse::PointF& start, const muse::PointF& end, bool crossSystem)
    {
        m_kind = kind;
        m_rectangle = false;
        m_start = start;
        m_end = end;
        m_crossSystem = crossSystem;
        if (isVisible()) refreshGeometry();
        else setVisible(true);
    }

    void showRectangle(const muse::PointF& start, const muse::PointF& end)
    {
        m_rectangle = true;
        m_start = start;
        m_end = end;
        if (isVisible()) refreshGeometry();
        else setVisible(true);
    }

    void paint(QPainter* painter) override
    {
        const QPointF start = m_viewStart;
        const QPointF end = m_viewEnd;
        if (!qIsFinite(start.x()) || !qIsFinite(start.y()) || !qIsFinite(end.x()) || !qIsFinite(end.y())) return;
        if (m_rectangle) {
            const QRectF box = QRectF(start, end).normalized();
            painter->setPen(QPen(QColor(33, 120, 210, 220), 1));
            painter->setBrush(QColor(33, 120, 210, 32));
            painter->drawRect(box);
            return;
        }
        QPainterPath path;
        const auto appendSpan = [this, &path](const QPointF& from, const QPointF& to, bool firstHalf, bool lastHalf) {
            if (m_kind == NotationAnchors::SpanKind::Slur) {
                const QPointF span = to - from;
                const qreal height = qBound(8.0, qAbs(span.x()) * 0.2, 30.0);
                path.moveTo(from);
                path.cubicTo(from + span * 0.3 - QPointF(0, height), from + span * 0.7 - QPointF(0, height), to);
            } else if (m_kind == NotationAnchors::SpanKind::Glissando || m_kind == NotationAnchors::SpanKind::WavyGlissando
                       || m_kind == NotationAnchors::SpanKind::PlainLine || m_kind == NotationAnchors::SpanKind::RightArrow
                       || m_kind == NotationAnchors::SpanKind::LeftArrow) {
                path.moveTo(from);
                path.lineTo(to);
            } else if (m_kind != NotationAnchors::SpanKind::Crescendo
                       && m_kind != NotationAnchors::SpanKind::Diminuendo) {
                using Kind = NotationAnchors::SpanKind;
                const bool below = m_kind == Kind::OctaveBelow || m_kind == Kind::FifteenthBelow
                                   || m_kind == Kind::TwentySecondBelow || m_kind == Kind::CrescendoLine
                                   || m_kind == Kind::DiminuendoLine || m_kind == Kind::Pedal
                                   || m_kind == Kind::PedalStar
                                   || m_kind == Kind::PedalHooks
                                   || m_kind == Kind::PedalEndAngle
                                   || m_kind == Kind::PedalAngles
                                   || m_kind == Kind::PedalStartAngle;
                const qreal height = below ? qMax(from.y(), to.y()) + 25 : qMin(from.y(), to.y()) - 25;
                path.moveTo(from.x(), height);
                path.lineTo(to.x(), height);
                if (lastHalf) path.lineTo(to.x(), height + (below ? -5 : 5));
            } else {
                const qreal baseline = qMax(from.y(), to.y()) + 22;
                const bool closes = m_kind == NotationAnchors::SpanKind::Diminuendo;
                const qreal aperture1 = firstHalf ? (closes ? 8 : 0) : 4;
                const qreal aperture2 = lastHalf ? (closes ? 0 : 8) : 4;
                path.moveTo(from.x(), baseline - aperture1);
                path.lineTo(to.x(), baseline - aperture2);
                path.moveTo(from.x(), baseline + aperture1);
                path.lineTo(to.x(), baseline + aperture2);
            }
        };
        if (m_crossSystem) {
            appendSpan(start, QPointF(qMin(m_viewWidth - 12, start.x() + 72), start.y()), true, false);
            appendSpan(QPointF(qMax(12.0, end.x() - 72), end.y()), end, false, true);
        } else {
            appendSpan(start, end, true, true);
        }
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(QPen(QColor(33, 120, 210, 220), 2));
        painter->drawPath(path);
    }

private:
    // Only the GUI reads the owning view, including on zoom or scroll.
    void refreshGeometry()
    {
        m_viewStart = m_view.fromLogical(m_start).toQPointF();
        m_viewEnd = m_view.fromLogical(m_end).toQPointF();
        m_viewWidth = width();
        update();
    }

    QPointF m_viewStart;
    QPointF m_viewEnd;
    qreal m_viewWidth = 0;
    NotationAnchors::SpanKind m_kind = NotationAnchors::SpanKind::Slur;
    bool m_crossSystem = false;
    bool m_rectangle = false;
    IControlledView& m_view;
    muse::PointF m_start;
    muse::PointF m_end;
};

GestureHost::GestureHost(IControlledView& view, const INotationConfiguration& config,
                         const std::shared_ptr<mu::project::IProjectSession>& project)
    : m_view(view), m_anchors(view, config), m_retainedAnchors(view, config), m_project(project)
{
}

GestureHost::~GestureHost() = default;

void GestureHost::open(const mu::notation::INotationPtr& notation)
{
    clear();
    m_notation = notation;
    m_anchors.begin(notation, [this]() {
        stopHeldAudition();
        clearPreview();
        m_phase = Phase::Idle;
    });
    m_phase = Phase::Press;
}

void GestureHost::configureStorage(const QString& path, const QString& bundlePreferencePath)
{
    m_storage = std::make_unique<ScopedBundleSettings>(path);
    m_bundlePreferencePath = bundlePreferencePath;
}

bool GestureHost::bundlePreferenceEnabled(const QString& setting) const
{
    return scopedBooleanPreferenceEnabled(m_bundlePreferencePath, setting);
}

QVariantMap GestureHost::storedSettings() const
{
    return m_storage ? m_storage->read().value(QStringLiteral("value")).toMap() : QVariantMap();
}

bool GestureHost::applyMarkAt(qreal x, qreal y, const QString& kind, const QString& code)
{
    if (m_phase != Phase::Press && (m_phase != Phase::Release || !m_rectangleStart)) {
        return false;
    }
    const auto mark = AnchoredMark::parse(kind, code);
    if (!mark) {
        return false;
    }
    m_phase = Phase::Idle;
    return applyAnchoredMark(m_view, m_notation.lock(), QPointF(x, y), 4.0, *mark);
}

bool GestureHost::storeChordAnchor(qreal x, qreal y)
{
    if (m_phase != Phase::Release || !m_start || !m_anchors.isValid(*m_start)) {
        return false;
    }
    m_retainedAnchors.begin(m_notation.lock());
    m_retainedChord = m_retainedAnchors.hitChord(QPointF(x, y));
    return hasChordAnchor();
}

bool GestureHost::hasChordAnchor() const
{
    return m_retainedChord && m_retainedAnchors.isValid(*m_retainedChord);
}

void GestureHost::clearChordAnchor()
{
    m_retainedChord.reset();
    m_retainedAnchors.clear();
}

int GestureHost::copyMarkingsTo(qreal x, qreal y, bool articulations, bool dynamics)
{
    if (m_phase != Phase::Release || !m_start || !m_anchors.isValid(*m_start)
        || !hasChordAnchor() || (!articulations && !dynamics)) {
        return 0;
    }
    const auto target = m_retainedAnchors.hitChord(QPointF(x, y));
    const auto families = articulations && dynamics ? MarkFamilies::Both
                          : (articulations ? MarkFamilies::Articulations : MarkFamilies::Dynamics);
    const auto changed = target ? m_retainedAnchors.copyMarkings(*m_retainedChord, *target, families) : 0;
    clearChordAnchor();
    return int(changed);
}

std::optional<CopyArea> GestureHost::rangeCopyTarget(const CopyArea& source, qreal x, qreal y, CopyAlignment alignment) const
{
    const auto notation = m_notation.lock();
    const auto onset = m_anchors.hitOnset(QPointF(x, y));
    const auto* segment = onset ? m_anchors.resolveOnset(*onset) : nullptr;
    auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!score || !segment || segment->score() != score || !segment->measure()) return {};
    return measureAlignedCopyTarget(*score, source, segment->measure()->tick(), onset->staff(), alignment);
}

bool GestureHost::previewRangeCopyAt(qreal x, qreal y)
{
    return previewRangeCopy(x, y, CopyAlignment::WholeMeasures);
}

bool GestureHost::previewMeasureAlignedRangeCopyAt(qreal x, qreal y)
{
    return previewRangeCopy(x, y, CopyAlignment::PreserveBeatOffsets);
}

bool GestureHost::previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial)
{
    return previewNativeAlignedCopyAt(x, y, allowPartial, false);
}

bool GestureHost::previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial, bool allowOverlap)
{
    if (m_phase != Phase::Press || m_view.isNoteEnterMode()) return false;
    m_nativeAlignedCopy = false;
    m_copyAllowsOverlap = allowOverlap;
    m_copyAlignment = allowPartial ? CopyAlignment::PreserveBeatOffsets : CopyAlignment::WholeMeasures;
    const auto notation = m_notation.lock();
    m_copyRevision.reset();
    m_copySource = nativeCopyableRange(notation, m_copyAlignment);
    m_copyTarget.reset();
    if (!m_copySource || notation->interaction() != m_view.notationInteraction()
        || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto* score = notation->elements()->msScore();
    m_copyTarget = nativeAlignedCopyTargetAt(*score, *m_copySource, m_view.toLogical(QPointF(x, y)), m_copyAllowsOverlap);
    if (!m_copyTarget) return false;
    if (!allowPartial) {
        const auto endTick = m_copyTarget->tick + m_copyTarget->length;
        const auto* end = score->tick2measure(endTick - mu::engraving::Fraction::fromTicks(1));
        if (!end || end->endTick() != endTick) return false;
    }
    m_copyRevision = score->undoStack()->editRevision();
    m_nativeAlignedCopy = true;
    m_phase = Phase::Move;
    return true;
}

bool GestureHost::commitNativeAlignedCopyAt(qreal x, qreal y)
{
    if (m_phase != Phase::Release || !std::exchange(m_nativeAlignedCopy, false)
        || m_view.isNoteEnterMode() || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    const auto source = std::exchange(m_copySource, std::nullopt);
    const auto target = std::exchange(m_copyTarget, std::nullopt);
    const auto revision = std::exchange(m_copyRevision, std::nullopt);
    if (!notation || notation->interaction() != m_view.notationInteraction() || !source || !target || !revision
        || nativeCopyableRange(notation, m_copyAlignment) != source
        || notation->elements()->msScore()->undoStack()->editRevision() != *revision) return false;
    m_phase = Phase::Idle;
    return dropNativeAlignedCopy(notation, *source, *target, m_view.toLogical(QPointF(x, y)),
                                 m_copyAlignment, m_copyAllowsOverlap);
}

bool GestureHost::previewRangeCopy(qreal x, qreal y, CopyAlignment alignment)
{
    if (m_phase != Phase::Press || m_view.isNoteEnterMode()) return false;
    m_nativeAlignedCopy = false;
    m_copyAllowsOverlap = false;
    m_copyAlignment = alignment;
    const auto notation = m_notation.lock();
    m_copyRevision.reset();
    m_copySource = copyableMeasureRange(notation, alignment);
    m_copyTarget = m_copySource ? rangeCopyTarget(*m_copySource, x, y, alignment) : std::nullopt;
    if (!m_copyTarget) {
        m_copySource.reset();
        return false;
    }
    m_copyRevision = notation->elements()->msScore()->undoStack()->editRevision();
    m_phase = Phase::Move;
    return true;
}

bool GestureHost::previewFilteredRangeCopyAt(qreal x, qreal y)
{
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    if (!interaction || m_view.currentScaling() <= 0) return false;
    const auto position = m_view.toLogical(QPointF(x, y));
    if (const auto* item = interaction->hitElement(position, float(4.0 / m_view.currentScaling()));
        item && interaction->isOutgoingDragElementAllowed(item)) return false;
    return previewRangeCopyAt(x, y);
}

bool GestureHost::commitRangeCopyAt(qreal x, qreal y)
{
    if (m_phase != Phase::Release || m_nativeAlignedCopy || !m_copySource || !m_copyTarget || m_view.isNoteEnterMode()) return false;
    const auto notation = m_notation.lock();
    const auto source = std::exchange(m_copySource, std::nullopt);
    const auto destination = std::exchange(m_copyTarget, std::nullopt);
    const auto revision = std::exchange(m_copyRevision, std::nullopt);
    if (!revision || copyableMeasureRange(notation, m_copyAlignment) != source
        || notation->elements()->msScore()->undoStack()->editRevision() != *revision
        || rangeCopyTarget(*source, x, y, m_copyAlignment) != destination) return false;
    m_phase = Phase::Idle;
    auto* score = notation->elements()->msScore();
    const auto data = notation->interaction()->selection()->mimeData();
    const auto changed = pasteMeasureAlignedCopy(*score, *notation->undoStack(), *source, *destination, data);
    if (!changed) mu::engraving::MScore::setError(mu::engraving::MsError::MS_NO_ERROR);
    return changed;
}

bool GestureHost::requestPassageCopyEditor(qreal x, qreal y, const QString& file, const QString& title, bool markings)
{
    if (m_phase != Phase::Release || m_nativeAlignedCopy || !m_copySource || !m_copyTarget || m_view.isNoteEnterMode()
        || m_passageEditorRequest || title.trimmed().isEmpty() || title.size() > 160) return false;
    const auto source = std::exchange(m_copySource, std::nullopt);
    const auto target = std::exchange(m_copyTarget, std::nullopt);
    const auto notation = m_notation.lock();
    const auto revision = std::exchange(m_copyRevision, std::nullopt);
    if (!revision || copyableMeasureRange(notation) != source
        || notation->elements()->msScore()->undoStack()->editRevision() != *revision
        || rangeCopyTarget(*source, x, y, CopyAlignment::WholeMeasures) != target) return false;
    m_phase = Phase::Idle;
    m_passageEditorRequest = PassageEditorRequest{*source, *target, file, title, markings};
    return true;
}

std::optional<PassageEditorRequest> GestureHost::takePassageEditorRequest()
{
    return std::exchange(m_passageEditorRequest, std::nullopt);
}

int GestureHost::platformDragDistance() const
{
    return QGuiApplication::styleHints()->startDragDistance();
}

bool GestureHost::captureStaffMeasureRhythm(qreal x, qreal y)
{
    if (m_view.isNoteEnterMode()) return false;
    return captureInputPosition(x, y);
}

bool GestureHost::captureInputPosition(qreal x, qreal y)
{
    if (m_phase != Phase::Press) return false;
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    if (!interaction || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    m_start = m_anchors.hitStaffMeasureRhythm(QPointF(x, y));
    if (!m_start) return false;
    m_phase = Phase::Move;
    return true;
}

void GestureHost::prepareMeasureIntervalPress(bool adjacent)
{
    if ((!adjacent || m_carriedScoreRange)
        && (!m_rememberedRange || !m_rememberedRange->projection)) m_rememberedRange.reset();
    m_carriedScoreRange = adjacent && m_rememberedRange.has_value();
    m_previousPressMeasures = adjacent && !m_carriedMeasureInterval
        ? std::exchange(m_rememberedMeasures, std::nullopt) : std::nullopt;
    m_previousExactMeasureSpanAttempt = adjacent && !m_carriedMeasureInterval && m_exactMeasureSpanAttempted;
    m_exactMeasureSpanAttempted = false;
    m_rememberedMeasures.reset();
    m_carriedMeasureInterval = false;
}

void GestureHost::prepareMeasureSurfacePress(bool adjacent, bool doublePress)
{
    if (!adjacent || (!doublePress && m_carriedMeasureSurface)) m_rememberedMeasureSurface.reset();
    m_carriedMeasureSurface = !doublePress && adjacent && m_rememberedMeasureSurface.has_value();
}

void GestureHost::discardRememberedMeasureInterval()
{
    m_rememberedRange.reset();
    m_carriedScoreRange = false;
    m_rememberedMeasures.reset();
    m_previousPressMeasures.reset();
    m_carriedMeasureInterval = false;
    m_exactMeasureSpanAttempted = false;
    m_previousExactMeasureSpanAttempt = false;
    m_rememberedMeasureSurface.reset();
    m_carriedMeasureSurface = false;
}

bool GestureHost::rememberSelectedMeasureInterval()
{
    return rememberMeasureInterval(false);
}

bool GestureHost::rememberMeasureInterval(bool exactSpan)
{
    m_rememberedMeasures.reset();
    const auto prior = std::exchange(m_previousPressMeasures, std::nullopt);
    const bool previousExactAttempt = std::exchange(m_previousExactMeasureSpanAttempt, false);
    m_exactMeasureSpanAttempted = exactSpan;
    if (m_phase != Phase::Press || m_view.isNoteEnterMode()) return false;
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    const auto undo = notation ? notation->undoStack() : nullptr;
    const auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    const bool qa = qEnvironmentVariableIsSet("REPRISE_RANGE_QA");
    if (qa) {
        LOGI() << "Range QA: selection=" << bool(selection) << " range=" << bool(range)
               << " notationUndoLocked=" << bool(undo && undo->isLocked())
               << " mainScore=" << bool(score && score->isMaster())
               << " linkedParts=" << bool(score && score->masterScore() && !score->masterScore()->excerpts().empty())
               << " transaction=" << bool(score && score->undoStack() && score->undoStack()->hasActiveTransaction());
    }
    if (!interaction || !undo || undo->isLocked() || !score || !score->isMaster() || score->readOnly()
        || (!exactSpan && !score->masterScore()->excerpts().empty()) || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    // The exact-span caller distinguishes a real range present before the
    // first ordinary press from a one-bar selection created by that click.
    // The existing router computes adjacency using native double-click time,
    // distance and modifiers; no extra timer or guessed mouse state is used.
    // Even when the live selection is another range, only the previous
    // snapshot is eligible during that adjacent second ordinary press.
    if (exactSpan && previousExactAttempt && !prior) return false;
    if (!range || (exactSpan && previousExactAttempt)) {
        // Qt Quick can deliver the second ordinary press as well as a double
        // press. The native first click has already collapsed the range. It
        // may be carried across that one adjacent press, never a click chain.
        if (!prior || prior->notation.lock() != notation || prior->revision != score->undoStack()->editRevision()) {
            return false;
        }
        m_rememberedMeasures = prior;
        m_carriedMeasureInterval = true;
        if (qa) { LOGI() << "Range QA: interval carried across the adjacent ordinary press"; }
        return true;
    }
    // Native selection endpoints can land on the last rhythmic segment,
    // even when a whole bar is visibly selected. The native measure extent
    // also handles a selection that ends at the next measure's first tick.
    const auto extent = range->measureBaseRange();
    if (!extent.startMeasureBase || !extent.endMeasureBase || (!exactSpan && extent.startMeasureBase == extent.endMeasureBase)
        || !extent.startMeasureBase->isMeasure() || !extent.endMeasureBase->isMeasure()) return false;
    const auto* first = mu::engraving::toMeasure(extent.startMeasureBase);
    const auto* last = mu::engraving::toMeasure(extent.endMeasureBase);
    const auto firstStaff = range->startStaffIndex();
    const auto endStaff = range->endStaffIndex();
    if (firstStaff >= endStaff || endStaff > score->nstaves()) return false;
    bool valid = !exactSpan || (range->startTick() == first->tick() && range->endTick() == last->endTick()
                                && score->masterScore()->excerpts().empty());
    int count = 0;
    for (const auto* bar = first; bar && bar->tick() <= last->tick(); bar = bar->nextMeasure()) {
        if (++count > 128 || bar->isMMRest() || bar->coveringMMRestOrThis() != bar) {
            if (!exactSpan) return false;
            valid = false;
            break;
        }
        if (bar != last) continue;
        m_rememberedMeasures = RememberedMeasureInterval{notation, first->tick(), last->tick(), firstStaff, endStaff,
                                                         score->undoStack()->editRevision(), valid};
        if (qa) { LOGI() << "Range QA: eligible interval remembered"; }
        return true;
    }
    if (exactSpan) {
        // Preserve the fact that an explicit range was claimed, even when
        // unsupported. A subsequent double click cannot substitute an anchor.
        m_rememberedMeasures = RememberedMeasureInterval{notation, first->tick(), last->tick(), firstStaff, endStaff,
                                                         score->undoStack()->editRevision(), false};
        return true;
    }
    return false;
}

bool GestureHost::rememberSelectedMeasureIntervalAt(qreal x, qreal y)
{
    return rememberMeasureIntervalAt(x, y, false);
}

bool GestureHost::rememberCompleteMeasureSpanAt(qreal x, qreal y)
{
    return rememberMeasureIntervalAt(x, y, true);
}

bool GestureHost::rememberMeasureIntervalAt(qreal x, qreal y, bool exactSpan)
{
    const bool continuing = m_previousPressMeasures.has_value();
    // A rejected adjacent snapshot (for example after an intervening edit)
    // must not turn the second press into a new local, potentially writing
    // action. Report a claimed range attempt; the release validates it.
    if (!rememberMeasureInterval(exactSpan)) return continuing;
    const auto onset = m_anchors.hitOnset(QPointF(x, y));
    const auto* segment = onset ? m_anchors.resolveOnset(*onset) : nullptr;
    const auto* measure = segment ? segment->measure() : nullptr;
    if (measure && m_rememberedMeasures->contains(measure->tick(), onset->staff())) return true;
    // The ordinary click still goes to the view. Do not retain the old
    // interval or modify that selection when this press landed outside it.
    m_rememberedMeasures.reset();
    return false;
}

bool GestureHost::selectRememberedMeasureInterval()
{
    return restoreRememberedMeasureInterval(false);
}

bool GestureHost::selectRememberedMeasureIntervalWithStaffExtent()
{
    return restoreRememberedMeasureInterval(true);
}

bool GestureHost::restoreRememberedMeasureInterval(bool preserveStaffExtent)
{
    const auto remembered = std::exchange(m_rememberedMeasures, std::nullopt);
    if (qEnvironmentVariableIsSet("REPRISE_RANGE_QA")) {
        LOGI() << "Range QA: restore requested; hasSnapshot=" << bool(remembered);
    }
    if (!remembered || !remembered->valid || m_phase != Phase::Release || !m_start || m_view.isNoteEnterMode()) return false;
    const auto notation = m_notation.lock();
    if (!notation || remembered->notation.lock() != notation) return false;
    const auto undo = notation->undoStack();
    const auto interaction = notation->interaction();
    if (!undo || undo->isLocked() || !interaction || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    auto* rhythm = m_anchors.resolveRhythm(*m_start);
    auto* score = rhythm ? rhythm->score() : nullptr;
    if (!score || score->readOnly() || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || score->undoStack()->editRevision() != remembered->revision) return false;
    const auto staff = rhythm->staffIdx();
    auto* first = score->tick2measure(remembered->first);
    auto* last = score->tick2measure(remembered->last);
    const auto* clicked = rhythm->findMeasure();
    if (!clicked || !remembered->contains(clicked->tick(), staff)
        || staff >= score->nstaves() || !first || !last || (!preserveStaffExtent && first == last) || first->tick() != remembered->first
        || last->tick() != remembered->last || !first->first(mu::engraving::SegmentType::ChordRest) || !last->last()) return false;
    const auto firstStaff = preserveStaffExtent ? remembered->firstStaff : staff;
    const auto endStaff = preserveStaffExtent ? remembered->endStaff : staff + 1;
    if (firstStaff >= endStaff || endStaff > score->nstaves()) return false;
    using mu::engraving::SelectType;
    if (!interaction->select({first}, SelectType::SINGLE, firstStaff).success()
        || !interaction->select({last}, SelectType::RANGE, endStaff - 1).success()) return false;
    const auto selection = interaction->selection();
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    return range && range->startTick() == first->tick() && range->endTick() == last->endTick()
           && range->startStaffIndex() == firstStaff && range->endStaffIndex() == endStaff;
}

namespace {
using mu::engraving::EngravingItem;

bool supportedRectangleType(const QString& type)
{
    // Permit only marking types that can be removed without deleting rhythm.
    // The calling extension chooses its own subset; no tool policy lives here.
    static const QStringList namedTypes{
        "Tempo", "SystemText", "RehearsalMark", "PlayTechAnnotation", "Expression",
        "Arpeggio", "TremoloSingleChord", "ChordLine",
        "SlurSegment", "HairpinSegment", "OttavaSegment", "TrillSegment",
        "LetRingSegment", "VibratoSegment", "PalmMuteSegment", "TextLineSegment",
        "PedalSegment", "GlissandoSegment", "GradualTempoChangeSegment"
    };
    if (namedTypes.contains(type)) return true;
    return type == QStringLiteral("articulation") || type == QStringLiteral("ornament")
        || type == QStringLiteral("fermata") || type == QStringLiteral("fingering")
        || type == QStringLiteral("dynamic") || type == QStringLiteral("staff-text");
}

bool rectangleTypesValid(const QStringList& types)
{
    return !types.empty() && types.size() <= 24 && std::all_of(types.begin(), types.end(), supportedRectangleType);
}

bool matchesRectangleKind(const EngravingItem* item, const QStringList& types)
{
    return (item->isArticulation() && types.contains(QStringLiteral("articulation")))
        || (item->isOrnament() && types.contains(QStringLiteral("ornament")))
        || (item->isFermata() && types.contains(QStringLiteral("fermata")))
        || (item->isFingering() && types.contains(QStringLiteral("fingering")))
        || (item->isDynamic() && types.contains(QStringLiteral("dynamic")))
        || (item->isStaffText() && types.contains(QStringLiteral("staff-text")))
        || (types.contains(QLatin1StringView(item->typeName())));
}

bool matchesRectangleType(const EngravingItem* item, const QStringList& types)
{
    return item && item->selectable() && !item->generated() && item->visible() && matchesRectangleKind(item, types);
}

mu::engraving::Score* liveSelectionScore(const mu::notation::INotationPtr& notation, IControlledView& view)
{
    // Filtering and selecting marks is local to the active notation. Native
    // undoable mark edits handle linked elements; do not reject a whole score
    // merely because it has excerpts, or reject an active excerpt itself.
    auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    const auto interaction = notation ? notation->interaction() : nullptr;
    if (!interaction || view.notationInteraction() != interaction || view.isNoteEnterMode()
        || !score || !score->masterScore() || score->readOnly()
        || !score->undoStack() || score->undoStack()->isLocked() || score->undoStack()->hasActiveTransaction()
        || score->selection().isLocked() || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return nullptr;
    return score;
}
}

namespace {
using namespace mu::engraving;
Score* pointerSelectionScore(const mu::notation::INotationPtr& notation, IControlledView& view, bool allowGrip = false)
{
    const auto interaction = notation ? notation->interaction() : nullptr;
    auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!score || !interaction || interaction != view.notationInteraction() || view.isNoteEnterMode()
        || score->readOnly() || !score->undoStack() || score->undoStack()->isLocked()
        || score->undoStack()->hasActiveTransaction() || score->selection().isLocked()
        || interaction->isTextEditingStarted() || (!allowGrip && interaction->isGripEditStarted())
        || interaction->isDragStarted()) return nullptr;
    return score;
}

EngravingItem* pointerSelectionItem(const mu::notation::INotationPtr& notation, IControlledView& view, const QPointF& point)
{
    const auto* score = pointerSelectionScore(notation, view, true);
    if (!score || !qIsFinite(point.x()) || !qIsFinite(point.y())
        || view.currentScaling() <= 0) return nullptr;
    const auto interaction = notation->interaction();
    const auto hits = interaction->hitElements(view.toLogical(point), float(3 / view.currentScaling()));
    auto* item = hits.empty() ? nullptr : hits.back();
    // A native first click can already expose spanner grips. Only the very
    // same selected spanner remains eligible while that grip is active.
    if (interaction->isGripEditStarted()
        && (!item || !item->isSpannerSegment() || score->selection().isRange()
            || score->selection().elements().size() != 1 || score->selection().elements().front() != item)) return nullptr;
    return item && item->selectable() && item->visible() ? item : nullptr;
}

Measure* pointerSelectionMeasure(Score& score, const muse::PointF& point, staff_idx_t& staff)
{
    auto* measure = score.pos2measure(point, &staff, nullptr, nullptr, nullptr);
    if (!measure || staff >= score.nstaves() || !measure->visible(staff)) return nullptr;
    const auto* system = measure->system();
    const auto* systemStaff = system ? system->staff(staff) : nullptr;
    if (!systemStaff) return nullptr;
    const auto rect = systemStaff->bbox().translated(system->canvasPos());
    const auto horizontal = measure->canvasBoundingRect();
    const auto margin = measure->spatium();
    return point.x() >= horizontal.left() && point.x() <= horizontal.right()
           && point.y() >= rect.top() - margin && point.y() <= rect.bottom() + margin ? measure : nullptr;
}

bool isMeasureSurface(const EngravingItem* hit)
{
    return !hit || hit->isMeasure() || (hit->isRest() && toChordRest(hit)->isFullMeasureRest());
}
}

QString GestureHost::selectionHitType(qreal x, qreal y)
{
    if ((m_phase != Phase::Press && m_phase != Phase::Release) || !qIsFinite(x) || !qIsFinite(y)) return {};
    const auto notation = m_notation.lock();
    auto* score = pointerSelectionScore(notation, m_view, true);
    if (!score) return {};
    const auto* hit = pointerSelectionItem(notation, m_view, QPointF(x, y));
    if (!isMeasureSurface(hit)) return QString::fromLatin1(hit->typeName());
    if (notation->interaction()->isGripEditStarted()) return {};
    mu::engraving::staff_idx_t staff = muse::nidx;
    return pointerSelectionMeasure(*score, m_view.toLogical(QPointF(x, y)), staff) ? QStringLiteral("Measure") : QString();
}

bool GestureHost::hitMarkExactly(qreal x, qreal y, const QStringList& types)
{
    if (m_phase != Phase::Press || !qIsFinite(x) || !qIsFinite(y) || !rectangleTypesValid(types)) return false;
    const auto notation = m_notation.lock();
    const QPointF position(x, y);
    const auto* hit = pointerSelectionItem(notation, m_view, position);
    // The usual hit list may fall back to nearby elements. The guard must
    // use the actual top item's shape, not its snap radius or bounding box.
    return matchesRectangleType(hit, types)
           && hit->hitShape().contains(m_view.toLogical(position) - hit->canvasPos());
}

bool GestureHost::selectHitElement(qreal x, qreal y, const QString& expectedType)
{
    if (m_phase != Phase::Release || expectedType.isEmpty()) return false;
    const auto notation = m_notation.lock();
    auto* hit = pointerSelectionItem(notation, m_view, QPointF(x, y));
    if (isMeasureSurface(hit) || expectedType != QLatin1StringView(hit->typeName())) return false;
    const auto interaction = notation->interaction();
    const auto selection = interaction->selection();
    if (selection->isSingle() && selection->element() == hit) return true;
    return interaction->select({hit}, mu::engraving::SelectType::REPLACE, 0).success();
}

bool GestureHost::selectMeasureAt(qreal x, qreal y, bool allStaves)
{
    if (m_phase != Phase::Release || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    auto* score = pointerSelectionScore(notation, m_view);
    if (!score || !isMeasureSurface(pointerSelectionItem(notation, m_view, QPointF(x, y)))) return false;
    mu::engraving::staff_idx_t staff = muse::nidx;
    auto* measure = pointerSelectionMeasure(*score, m_view.toLogical(QPointF(x, y)), staff);
    if (!measure) return false;
    const auto interaction = notation->interaction();
    if (!interaction->select({measure}, mu::engraving::SelectType::SINGLE, allStaves ? 0 : staff).success()) return false;
    const bool selected = !allStaves || score->nstaves() == 1
                       || interaction->select({measure}, mu::engraving::SelectType::RANGE, score->nstaves() - 1).success();
    static const bool measureQa = qEnvironmentVariableIsSet("REPRISE_RANGE_QA")
                                   || QCoreApplication::arguments().contains(QStringLiteral("--debug"));
    if (measureQa) {
        LOGI() << "Range QA: surface selected; result=" << selected << "; start staff=" << score->selection().staffStart()
               << "; end staff exclusive=" << score->selection().staffEnd() << "; score staff count=" << score->nstaves();
    }
    return selected;
}

bool GestureHost::rememberMeasureSurfaceSelectionAt(qreal x, qreal y)
{
    if (m_phase != Phase::Press || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    auto* score = pointerSelectionScore(notation, m_view);
    const QPointF position(x, y);
    const auto point = m_view.toLogical(position);
    mu::engraving::staff_idx_t staff = muse::nidx;
    const auto* measure = score && isMeasureSurface(pointerSelectionItem(notation, m_view, position))
                          ? pointerSelectionMeasure(*score, point, staff) : nullptr;
    if (!measure) {
        m_rememberedMeasureSurface.reset();
        return false;
    }
    const auto revision = score->undoStack()->editRevision();
    if (m_carriedMeasureSurface && m_rememberedMeasureSurface->notation.lock() == notation
        && m_rememberedMeasureSurface->measure == measure->tick()
        && m_rememberedMeasureSurface->staff == staff) return true;
    m_rememberedMeasureSurface = RememberedMeasureSurface{notation, measure->tick(), staff, revision, std::nullopt};
    const auto selection = notation->interaction()->selection();
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    if (!range || staff < range->startStaffIndex() || staff >= range->endStaffIndex()
        || range->endStaffIndex() > score->nstaves() || !range->containsPoint(point)) return true;

    const auto extent = range->measureBaseRange();
    if (!extent.startMeasureBase || !extent.startMeasureBase->isMeasure()
        || !extent.endMeasureBase || !extent.endMeasureBase->isMeasure()) return true;
    const auto* first = mu::engraving::toMeasure(extent.startMeasureBase);
    const auto* last = mu::engraving::toMeasure(extent.endMeasureBase);
    if (measure->tick() < first->tick() || measure->tick() > last->tick()) return true;
    m_rememberedMeasureSurface->extent = RememberedMeasureInterval{notation, first->tick(), last->tick(),
                                                                   range->startStaffIndex(), range->endStaffIndex(), revision};
    m_rememberedMeasureSurface->partial = range->startTick() != first->tick() || range->endTick() != last->endTick();
    return true;
}

bool GestureHost::selectMeasureSurfaceAt(qreal pressX, qreal pressY, qreal x, qreal y,
                                         bool roundPartialRange, bool stackWholeMeasure)
{
    static const bool surfaceQa = qEnvironmentVariableIsSet("REPRISE_RANGE_QA")
                                   || QCoreApplication::arguments().contains(QStringLiteral("--debug"));
    const auto saved = std::exchange(m_rememberedMeasureSurface, std::nullopt);
    m_carriedMeasureSurface = false;
    if (surfaceQa) LOGI() << "Range QA: surface callback; snapshot=" << bool(saved) << "; phase=" << int(m_phase);
    if (m_phase != Phase::Release || !qIsFinite(pressX) || !qIsFinite(pressY) || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    auto* score = pointerSelectionScore(notation, m_view);
    const QPointF press(pressX, pressY), release(x, y);
    if (!score || !isMeasureSurface(pointerSelectionItem(notation, m_view, press))
        || !isMeasureSurface(pointerSelectionItem(notation, m_view, release))) return false;
    mu::engraving::staff_idx_t pressStaff = muse::nidx, releaseStaff = muse::nidx;
    auto* measure = pointerSelectionMeasure(*score, m_view.toLogical(press), pressStaff);
    if (!measure || measure != pointerSelectionMeasure(*score, m_view.toLogical(release), releaseStaff)
        || pressStaff != releaseStaff) return false;
    if (saved && (saved->notation.lock() != notation || saved->revision != score->undoStack()->editRevision())) {
        if (surfaceQa) LOGI() << "Range QA: surface rejected because the saved target or edit revision changed";
        return false;
    }
    const auto* extent = saved && saved->extent && saved->staff == releaseStaff && saved->measure == measure->tick()
                         ? &*saved->extent : nullptr;
    if (surfaceQa) {
        LOGI() << "Range QA: surface release; snapshot=" << bool(saved) << "; extent=" << bool(extent)
               << "; partial=" << (saved && saved->partial) << "; stack requested=" << stackWholeMeasure;
    }
    if (!extent) return selectMeasureAt(x, y, stackWholeMeasure);
    if (!saved->partial && extent->first == extent->last) return selectMeasureAt(x, y, stackWholeMeasure);
    if (!saved->partial || !roundPartialRange) return selectMeasureAt(x, y, false);

    auto* first = score->tick2measure(extent->first);
    auto* last = score->tick2measure(extent->last);
    if (!first || !last || first->tick() != extent->first || last->tick() != extent->last
        || first->coveringMMRestOrThis() != first || last->coveringMMRestOrThis() != last
        || !first->first(mu::engraving::SegmentType::ChordRest) || !last->last()) return false;
    const auto interaction = notation->interaction();
    using mu::engraving::SelectType;
    if (!interaction->select({first}, SelectType::SINGLE, extent->firstStaff).success()) return false;
    return (first == last && extent->firstStaff + 1 == extent->endStaff)
           || interaction->select({last}, SelectType::RANGE, extent->endStaff - 1).success();
}

bool GestureHost::startNoteInputAtNotehead(qreal x, qreal y)
{
    if (m_phase != Phase::Release) return false;
    const auto notation = m_notation.lock();
    auto* hit = pointerSelectionItem(notation, m_view, QPointF(x, y));
    if (!hit || !hit->isNote() || !hit->part() || hit->part()->isSharedPart()) return false;
    const auto interaction = notation->interaction();
    const auto input = interaction->noteInput();
    if (!input || input->isNoteInputMode()
        || !interaction->select({hit}, mu::engraving::SelectType::SINGLE, 0).success()) return false;
    input->startNoteInput(mu::notation::NoteInputMethod::BY_NOTE_NAME, true);
    return input->isNoteInputMode();
}

bool GestureHost::rememberScoreRangeAt(qreal x, qreal y)
{
    if ((m_phase != Phase::Press && m_phase != Phase::Release) || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    auto* score = liveSelectionScore(notation, m_view);
    if (!score) return false;
    const auto selection = notation->interaction()->selection();
    const auto range = selection && selection->isRange() ? selection->range() : nullptr;
    if (!range) {
        if (!hasRememberedScoreRange() || !m_rememberedRange->projection) {
            m_rememberedRange.reset();
            return false;
        }
        const auto anchor = m_anchors.hitOnset(QPointF(x, y));
        const auto& saved = *m_rememberedRange;
        if (anchor && anchor->staff() >= saved.firstStaff && anchor->staff() < saved.endStaff
            && anchor->tick() >= saved.start.tick && (!saved.end || anchor->tick() < saved.end->tick)) return true;
        m_rememberedRange.reset();
        return false;
    }
    m_rememberedRange.reset();
    if (range->rangeStartBox() || range->rangeEndBox() || !range->rangeStartSegment()
        || range->startStaffIndex() >= range->endStaffIndex() || range->endStaffIndex() > score->nstaves()) return false;
    if (!range->containsPoint(m_view.toLogical(QPointF(x, y)))) {
        const auto anchor = m_anchors.hitOnset(QPointF(x, y));
        if (!anchor || anchor->staff() < range->startStaffIndex() || anchor->staff() >= range->endStaffIndex()
            || anchor->tick() < range->startTick() || anchor->tick() >= range->endTick()) return false;
    }
    const auto* start = range->rangeStartSegment();
    const auto* end = range->rangeEndSegment();
    if (start->measure()->isMMRest() || (end && end->measure()->isMMRest())) return false;
    m_rememberedRange = RememberedScoreRange{notation, {start->measure()->tick(), start->tick(), start->segmentType()},
        end ? std::optional(ScoreSegmentAddress{end->measure()->tick(), end->tick(), end->segmentType()}) : std::nullopt,
        range->startStaffIndex(), range->endStaffIndex(), score->undoStack()->editRevision()};
    return true;
}

bool GestureHost::hasRememberedScoreRange() const
{
    const auto notation = m_notation.lock();
    const auto* score = liveSelectionScore(notation, m_view);
    return score && m_rememberedRange && m_rememberedRange->notation.lock() == notation
        && score->undoStack()->editRevision() == m_rememberedRange->revision
        && (m_immediateRangeContinuation || !m_rememberedRange->projection || (!score->selection().isRange()
            && score->selection().elements() == *m_rememberedRange->projection));
}

bool GestureHost::restoreRememberedScoreRange()
{
    if (m_phase != Phase::Release || !hasRememberedScoreRange()) return false;
    const auto saved = std::exchange(m_rememberedRange, std::nullopt);
    const auto notation = m_notation.lock();
    auto* score = liveSelectionScore(notation, m_view);
    if (!score || !saved || saved->endStaff > score->nstaves()) return false;
    // A selected bar may end on its own right barline, which shares its
    // timestamp with the following bar's opening elements. Resolve by the
    // original owning measure, not by the endpoint tick alone.
    const auto matches = [](const mu::engraving::Segment* s, const ScoreSegmentAddress& address) {
        return s && s->measure() && !s->measure()->isMMRest() && s->measure()->tick() == address.barTick
            && s->tick() == address.tick && s->segmentType() == address.type;
    };
    auto& selection = score->selection();
    if (selection.isRange() && selection.staffStart() == saved->firstStaff && selection.staffEnd() == saved->endStaff
        && matches(selection.startSegment(), saved->start)
        && (saved->end ? matches(selection.endSegment(), *saved->end) : !selection.endSegment())) return true;
    const auto resolve = [score, &matches](const ScoreSegmentAddress& address) -> mu::engraving::Segment* {
        auto* measure = score->tick2measure(address.barTick);
        if (!measure || measure->tick() != address.barTick || measure->isMMRest()) return nullptr;
        for (auto* s = measure->first(); s; s = s->next()) {
            if (matches(s, address)) return s;
        }
        return nullptr;
    };
    auto* start = resolve(saved->start);
    auto* end = saved->end ? resolve(*saved->end) : nullptr;
    if (!start || (saved->end && !end)) return false;
    if (!selection.isRange() || selection.startSegment() != start || selection.endSegment() != end
        || selection.staffStart() != saved->firstStaff || selection.staffEnd() != saved->endStaff) {
        selection.deselectAll();
        selection.setRange(start, end, saved->firstStaff, saved->endStaff);
        selection.updateSelectedElements();
        score->setUpdateAll();
        score->update();
        score->setSelectionChanged(false);
        notation->interaction()->selectionChanged().notify();
        m_view.scheduleRedraw();
    }
    return true;
}

bool GestureHost::beginElementRectangle(qreal x, qreal y, const QStringList& types)
{
    if (m_phase != Phase::Press || !qIsFinite(x) || !qIsFinite(y) || !rectangleTypesValid(types)) return false;
    const auto notation = m_notation.lock();
    if (!liveSelectionScore(notation, m_view) || m_view.currentScaling() <= 0) return false;
    const auto pos = m_view.toLogical(QPointF(x, y));
    // A blank-area drag belongs to the tool; an existing score item or handle
    // remains available for the native click and the plug-in double click.
    const auto* item = notation->interaction()->hitElement(pos, float(3 / m_view.currentScaling()));
    if (item && !item->isMeasure() && !item->isStaffLines()) return false;
    if (!notation->interaction()->hitStaff(pos)) return false;
    m_rectangleStart = pos;
    m_rectangleEnd.reset();
    m_rectangleTypes = types;
    m_phase = Phase::Move;
    return true;
}

bool GestureHost::beginMarkMarquee(qreal x, qreal y, const QStringList& types, bool additiveClick)
{
    if (m_phase != Phase::Press || !qIsFinite(x) || !qIsFinite(y) || !rectangleTypesValid(types)) return false;
    const auto notation = m_notation.lock();
    const auto* score = liveSelectionScore(notation, m_view);
    if (!score || m_view.currentScaling() <= 0) return false;
    const auto pos = m_view.toLogical(QPointF(x, y));
    const auto& pages = score->pages();
    if (std::none_of(pages.begin(), pages.end(), [&](const auto* page) {
        return page && page->ldata()->bbox().contains(pos - page->pos());
    })) return false;
    // Let the view's standard drag edit an already selected movable mark.
    const auto* hit = notation->interaction()->hitElement(pos, float(3 / m_view.currentScaling()));
    if (!additiveClick && matchesRectangleType(hit, types) && hit->selected() && hit->isMovable()) return false;
    m_rectangleStart = pos;
    m_rectangleEnd.reset();
    m_rectangleTypes = m_outlineTypes = types;
    m_phase = Phase::Move;
    m_view.scheduleRedraw();
    return true;
}

mu::notation::SelectedItemOverlayFilter GestureHost::selectedItemOverlayFilter() const
{
    if (m_outlineTypes.isEmpty()) return {};
    return [types = m_outlineTypes](const EngravingItem& item) { return matchesRectangleType(&item, types); };
}

QString GestureHost::selectMarkMarquee(qreal x, qreal y, bool allowEntries, bool preferEntries, bool firstEntryPerStaff)
{
    if (m_phase != Phase::Release || !m_rectangleStart || !rectangleTypesValid(m_rectangleTypes)
        || !qIsFinite(x) || !qIsFinite(y)) return {};
    const auto notation = m_notation.lock();
    const auto* score = liveSelectionScore(notation, m_view);
    if (!score) return {};
    const auto canvas = muse::RectF(*m_rectangleStart, m_view.toLogical(QPointF(x, y))).normalized();
    std::vector<EngravingItem*> marks;
    std::vector<EngravingItem*> entries;
    std::unordered_set<EngravingItem*> seenMarks;
    std::unordered_set<EngravingItem*> seenEntries;
    std::unordered_map<mu::engraving::staff_idx_t, std::size_t> firstEntryIndices;
    for (auto* page : score->pages()) {
        const auto local = canvas.translated(-page->pos());
        if (!local.intersects(page->ldata()->bbox())) continue;
        for (auto* item : page->items(local)) {
            if (!item || item->score() != score || !item->visible() || !item->selectable() || item->generated()) continue;
            const auto hit = classifyMarkMarqueeHit(local, matchesRectangleKind(item, m_rectangleTypes),
                                                    allowEntries && (item->isNote() || (item->isRest() && !item->isMMRest())),
                                                    [item]() { return item->pageBoundingRect(); });
            if (hit == MarkMarqueeHit::None) continue;
            const bool mark = hit == MarkMarqueeHit::Mark;
            if (!mark && firstEntryPerStaff) {
                // A chooser that targets staves needs the earliest eligible
                // onset per staff, regardless of spatial index iteration order.
                const auto staff = item->staffIdx();
                if (staff >= score->nstaves()) continue;
                const auto [it, inserted] = firstEntryIndices.try_emplace(staff, entries.size());
                if (inserted) {
                    if (entries.size() == 512) return {};
                    entries.push_back(item);
                } else {
                    auto*& first = entries[it->second];
                    if (item->tick() < first->tick() || (item->tick() == first->tick() && item->track() < first->track())) {
                        first = item;
                    }
                }
                continue;
            }
            auto& target = mark ? marks : entries;
            if ((mark ? seenMarks : seenEntries).insert(item).second) {
                if (target.size() == 512) return {};
                target.push_back(item);
            }
        }
    }
    const bool chooseEntries = !entries.empty() && (preferEntries || marks.empty());
    const auto& selected = chooseEntries ? entries : marks;
    const auto interaction = notation->interaction();
    if (selected.empty()) {
        interaction->clearSelection();
        return {};
    }
    if (!interaction->select(selected, mu::engraving::SelectType::REPLACE, 0).success()) return {};
    m_marqueeSelectionSucceeded = chooseEntries;
    m_view.scheduleRedraw();
    return chooseEntries ? QStringLiteral("entries") : QStringLiteral("marks");
}

bool GestureHost::previewElementRectangle(qreal x, qreal y)
{
    if (m_phase != Phase::Move || !m_rectangleStart || !qIsFinite(x) || !qIsFinite(y)) return false;
    m_rectangleEnd = m_view.toLogical(QPointF(x, y));
    if (!m_preview) m_preview = std::make_unique<SpanPreview>(m_view);
    m_preview->showRectangle(*m_rectangleStart, *m_rectangleEnd);
    return true;
}

bool GestureHost::selectRectangleElements(const muse::PointF& end)
{
    if (!m_rectangleStart || !rectangleTypesValid(m_rectangleTypes)) return false;
    const auto notation = m_notation.lock();
    auto* score = liveSelectionScore(notation, m_view);
    if (!score) return false;
    const auto canvas = muse::RectF(*m_rectangleStart, end).normalized();
    std::vector<EngravingItem*> marks;
    std::unordered_set<EngravingItem*> seen;
    for (auto* page : score->pages()) {
        const auto local = canvas.translated(-page->pos());
        if (!local.intersects(page->ldata()->bbox())) continue;
        for (auto* item : page->items(local)) {
            if (item && item->score() == score && matchesRectangleType(item, m_rectangleTypes)
                && local.contains(item->pageBoundingRect())
                && seen.insert(item).second) {
                if (marks.size() == 4096) return false;
                marks.push_back(item);
            }
        }
    }
    const auto interaction = notation->interaction();
    if (marks.empty()) {
        interaction->clearSelection();
        return true;
    }
    return interaction->select(marks, mu::engraving::SelectType::REPLACE, 0).success();
}

bool GestureHost::selectElementRectangle(qreal x, qreal y)
{
    return m_phase == Phase::Release && qIsFinite(x) && qIsFinite(y)
        && selectRectangleElements(m_view.toLogical(QPointF(x, y)));
}

namespace {
bool projectMarkSelection(const mu::notation::INotationPtr& notation, const QStringList& types)
{
    const auto interaction = notation->interaction();
    const auto selection = interaction->selection();
    const auto* score = notation->elements()->msScore();
    if (!selection || !score) return false;
    std::vector<EngravingItem*> marks;
    const auto range = selection->isRange() ? selection->range() : nullptr;
    for (auto* item : selection->elements()) {
        if (!item || item->score() != score || !matchesRectangleType(item, types)) continue;
        if (range && item->isSpannerSegment()) {
            using namespace mu::engraving;
            const auto* span = toSpannerSegment(item)->spanner();
            if (!span || span->tick() < range->startTick() || span->tick2() > range->endTick()
                || span->staffIdx() < range->startStaffIndex() || span->staffIdx() >= range->endStaffIndex()
                || track2staff(span->effectiveTrack2()) < range->startStaffIndex()
                || track2staff(span->effectiveTrack2()) >= range->endStaffIndex()) continue;
        }
        if (marks.size() == 4096) return false;
        marks.push_back(item);
    }
    if (marks.empty()) {
        interaction->clearSelection();
        return true;
    }
    return interaction->select(marks, mu::engraving::SelectType::REPLACE, 0).success();
}
}

bool GestureHost::selectMarkMarqueeClick(qreal x, qreal y, bool additive)
{
    if (m_phase != Phase::Release || !rectangleTypesValid(m_rectangleTypes) || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    const auto* score = liveSelectionScore(notation, m_view);
    if (!score) return false;
    const auto interaction = notation->interaction();
    auto* hit = interaction->hitElement(m_view.toLogical(QPointF(x, y)), float(3 / m_view.currentScaling()));
    if (hit && hit->score() != score) return false;
    const bool isMark = matchesRectangleType(hit, m_rectangleTypes);
    if (additive) {
        // Modified clicks add a tool-owned mark, never a note or rest.
        // On an empty/nonmatching hit preserve the current selection.
        if (!isMark) return true;
        const auto selection = interaction->selection();
        std::vector<EngravingItem*> marks;
        if (selection && !selection->isRange()) {
            for (auto* item : selection->elements()) {
                if (item && item->score() == score && matchesRectangleType(item, m_rectangleTypes) && item != hit) {
                    if (marks.size() == 4095) return true;
                    marks.push_back(item);
                }
            }
        }
        marks.push_back(hit);
        return interaction->select(marks, mu::engraving::SelectType::REPLACE, hit->staffIdx()).success();
    }
    if (isMark || (hit && (hit->isNote() || (hit->isRest() && !hit->isMMRest())))) {
        const auto selection = interaction->selection();
        if (selection && !selection->isRange() && selection->elements().size() == 1
            && selection->elements().front() == hit) return true;
        // A click is either a selectable mark or an individual entry. The
        // subsequent Qt double-click decides whether to open the editor.
        return interaction->select({hit}, mu::engraving::SelectType::REPLACE, hit->staffIdx()).success();
    }
    return selectFilteredMeasureAt(x, y, m_rectangleTypes);
}

namespace {
bool hasMatchingAttachedMark(const ChordRest& entry, const QStringList& types)
{
    const auto hasMark = [&types](const auto& range) {
        return std::any_of(range.begin(), range.end(), [&types](const auto* mark) {
            return matchesRectangleType(mark, types);
        });
    };
    if (hasMark(entry.el())) return true;
    if (!entry.isChord()) return false;
    const auto* chord = toChord(&entry);
    return hasMark(chord->articulations()) || std::any_of(chord->notes().begin(), chord->notes().end(),
                                                       [&](const auto* note) { return hasMark(note->el()); });
}

}

bool GestureHost::selectUnmarkedRhythmAt(qreal x, qreal y, qreal radius)
{
    if (m_phase != Phase::Release || !rectangleTypesValid(m_rectangleTypes) || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    if (!liveSelectionScore(notation, m_view)) return false;
    const auto interaction = notation->interaction();
    auto* hit = interaction->hitElement(m_view.toLogical(QPointF(x, y)), float(3 / m_view.currentScaling()));
    if (matchesRectangleType(hit, m_rectangleTypes)) return false;
    const auto anchor = m_anchors.hitRhythm(QPointF(x, y), radius, true);
    auto* entry = anchor ? m_anchors.resolveRhythm(*anchor) : nullptr;
    if (!entry || !entry->visible() || entry->generated()) return false;
    if (hasMatchingAttachedMark(*entry, m_rectangleTypes)) return false;
    EngravingItem* target = entry;
    if (entry->isChord()) {
        target = hit && hit->isNote() && mu::engraving::toNote(hit)->chord() == entry
                 ? hit : mu::engraving::toChord(entry)->upNote();
    }
    if (!target) return false;
    m_marqueeSelectionSucceeded = interaction->select({target}, mu::engraving::SelectType::REPLACE, entry->staffIdx()).success();
    return m_marqueeSelectionSucceeded;
}

bool GestureHost::applyMarqueeMark(const QString& kind, const QString& code, bool oncePerStaff)
{
    if (m_phase != Phase::Release || !std::exchange(m_marqueeSelectionSucceeded, false)) return false;
    const auto mark = AnchoredMark::parse(kind, code);
    const auto notation = m_notation.lock();
    if (!mark || !liveSelectionScore(notation, m_view)) return false;
    return applyMarqueeAnchoredMark(notation, *mark, oncePerStaff);
}

bool GestureHost::projectRememberedScoreRange(const QStringList& types)
{
    if (m_phase != Phase::Release || !rectangleTypesValid(types) || !hasRememberedScoreRange()) return false;
    const auto notation = m_notation.lock();
    auto* score = liveSelectionScore(notation, m_view);
    if (!score) return false;
    if (m_rememberedRange->projection) return true;
    if (!score->selection().isRange() || !projectMarkSelection(notation, types) || score->selection().isRange()) return false;
    // Keep an exact musical target for a later double-click even though only
    // the actual markings are selected and drawn, including an empty match.
    if (!m_rememberedRange) return false;
    m_rememberedRange->projection = score->selection().elements();
    return true;
}

bool GestureHost::selectFilteredMeasureAt(qreal x, qreal y, const QStringList& types)
{
    if (m_phase != Phase::Release || !rectangleTypesValid(types) || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto notation = m_notation.lock();
    auto* score = liveSelectionScore(notation, m_view);
    if (!score) return false;
    const auto anchor = m_anchors.hitStaffMeasureRhythm(QPointF(x, y));
    auto* rhythm = anchor ? m_anchors.resolveRhythm(*anchor) : nullptr;
    auto* measure = rhythm ? rhythm->findMeasure() : nullptr;
    if (!measure || measure->isMMRest() || rhythm->staffIdx() >= score->nstaves()) return false;
    if (!notation->interaction()->select({measure}, mu::engraving::SelectType::SINGLE, rhythm->staffIdx()).success()) return false;
    return rememberScoreRangeAt(x, y) && projectRememberedScoreRange(types);
}

void GestureHost::deleteFilteredSelection(const QStringList& types)
{
    if (!m_deleteKeyCommit || !rectangleTypesValid(types)) return;
    const auto project = m_project.lock();
    const auto notation = project ? project->currentNotation() : nullptr;
    if (!liveSelectionScore(notation, m_view)) return;
    if (m_rectangleEnd) {
        if (m_rectangleTypes != types || m_notation.lock() != notation || !selectRectangleElements(*m_rectangleEnd)) return;
        m_rectangleEnd.reset();
        m_rectangleStart.reset();
        clearPreview();
    }
    const auto interaction = notation->interaction();
    const auto selection = interaction->selection();
    if (!selection || !projectMarkSelection(notation, types) || selection->isRange()) return;
    const auto items = selection->elements();
    if (items.empty() || !std::all_of(items.begin(), items.end(), [&](const auto* item) {
        return matchesRectangleType(item, types);
    })) return;
    interaction->deleteSelection();
    interaction->clearSelection();
}

bool GestureHost::hasSelectedRepeatEnding() const
{
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto* item = selection && !selection->isRange() ? selection->element() : nullptr;
    return item && (item->isVoltaSegment() || item->isVolta())
           && !m_view.isNoteEnterMode() && !interaction->isTextEditingStarted() && !interaction->isDragStarted();
}

bool GestureHost::hasLiveRangeSelection() const
{
    const auto notation = m_notation.lock();
    const auto score = liveSelectionScore(notation, m_view);
    return score && score->selection().isRange();
}

bool GestureHost::selectCapturedRhythm()
{
    if (m_phase != Phase::Release || !m_start || m_view.isNoteEnterMode()) return false;
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    auto* rhythm = m_anchors.resolveRhythm(*m_start);
    if (!interaction || !rhythm || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    using namespace mu::engraving;
    auto* item = rhythm->isChord() ? static_cast<EngravingItem*>(toChord(rhythm)->upNote()) : rhythm;
    if (!item) return false;
    return interaction->select({item}, SelectType::REPLACE, rhythm->staffIdx()).success();
}

QObject* GestureHost::capturedMeasureEdits(bool useRememberedInterval)
{
    if (m_phase != Phase::Release || !m_start || m_measureEditsIssued) return nullptr;
    auto project = m_project.lock();
    const auto target = m_notation.lock();
    if (!project || !target || target != project->currentNotation()) return nullptr;
    m_measureEditsIssued = true;
    if (!(useRememberedInterval ? selectRememberedMeasureInterval() : selectCapturedRhythm())
        || m_phase != Phase::Release || target != project->currentNotation()) return nullptr;
    m_measureEdits = std::make_unique<StaffNotationEdits>(project, StaffSelectionScope::MeasureInterval);
    if (!m_measureEdits->available()) {
        m_measureEdits.reset();
        return nullptr;
    }
    QJSEngine::setObjectOwnership(m_measureEdits.get(), QJSEngine::CppOwnership);
    return m_measureEdits.get();
}

bool GestureHost::captureStart(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests)
{
    if (m_phase != Phase::Press) {
        return false;
    }
    m_start = m_anchors.hitRhythm(QPointF(x, y), radiusInViewPixels, includeRests);
    m_phase = Phase::Move;
    return m_start.has_value();
}

QVariantMap GestureHost::sampleTarget(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests)
{
    m_target.reset();
    m_crossSystem = false;
    if ((m_phase != Phase::Move && m_phase != Phase::Release) || !m_start) {
        return {};
    }
    const auto end = m_anchors.hitRhythm(QPointF(x, y), radiusInViewPixels, includeRests);
    const auto relation = end ? m_anchors.relation(*m_start, *end) : std::nullopt;
    if (!relation) {
        return {};
    }
    m_target = end;
    m_crossSystem = !relation->sameSystem;
    return { { "later", relation->later }, { "sameTrack", relation->sameTrack },
             { "sameStaff", relation->sameStaff }, { "sameSystem", relation->sameSystem },
             { "exactNotes", m_start->hasExactNote() && m_target->hasExactNote() } };
}

bool GestureHost::showSpanPreview(const QString& kind, qreal x, qreal y, bool useSampledTarget)
{
    const auto type = spanKind(kind);
    if (!type || m_phase != Phase::Move || !m_start || !m_anchors.isValid(*m_start) || !qIsFinite(x) || !qIsFinite(y)
        || (useSampledTarget && (!m_target || !m_anchors.isValid(*m_target)))) {
        clearPreview();
        return false;
    }
    if (!m_preview) {
        m_preview = std::make_unique<SpanPreview>(m_view);
    }
    m_preview->showSpan(*type, m_start->position(), useSampledTarget ? m_target->position() : m_view.toLogical(QPointF(x, y)),
                        useSampledTarget && m_crossSystem);
    return true;
}
void GestureHost::clearPreview()
{
    if (m_preview) {
        m_preview->setVisible(false);
    }
}

QVariantMap GestureHost::sampleOnset(qreal x, qreal y)
{
    m_sampledOnset.reset();
    const auto notation = m_notation.lock();
    if ((m_phase != Phase::Press && m_phase != Phase::Move) || !notation || !notation->isMaster()
        || (m_phase == Phase::Move && !m_onsetOrigin)) {
        return {};
    }
    const auto context = notation->iocContext();
    const auto controller = context
                            ? muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    if (!controller || !controller->isPlaybackInited() || controller->isPlaying()) {
        return {};
    }
    m_sampledOnset = m_anchors.hitOnset(QPointF(x, y));
    if (!m_sampledOnset) {
        return {};
    }
    if (!m_onsetOrigin) {
        m_onsetOrigin = m_sampledOnset;
        m_phase = Phase::Move;
    }
    return { { "onset", QString::number(m_sampledOnset->tick().ticks()) },
             { "staff", QString::number(qulonglong(m_sampledOnset->staff())) },
             { "sameStaff", m_sampledOnset->staff() == m_onsetOrigin->staff() } };
}

bool GestureHost::auditionSampledOnset(bool selectedStaffOnly, int milliseconds)
{
    const auto sample = std::exchange(m_sampledOnset, std::nullopt);
    const auto notation = m_notation.lock();
    if (m_phase != Phase::Move || !sample || !m_onsetOrigin || !notation || !notation->isMaster()
        || (selectedStaffOnly && sample->staff() != m_onsetOrigin->staff())) {
        return false;
    }
    const auto* segment = m_anchors.resolveOnset(*sample);
    const auto master = notation->masterNotation();
    const auto playback = master ? master->playback() : nullptr;
    const auto context = notation->iocContext();
    const auto controller = context
                            ? muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    const auto staff = selectedStaffOnly ? std::optional<mu::engraving::staff_idx_t>(sample->staff()) : std::nullopt;
    const auto audio = context ? muse::modularity::ioc(context)->resolve<muse::audio::IPlayback>("reprise_bridge") : nullptr;
    return segment && playback && controller && auditionOnset(*segment, staff, milliseconds, *controller, *playback, audio);
}

bool GestureHost::holdSampledOnset(bool selectedStaffOnly)
{
    const auto sample = std::exchange(m_sampledOnset, std::nullopt);
    const auto notation = m_notation.lock();
    if (m_phase != Phase::Move || !sample || !m_onsetOrigin || !notation || !notation->isMaster()
        || (selectedStaffOnly && sample->staff() != m_onsetOrigin->staff())) {
        stopHeldAudition();
        return false;
    }
    const auto* segment = m_anchors.resolveOnset(*sample);
    const auto master = notation->masterNotation();
    const auto playback = master ? master->playback() : nullptr;
    const auto context = notation->iocContext();
    const auto controller = context
                            ? muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    const auto staff = selectedStaffOnly ? std::optional<mu::engraving::staff_idx_t>(sample->staff()) : std::nullopt;
    if (!segment || !playback || !controller) {
        stopHeldAudition();
        return false;
    }
    const auto audio = context ? muse::modularity::ioc(context)->resolve<muse::audio::IPlayback>("reprise_bridge") : nullptr;
    return m_heldAudition.change(*segment, staff, *controller, *playback, audio);
}

bool GestureHost::playFromSampledOnset(bool selectedStaffOnly)
{
    const auto sample = std::exchange(m_sampledOnset, std::nullopt);
    const auto notation = m_notation.lock();
    if (m_phase != Phase::Release || !sample || !notation || !notation->isMaster()) return false;
    const auto* segment = m_anchors.resolveOnset(*sample);
    const auto context = notation->iocContext();
    const auto controller = context
                            ? muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    if (!segment || !controller || !controller->isPlaybackInited() || !controller->isPlayAllowed()
        || controller->isPlaying()) return false;
    const auto* score = segment->score();
    const mu::engraving::EngravingItem* start = nullptr;
    for (mu::engraving::track_idx_t track = 0; score && track < score->nstaves() * mu::engraving::VOICES; ++track) {
        const auto* item = segment->element(track);
        if (item && item->isChordRest() && !item->isMMRest()) { start = item; break; }
    }
    if (!start) return false;
    if (selectedStaffOnly) return controller->playFromStaff(start, sample->staff());
    const auto playback = notation->masterNotation() ? notation->masterNotation()->playback() : nullptr;
    if (!playback || controller->isLoopEnabled() || !playback->playPositionTickByElement(start).ret) return false;
    controller->seekElement(start);
    return bool(controller->play(false));
}

bool GestureHost::enterNoteInputAtCapturedPosition(bool byDuration)
{
    const auto anchor = std::exchange(m_start, std::nullopt);
    const auto notation = m_notation.lock();
    if (m_phase != Phase::Release || !anchor || !notation || !notation->isMaster()) return false;
    auto* entry = m_anchors.resolveRhythm(*anchor);
    const auto interaction = notation->interaction();
    const auto input = interaction ? interaction->noteInput() : nullptr;
    if (!input || !entry || !entry->staff() || entry->voice() != 0
        || entry->staff()->staffType(entry->tick())->group() != mu::engraving::StaffGroup::STANDARD) return false;
    const auto staff = entry->staff();
    if (staff->staffList().size() != 1 || staff->timeStretch(entry->tick()) != mu::engraving::Fraction(1, 1)
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    auto* focus = entry->isChord() ? static_cast<mu::engraving::EngravingItem*>(mu::engraving::toChord(entry)->upNote()) : entry;
    if (!focus || !focus->part() || focus->part()->isSharedPart()) return false;
    const auto method = byDuration ? mu::notation::NoteInputMethod::BY_DURATION : mu::notation::NoteInputMethod::BY_NOTE_NAME;
    if (input->isNoteInputMode() && !input->usingNoteInputMethod(method)) return false;
    if (!interaction->select({focus}, mu::engraving::SelectType::SINGLE, 0)) return false;
    if (input->isNoteInputMode()) {
        auto& cursor = notation->elements()->msScore()->inputState();
        if (cursor.segment() != entry->segment() || cursor.track() != entry->track()) return false;
        cursor.setBeyondScore(false);
        input->stateChanged().notify();
        return true; // Relocate the confirmed cursor without entering a note.
    }
    input->startNoteInput(method, true);
    if (!input->isNoteInputMode() || !input->usingNoteInputMethod(method)) {
        if (input->isNoteInputMode()) input->endNoteInput();
        return false;
    }
    return true;
}

QVariant GestureHost::displayedStepAt(qreal viewY) const
{
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto input = interaction ? interaction->noteInput() : nullptr;
    if (m_phase != Phase::Release || !input || !qIsFinite(viewY)) return {};
    const auto geometry = mu::notation::NoteInputCursor::overlayGeometry(*input);
    if (!geometry) return {};
    const double y = m_view.toLogical(QPointF(0, viewY)).y();
    const double step = (geometry->referencePitchY - y) / geometry->diatonicStepHeight;
    if (!qIsFinite(step) || step < -35 || step > 39) return {};
    m_view.scheduleRedraw();
    return qRound(step);
}

bool GestureHost::beginVerticalNoteDrag(qreal x, qreal y)
{
    if (m_phase != Phase::Press || m_verticalNoteDrag || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto anchor = m_anchors.hitExactNotehead(QPointF(x, y));
    auto* note = anchor ? m_anchors.capturedNote(*anchor) : nullptr;
    const auto pos = m_view.toLogical(QPointF(x, y));
    if (!note || !note->canvasBoundingRect().contains(pos) || !note->staffType()
        || note->staffType()->group() != mu::engraving::StaffGroup::STANDARD) return false;
    const qreal step = note->spatium() * note->staffType()->lineDistance().val() * 0.5;
    if (!qIsFinite(step) || step <= 0.0) return false;
    m_verticalNoteDrag = VerticalNoteDrag{*anchor, pos, step, 0};
    return true;
}

bool GestureHost::previewVerticalNoteDrag(qreal x, qreal y)
{
    if ((m_phase != Phase::Press && m_phase != Phase::Move) || !m_verticalNoteDrag
        || !qIsFinite(x) || !qIsFinite(y)) return false;
    auto& drag = *m_verticalNoteDrag;
    const auto* note = m_anchors.capturedNote(drag.anchor);
    if (!note) { cancelVerticalNoteDrag(); return false; }
    const auto pos = m_view.toLogical(QPointF(x, y));
    const qreal offset = (pos.y() - drag.origin.y()) / drag.step;
    if (!qIsFinite(offset) || qAbs(offset) > 128.0) { clearPreview(); return false; }
    const int steps = qRound(offset);
    if (steps == drag.lastPreviewStep) return true;
    drag.lastPreviewStep = steps;
    if (!steps) { clearPreview(); return true; }
    const auto box = note->canvasBoundingRect();
    const muse::PointF delta(0, steps * drag.step);
    if (!m_preview) m_preview = std::make_unique<SpanPreview>(m_view);
    m_preview->showRectangle(box.topLeft() + delta, box.bottomRight() + delta);
    m_phase = Phase::Move;
    return true;
}

bool GestureHost::commitVerticalNoteDrag(qreal x, qreal y, bool applyPreparedDuration)
{
    if (m_phase != Phase::Release || !m_verticalNoteDrag || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto drag = *m_verticalNoteDrag;
    cancelVerticalNoteDrag();
    const auto notation = m_notation.lock();
    auto* note = m_anchors.capturedNote(drag.anchor);
    const auto interaction = notation ? notation->interaction() : nullptr;
    if (!note || !interaction || interaction != m_view.notationInteraction()
        || !notation->undoStack() || notation->undoStack()->isLocked()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    const auto pos = m_view.toLogical(QPointF(x, y));
    const qreal offset = (pos.y() - drag.origin.y()) / drag.step;
    if (!qIsFinite(offset) || qAbs(offset) > 128.0) return false;
    const int steps = qRound(offset);
    const auto undo = notation->undoStack();
    const auto before = undo->currentStateIndex();
    if (applyPreparedDuration) {
        auto* score = note->score();
        const auto track = note->track();
        const auto tick = note->chord()->tick();
        const auto duration = score->inputState().duration();
        retimePointerNoteWithNativeGap(*note, *undo, duration);
        const auto* segment = score->tick2segment(tick, true, mu::engraving::SegmentType::ChordRest);
        auto* item = segment ? segment->element(track) : nullptr;
        if (!item || !item->isChord() || !muse::contains(mu::engraving::toChord(item)->notes(), note)) return false;
    }
    if (!steps) return true;
    // The native drag owns the edit/undo transaction and pitch spelling, including ties.
    // No transaction is retained across pointer events or plugin callbacks.
    interaction->startDrag({note}, note->offset(), [note](const mu::engraving::EngravingItem* element) { return element == note; });
    if (interaction->isDragStarted()) {
        interaction->drag(drag.origin, drag.origin + muse::PointF(0, steps * drag.step), mu::notation::DragMode::OnlyY);
    }
    interaction->endDrag();
    if (applyPreparedDuration && undo->currentStateIndex() == before + 2) undo->mergeTransactions(before);
    return true;
}

// A stationary exact-note release may opt into removal without weakening the
// native drag or applying a change to an unrelated selection.
bool GestureHost::commitCapturedChordNoteRemoval(qreal x, qreal y)
{
    using namespace mu::engraving;
    if (m_phase != Phase::Release || !m_verticalNoteDrag || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto anchor = m_verticalNoteDrag->anchor;
    cancelVerticalNoteDrag();
    const auto notation = m_notation.lock();
    auto* note = m_anchors.capturedNote(anchor);
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto undo = notation ? notation->undoStack() : nullptr;
    if (!note || !interaction || interaction != m_view.notationInteraction() || !notation->isMaster()
        || !undo || undo->isLocked() || interaction->isTextEditingStarted()
        || interaction->isEditingElement() || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    const auto release = m_anchors.hitExactNotehead(QPointF(x, y));
    if (!release || m_anchors.capturedNote(*release) != note
        || !note->canvasBoundingRect().contains(m_view.toLogical(QPointF(x, y)))) return false;
    auto* chord = note->chord();
    auto* score = note->score();
    if (!chord || chord->isGrace() || chord->notes().size() <= 1 || note->generated()
        || !score || score->selection().isRange() || score->selection().isLocked()
        || !note->staffType() || note->staffType()->group() != StaffGroup::STANDARD) return false;
    const auto& cursor = score->inputState();
    // Revalidate the live entry context. A different duration, voice, mode or
    // armed accidental is not an unambiguous repeat of the existing pitch.
    if (!cursor.noteEntryMode() || !cursor.isValid() || cursor.staffGroup() != StaffGroup::STANDARD
        || !cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME) || cursor.rest()
        || cursor.voice() != chord->voice() || cursor.duration() != chord->durationType()
        || cursor.accidentalType() != AccidentalType::NONE) return false;
    const auto before = chord->notes().size();
    undo->transaction(muse::TranslatableString("undoableAction", "Remove note from chord"), [&](Transaction&) {
        score->deleteItem(note); // Native note deletion selects a surviving member.
    });
    if (const auto input = interaction->noteInput()) input->stateChanged().notify();
    m_view.scheduleRedraw();
    return chord->notes().size() == before - 1;
}

bool GestureHost::beginChordPitchReplacement(qreal x, qreal y, qreal maxStaffSpaces)
{
    const auto notation = m_notation.lock();
    auto* score = notation ? notation->elements()->msScore() : nullptr;
    if (m_phase != Phase::Press || !score || !qIsFinite(x) || !qIsFinite(y)) return false;
    m_pitchReplacement = m_anchors.hitChordAtInputColumn(QPointF(x, y), score->inputState().voice(), maxStaffSpaces);
    return m_pitchReplacement.has_value();
}

bool GestureHost::commitChordPitchReplacement(qreal x, qreal y, bool auditionChangedPitch)
{
    if (m_phase != Phase::Release || !m_pitchReplacement || !qIsFinite(x) || !qIsFinite(y)) return false;
    const auto anchor = *m_pitchReplacement;
    cancelVerticalNoteDrag();
    auto* captured = m_anchors.resolveRhythm(anchor);
    const auto notation = m_notation.lock();
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto input = interaction ? interaction->noteInput() : nullptr;
    if (!captured || !captured->isChord() || !input || !input->isNoteInputMode()
        || !input->usingNoteInputMethod(mu::notation::NoteInputMethod::REPITCH)
        || !notation->undoStack() || notation->undoStack()->isLocked()) return false;
    auto* score = captured->score();
    const auto track = captured->track();
    // The chosen chord, not the mouse's release X or the old caret, owns
    // the entire gesture. Pass its exact segment column to the native edit.
    const muse::PointF target(captured->segment()->canvasPos().x(), m_view.toLogical(QPointF(x, y)).y());
    auto& cursor = score->inputState();
    const auto previous = cursor;
    cursor.setTrack(track);
    cursor.moveInputPos(captured);
    mu::engraving::Position position;
    if (!score->getPosition(&position, target, track % mu::engraving::VOICES)
        || position.beyondScore || position.segment != captured->segment()
        || position.staffIdx != captured->staffIdx() || cursor.cr() != captured) {
        cursor.restoreFrom(previous);
        return false;
    }
    const auto tick = captured->tick();
    const auto before = auditionChangedPitch ? chordSoundingPitches(*mu::engraving::toChord(captured)) : std::vector<int>{};
    const auto result = input->putNote(target, true, false);
    if (!result) {
        cursor.restoreFrom(previous);
        return false;
    }
    // The edit may rebuild notes and advance across tied entries. Reacquire the
    // committed entry at the captured track/tick, never the current selection.
    if (auditionChangedPitch) {
        const auto* segment = score->tick2segment(tick, true, mu::engraving::SegmentType::ChordRest);
        const auto* item = segment ? segment->element(track) : nullptr;
        const auto context = notation->iocContext();
        const auto controller = context
                                ? muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
        if (item && item->isChord() && controller) {
            auditionChangedChordPitches(before, *mu::engraving::toChord(item), *controller);
        }
        // This path bypasses the native command controller, which otherwise
        // clears its edit-audition flags after playing the selected element.
        score->setPlayChord(false);
        score->setPlayNote(false);
    }
    return true;
}

void GestureHost::cancelVerticalNoteDrag()
{
    m_verticalNoteDrag.reset();
    m_pitchReplacement.reset();
    clearPreview();
}

void GestureHost::setReleasePhase()
{
    m_phase = Phase::Release;
}

bool GestureHost::commitSpan(const QString& kind)
{
    const auto type = spanKind(kind);
    if (!type || m_phase != Phase::Release || !m_start || !m_target) {
        return false;
    }
    m_phase = Phase::Idle;
    return m_anchors.addSpan(*type, *m_start, *m_target);
}
bool GestureHost::commitSpanToNextEntry(const QString& kind, bool includeRests)
{
    if (m_phase != Phase::Release || !m_start) return false;
    m_target = m_anchors.nextRhythm(*m_start, includeRests);
    return commitSpan(kind);
}

void GestureHost::clear()
{
    m_verticalNoteDrag.reset();
    m_pitchReplacement.reset();
    m_measureEdits.reset();
    m_measureEditsIssued = false;
    m_rectangleStart.reset();
    m_rectangleEnd.reset();
    m_rectangleTypes.clear();
    m_marqueeSelectionSucceeded = false;
    clearPreview();
    m_anchors.clear();
    m_nativeAlignedCopy = false;
    m_copyAllowsOverlap = false;
    m_copySource.reset();
    m_copyTarget.reset();
    m_copyRevision.reset();
    m_passageEditorRequest.reset();
    m_onsetOrigin.reset();
    m_sampledOnset.reset();
    m_start.reset();
    m_target.reset();
    m_crossSystem = false;
    m_notation.reset();
    m_phase = Phase::Idle;
    m_immediateRangeContinuation = false;
}

ScriptedPointerTool::ScriptedPointerTool(IControlledView& view, const INotationConfiguration& config,
                                         std::shared_ptr<mu::project::IProjectSession> project,
                                         std::shared_ptr<muse::extensions::IExtensionsProvider> extensions,
                                         muse::extensions::ExtensionUri uri, muse::io::path_t script, QString toolOption,
                                         std::string storageScope, ScriptInputSource inputSource)
    : m_view(view), m_host(view, config, project), m_project(std::move(project)), m_extensions(std::move(extensions)),
    m_uri(std::move(uri)), m_script(std::move(script)), m_toolOption(std::move(toolOption)), m_inputSource(inputSource)
{
    m_hoverSettingsPath = scopedBundleSettingsPath(m_uri.toString());
    m_host.configureStorage(scopedBundleSettingsPath(storageScope), m_hoverSettingsPath);
    if (m_inputSource == ScriptInputSource::Pointer) {
        scopedBundleSettingsChanged().onNotify(this, [this]() {
            m_hoverPolicy.reset();
            clearHover();
        });
    }
}

bool ScriptedPointerTool::ensureSession()
{
    if (!QThread::isMainThread()) return false;
    if (m_loadFailed || !m_extensions->isEnabled(m_uri)) {
        return false;
    }
    if (!m_session) {
        m_session = m_extensions->newSession(m_uri, m_script);
        if (!m_session) {
            LOGE() << "Reprise tool session unavailable: " << m_uri.toString() << ", script: " << m_script;
            m_loadFailed = true;
            return false;
        }
        const auto evaluated = m_session->evaluate();
        if (!evaluated) {
            LOGE() << "Reprise tool session could not evaluate: " << m_uri.toString() << ", script: " << m_script
                   << ", Qt error: " << evaluated.toString();
            m_session.reset();
            m_loadFailed = true;
            return false;
        }
        m_callbacks = m_session->exports();
        // Read the profile's declared playback keys once per script session,
        // not on the hot path of unrelated keyboard input.
        const auto declaredKeys = [this](const char* property) {
            std::vector<int> result;
            const auto keys = m_callbacks.property(QString::fromLatin1(property));
            if (!keys.isArray() || keys.property(QStringLiteral("length")).toUInt() > 16) return result;
            for (quint32 i = 0, count = keys.property(QStringLiteral("length")).toUInt(); i < count; ++i) {
                const auto key = keys.property(i);
                if (!key.isString() || key.toString().size() > 32) continue;
                const auto portable = QKeySequence::fromString(key.toString(), QKeySequence::PortableText);
                if (portable.count() == 1 && portable[0].keyboardModifiers() == Qt::NoModifier
                    && portableScopedShortcut(portable[0].key(), Qt::NoModifier) == key.toString()) {
                    result.push_back(portable[0].key());
                }
            }
            return result;
        };
        m_profilePlaybackKeys = declaredKeys("profilePlaybackKeys");
        m_profileSelectionActivationKeys = declaredKeys("profileSelectionActivationKeys");
        m_fixedMidiCancelKeys = declaredKeys("fixedMidiCancelKeys");
        const auto entries = m_callbacks.property(QStringLiteral("profileSelectionEntrySequences"));
        if (entries.isArray() && entries.property(QStringLiteral("length")).toUInt() <= 16) {
            for (quint32 i = 0, count = entries.property(QStringLiteral("length")).toUInt(); i < count; ++i) {
                const auto entry = entries.property(i);
                if (!entry.isString() || entry.toString().size() > 64) continue;
                const auto sequence = QKeySequence::fromString(entry.toString(), QKeySequence::PortableText);
                if (sequence.count() == 1
                    && portableScopedShortcut(sequence[0].key(), sequence[0].keyboardModifiers()) == entry.toString()) {
                    m_profileSelectionEntrySequences.append(entry.toString());
                }
            }
        }
        if (!m_callbacks.property(QStringLiteral("begin")).isCallable()
            || !m_callbacks.property(QStringLiteral("move")).isCallable()
            || !m_callbacks.property(QStringLiteral("finish")).isCallable()) {
            LOGE() << "Reprise tool script must export begin, move and finish";
            m_loadFailed = true;
            return false;
        }
        m_hostApi = m_session->wrapQObject(&m_host);
        m_profileArticulationApi = m_session->wrapQObject(&m_profileArticulation);
        LOGI() << "Reprise tool script loaded: " << m_uri.toString();
    }

    return true;
}

bool ScriptedPointerTool::key(const QKeyEvent& event)
{
    if (m_pointerLease) return profileKey(event);
    const auto value = normalizeScopedKeyEvent(event);
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!value || !notation || notation->interaction() != interaction || !interaction
        || !m_view.asItem()->hasActiveFocus() || interaction->isTextEditingStarted()
        || interaction->isEditingElement() || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        resetInputState();
        return false;
    }
    if (!ensureSession()) {
        return false;
    }
    auto callback = m_callbacks.property(QStringLiteral("key"));
    if (!callback.isCallable()) {
        return false;
    }
    m_host.setDeleteKeyCommit(event.type() == QEvent::KeyPress && event.key() == Qt::Key_Delete
                              && value->plain && !value->repeat);
    const QJSValue response = callback.call({ value->phase, value->key, value->plain, value->keypad, value->repeat, m_hostApi });
    m_host.setDeleteKeyCommit(false);
    if (response.isError()) {
        LOGE() << "Notation gesture key callback failed: " << response.toString();
        resetInputState();
        m_loadFailed = true;
        return false;
    }
    return response.isBool() && response.toBool();
}

QString profileModifiers(Qt::KeyboardModifiers mods)
{
    if (mods == Qt::NoModifier) return QStringLiteral("plain");
    if (mods == Qt::ShiftModifier) return QStringLiteral("shift");
    if (mods == Qt::ControlModifier) return QStringLiteral("ctrl");
    if (mods == (Qt::ControlModifier | Qt::ShiftModifier)) return QStringLiteral("ctrl-shift");
    if (mods == (Qt::ControlModifier | Qt::AltModifier) && currentEventLeftAltWithoutRightAlt())
        return QStringLiteral("ctrl-alt");
    return {};
}

// A named-profile script supplies the binding; the host checks the exact
// active score, selected entry and applicable operation.
QJSValue ScriptedPointerTool::profileNoteInputPreviewChoice()
{
    if (!QThread::isMainThread()) return {};
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || !interaction || notation->interaction() != interaction || !m_view.isNoteEnterMode()
        || !m_pointerLease || !m_pointerLease() || !ensureSession()) return false;
    const auto* score = notation->elements()->msScore();
    if (!score) return false;
    const auto& cursor = score->inputState();
    const auto method = cursor.noteEntryMethod();
    const auto inputMethod = method == mu::engraving::NoteEntryMethod::REPITCH ? QStringLiteral("repitch")
        : method == mu::engraving::NoteEntryMethod::BY_NOTE_NAME ? QStringLiteral("by-note-name") : QStringLiteral("other");
    const auto staff = cursor.staffGroup() == mu::engraving::StaffGroup::STANDARD
        ? QStringLiteral("standard") : QStringLiteral("other");
    auto callback = m_callbacks.property(QStringLiteral("profileNoteInputPreview"));
    if (!callback.isCallable()) return false;
    const QVariantMap facts{{"inputMethod", inputMethod}, {"staffGroup", staff}, {"settings", m_profileSettings}};
    return callback.call({m_session->toScriptValue(facts)});
#else
    return {};
#endif
}

bool ScriptedPointerTool::profileNoteInputPreviewOption(const QString& key, const QString& value)
{
    const auto choice = profileNoteInputPreviewChoice();
    if (choice.isString()) return key == QStringLiteral("style") && choice.toString() == value;
    if (!choice.isObject() || choice.isError()) return false;
    const auto option = choice.property(key);
    return option.isString() && option.toString() == value;
}

bool ScriptedPointerTool::profileNoteInputPreviewAt(const muse::PointF& pos)
{
    const auto choice = profileNoteInputPreviewChoice();
    if (!choice.isObject() || choice.isError()
        || choice.property(QStringLiteral("horizontal")).toString() != QStringLiteral("target-column")) return false;
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || !interaction) return false;
    auto* score = notation->elements()->msScore();
    const auto tolerance = choice.property(QStringLiteral("maxStaffSpaces"));
    if (!tolerance.isNumber() || !score || score->readOnly() || !notation->isMaster()
        || !score->inputState().isValid() || !score->inputState().noteEntryMode()
        || !notation->undoStack() || notation->undoStack()->isLocked()
        || !score->undoStack() || score->undoStack()->hasActiveTransaction()
        || score->selection().isRange() || score->selection().isLocked()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        interaction->hideShadowNote();
        return true;
    }
    const auto voice = score->inputState().voice();
    const auto hit = NotationAnchors::findChordAtInputColumn(*score, pos, voice, tolerance.toNumber());
    if (!hit) {
        interaction->hideShadowNote();
        return true;
    }
    const muse::PointF lookup(hit->chord->segment()->canvasPos().x(), pos.y());
    mu::engraving::Position resolved;
    if (!mu::engraving::inputPositionAtPointer(*score, &resolved, lookup, voice)
        || resolved.beyondScore || resolved.segment != hit->chord->segment() || resolved.staffIdx != hit->chord->staffIdx()) {
        interaction->hideShadowNote();
        return true;
    }
    interaction->showShadowNoteForPosition(lookup, true, true, hit->centerX);
    return true;
}

bool ScriptedPointerTool::profileNoteInputPreviewHeadOnly()
{
    return profileNoteInputPreviewOption(QStringLiteral("style"), QStringLiteral("head-only"));
}

bool ScriptedPointerTool::profileNoteInputPreviewFollowsPointer()
{
    return profileNoteInputPreviewOption(QStringLiteral("horizontal"), QStringLiteral("pointer"));
}

bool ScriptedPointerTool::profileNoteInputDurationIndicatorHidden()
{
    return profileNoteInputPreviewOption(QStringLiteral("durationIndicator"), QStringLiteral("hidden"));
}

bool ScriptedPointerTool::profileNoteInputPointer(const QEvent& event, bool allowStart)
{
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    using namespace mu::engraving;
    const auto type = event.type();
    const auto cancelDrag = [this]() {
        if (m_entryDragTracking) m_host.cancelVerticalNoteDrag();
        m_entryDragTracking = false;
        m_entryDragMoved = false;
        m_entryDragRetime = false;
        m_entryRemoveChordNote = false;
        m_entryReplacePitch = false;
        m_entryAuditionChangedPitch = false;
    };
    if (type == QEvent::FocusOut || type == QEvent::WindowDeactivate || type == QEvent::UngrabMouse) {
        cancelDrag();
        m_entryPressConsumed = false;
        return false;
    }
    if (type == QEvent::KeyPress) {
        cancelDrag();
        return false;
    }
    if (type == QEvent::MouseMove) {
        if (m_entryDragTracking) {
            const auto& mouse = static_cast<const QMouseEvent&>(event);
            if (!allowStart || !m_pointerLease || !m_pointerLease()
                || mouse.buttons() != Qt::LeftButton || mouse.modifiers() != Qt::NoModifier) {
                cancelDrag();
            } else {
                m_entryDragMoved = m_entryDragMoved
                    || (mouse.position() - m_entryDragOrigin).manhattanLength() >= m_host.platformDragDistance();
                if (m_entryDragMoved && !m_entryReplacePitch) m_host.previewVerticalNoteDrag(mouse.position().x(), mouse.position().y());
            }
        }
        return m_entryPressConsumed;
    }
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick && type != QEvent::MouseButtonRelease)
        return false;
    const auto& mouse = static_cast<const QMouseEvent&>(event);
    if (mouse.button() != Qt::LeftButton) {
        if (m_entryDragTracking) cancelDrag();
        return false;
    }
    if (type == QEvent::MouseButtonRelease) {
        if (m_entryDragTracking && allowStart && m_pointerLease && m_pointerLease()
            && mouse.modifiers() == Qt::NoModifier) {
            m_host.setReleasePhase();
            if (m_entryReplacePitch) m_host.commitChordPitchReplacement(mouse.position().x(), mouse.position().y(), m_entryAuditionChangedPitch);
            else if (m_entryDragMoved || m_entryDragRetime)
                m_host.commitVerticalNoteDrag(mouse.position().x(), mouse.position().y(), m_entryDragRetime);
            else if (m_entryRemoveChordNote
                     && (mouse.position() - m_entryDragOrigin).manhattanLength() < m_host.platformDragDistance())
                m_host.commitCapturedChordNoteRemoval(mouse.position().x(), mouse.position().y());
        }
        cancelDrag();
        return std::exchange(m_entryPressConsumed, false);
    }
    cancelDrag();
    m_entryPressConsumed = false;
    if (!allowStart || mouse.modifiers() != Qt::NoModifier || mouse.source() != Qt::MouseEventNotSynthesized
        || !m_pointerLease || !m_pointerLease()) return false;
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || !interaction || notation->interaction() != interaction || !notation->isMaster()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    const auto undo = notation->undoStack();
    auto* score = notation->elements()->msScore();
    if (!score || !undo || undo->isLocked() || score->readOnly() || !score->undoStack()
        || score->undoStack()->hasActiveTransaction() || score->selection().isRange() || score->selection().isLocked())
        return false;
    const auto& cursor = score->inputState();
    if (!cursor.noteEntryMode() || !cursor.isValid() || cursor.staffGroup() != StaffGroup::STANDARD) return false;
    if (cursor.noteEntryMethod() != NoteEntryMethod::REPITCH
        && (cursor.rest() || !cursor.duration().isValid() || cursor.duration().isMeasure())) return false;

    const auto scale = m_view.currentScaling();
    if (!qIsFinite(scale) || scale <= 0.0) return false;
    const auto pos = m_view.toLogical(mouse.position());
    const auto hits = interaction->hitElements(pos, static_cast<float>(std::min(qreal(1.0) / scale, qreal(64.0))));
    auto* note = NotationAnchors::findExactNotehead(*score, pos, hits, cursor.voice());
    auto* chord = note ? note->chord() : nullptr;
    if (chord && (chord->score() != score || !chord->staff() || chord->isGrace()
        || chord->staff()->staffType(chord->tick())->group() != StaffGroup::STANDARD)) return false;
    const auto duration = cursor.duration();
    const auto prepared = duration.fraction();
    const auto written = chord ? chord->durationType().fraction() : prepared;
    // Do not infer the profile's edit policy from the pressed key or the
    // selected entry; pass the actual hit and prepared-duration relationship.
    if (!ensureSession()) return false;
    auto callback = m_callbacks.property(QStringLiteral("profileNoteInputPointer"));
    if (!callback.isCallable()) return false;
    const auto inputMethod = cursor.noteEntryMethod() == NoteEntryMethod::BY_NOTE_NAME ? QStringLiteral("by-note-name")
                             : cursor.noteEntryMethod() == NoteEntryMethod::REPITCH ? QStringLiteral("repitch") : QStringLiteral("other");
    const QVariantMap facts{{"inputMethod", inputMethod}, {"staffGroup", QStringLiteral("standard")},
                            {"target", chord ? QStringLiteral("notehead") : QStringLiteral("other")}, {"preparedIsShorter", prepared < written},
                            {"preparedIsLonger", prepared > written}, {"settings", m_profileSettings}};
    const auto choice = callback.call({m_session->toScriptValue(facts)});
    const auto operation = choice.isString() ? choice.toString() : choice.property(QStringLiteral("operation")).toString();
    qreal columnTolerance = 1.5;
    bool auditionChangedPitch = false;
    if (choice.isObject() && operation == QStringLiteral("replace-chord-pitch-at-column")) {
        const auto tolerance = choice.property(QStringLiteral("maxStaffSpaces"));
        if (!tolerance.isNumber()) return false;
        columnTolerance = tolerance.toNumber();
        const auto audition = choice.property(QStringLiteral("auditionChangedPitch"));
        if (!audition.isUndefined() && !audition.isBool()) return false;
        auditionChangedPitch = audition.isBool() && audition.toBool();
        if (!qIsFinite(columnTolerance) || columnTolerance < 0.25 || columnTolerance > 4.0) return false;
    } else if (!choice.isString()) return false;
    if (operation == QStringLiteral("replace-chord-pitch-at-column")) {
        m_entryPressConsumed = true;
        if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick) {
            m_host.open(notation);
            m_entryDragTracking = m_host.beginChordPitchReplacement(mouse.position().x(), mouse.position().y(), columnTolerance);
            m_entryReplacePitch = m_entryDragTracking;
            m_entryAuditionChangedPitch = m_entryDragTracking && auditionChangedPitch;
            m_entryDragOrigin = mouse.position();
        }
        return true;
    }
    if ((operation == QStringLiteral("vertical-note-drag") || operation == QStringLiteral("vertical-note-drag-retime")
         || operation == QStringLiteral("vertical-note-drag-or-remove-chord-note")) && chord) {
        m_entryPressConsumed = true;
        if (type == QEvent::MouseButtonPress) {
            m_host.open(notation);
            m_entryDragTracking = m_host.beginVerticalNoteDrag(mouse.position().x(), mouse.position().y());
            m_entryDragRetime = m_entryDragTracking && operation == QStringLiteral("vertical-note-drag-retime");
            m_entryRemoveChordNote = m_entryDragTracking && operation == QStringLiteral("vertical-note-drag-or-remove-chord-note");
            m_entryDragOrigin = mouse.position();
        }
        return true;
    }
    if (operation != QStringLiteral("retime-to-prepared-duration") || !chord || prepared == written) return false;
    // A refused in-place edit must not fall through to native chord splitting.
    m_entryPressConsumed = true;
    if (type == QEvent::MouseButtonPress)
        retimePointerNoteWithNativeGap(*note, *undo, duration);
    return true;
#else
    Q_UNUSED(event)
    Q_UNUSED(allowStart)
    return false;
#endif
}

bool ScriptedPointerTool::profileNoteInputToolbarCommand(const QString& command)
{
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    using namespace mu::engraving;
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || !interaction || notation->interaction() != interaction || !m_view.isNoteEnterMode()
        || !m_pointerLease || !m_pointerLease() || QGuiApplication::modalWindow()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    const auto input = interaction->noteInput();
    const auto undo = notation->undoStack();
    auto* score = notation->elements()->msScore();
    if (!input || !score || !undo || undo->isLocked() || score->readOnly() || !score->undoStack()
        || score->undoStack()->hasActiveTransaction() || score->selection().isLocked()
        || !input->isNoteInputMode() || !score->inputState().isValid() || !ensureSession()) return false;
    const auto& cursor = score->inputState();
    const auto sourceMethod = cursor.noteEntryMethod();
    const auto method = sourceMethod == NoteEntryMethod::REPITCH ? QStringLiteral("repitch")
        : sourceMethod == NoteEntryMethod::BY_NOTE_NAME ? QStringLiteral("by-note-name") : QStringLiteral("other");
    const auto group = cursor.staffGroup() == StaffGroup::STANDARD ? QStringLiteral("standard") : QStringLiteral("other");
    auto callback = m_callbacks.property(QStringLiteral("profileEntryCommand"));
    if (!callback.isCallable()) return false;
    const auto choice = callback.call({m_session->toScriptValue(QVariantMap{
        {"source", QStringLiteral("note-input-toolbar")}, {"command", command},
        {"inputMethod", method}, {"staffGroup", group}, {"settings", m_profileSettings}
    })});
    if (choice.isError() || !choice.isObject()
        || choice.property(QStringLiteral("kind")).toString() != QStringLiteral("prepare-duration-and-switch")
        || choice.property(QStringLiteral("method")).toString() != QStringLiteral("by-note-name")) return false;
    const auto value = choice.property(QStringLiteral("value"));
    if (!value.isString() || command != QStringLiteral("command://notation/set-duration/") + value.toString()) return false;
    const auto duration = preparedDurationFromId(value.toString());
    if (!duration) return false;
    // The toolbar command is consumed once. Do not dispatch its score-editing native fallback.
    return prepareDurationAfterMethodSwitch(*input, sourceMethod, *duration, true);
#else
    Q_UNUSED(command)
    return false;
#endif
}

bool ScriptedPointerTool::profileEntryCommand(const QKeyEvent& event, bool selectionMode, bool pointerRelease)
{
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    using namespace mu::engraving;
    if ((event.type() != QEvent::ShortcutOverride && event.type() != QEvent::KeyPress)
        || !m_pointerLease || !m_pointerLease()) return false;
    const bool noteEntry = m_view.isNoteEnterMode();
    const auto reportedMods = event.modifiers();
    const bool leftAltControl = reportedMods.testFlag(Qt::ControlModifier)
                                && reportedMods.testFlag(Qt::AltModifier)
                                && currentEventLeftAltWithoutRightAlt();
    const bool leftAltOnly = (reportedMods & ~Qt::KeyboardModifiers(Qt::KeypadModifier)) == Qt::AltModifier
        && currentEventLeftAltWithoutRightAlt();
    const auto nativePadDigit = windowsKeypadDigit(event.nativeVirtualKey());
    const bool nativeDivide = windowsKeypadDivide(event.nativeVirtualKey());
    const bool nativeAdd = windowsKeypadAdd(event.nativeVirtualKey());
    const bool nativeDecimal = windowsKeypadDecimal(event.nativeVirtualKey());
    const bool knownPadKey = nativePadDigit || nativeDivide || nativeAdd || nativeDecimal;
    const auto rawMods = knownPadKey ? reportedMods | Qt::KeypadModifier : reportedMods;
    const bool keypad = rawMods.testFlag(Qt::KeypadModifier);
    const auto mods = rawMods & ~Qt::KeyboardModifiers(Qt::KeypadModifier);
    // Optionally expose a non-text-producing Windows chord. Right Alt
    // remains AltGr, with no synthetic Ctrl+Alt interpretation.
    int physicalDigit = nativePadDigit.value_or(event.key());
#ifdef Q_OS_WIN
    if (!keypad && event.nativeVirtualKey() >= '0' && event.nativeVirtualKey() <= '9') {
        physicalDigit = int(event.nativeVirtualKey());
    }
#endif
    const auto ctrlAlt = Qt::ControlModifier | Qt::AltModifier;
    // Preserve the keypad flag and physical row digit for left Ctrl+Alt events.
    // Right Alt (AltGr) remains native, including in tablature.
    const bool leftAltChord = leftAltControl
        && (mods == ctrlAlt || (!keypad && mods == (ctrlAlt | Qt::ShiftModifier)))
        && ((physicalDigit >= Qt::Key_0 && physicalDigit <= Qt::Key_9)
            || (!keypad && (event.key() == Qt::Key_QuoteLeft || event.key() == Qt::Key_Apostrophe)));
    const auto normalizedKey = nativeDivide ? Qt::Key_Slash : nativeAdd ? Qt::Key_Plus
                               : nativeDecimal ? Qt::Key_Period : static_cast<Qt::Key>(physicalDigit);
    const auto sequence = (leftAltChord || knownPadKey) ? QKeySequence(QKeyCombination(rawMods, normalizedKey))
                                             .toString(QKeySequence::PortableText)
                                       : portableScopedShortcut(event.key(), rawMods);
    if (sequence.isEmpty()) return false;
    QString modifier;
    if (mods == Qt::NoModifier) modifier = QStringLiteral("plain");
    else if (mods == Qt::AltModifier) modifier = QStringLiteral("alt");
    else if (mods == Qt::ShiftModifier) modifier = QStringLiteral("shift");
    else if (mods == Qt::ControlModifier) modifier = QStringLiteral("ctrl");
    else if (mods == (Qt::ControlModifier | Qt::ShiftModifier)) modifier = QStringLiteral("ctrl-shift");
    else if (leftAltChord) modifier = mods.testFlag(Qt::ShiftModifier) ? QStringLiteral("ctrl-alt-shift") : QStringLiteral("ctrl-alt");
    else return false; // AltGr and unrelated chords remain native.

    int key = event.key();
#ifdef Q_OS_WIN
    // On layouts where Shift+digit prints punctuation, Windows still reports
    // the row digit as its virtual key; exclude the numeric keypad.
    if (!keypad && event.nativeVirtualKey() >= '0' && event.nativeVirtualKey() <= '9') key = int(event.nativeVirtualKey());
#endif
    const auto keyText = (key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9)
                         ? QString(QChar(static_cast<ushort>(key))) : QString();
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || !interaction || notation->interaction() != interaction || !m_view.asItem()->hasActiveFocus()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    const auto undo = notation->undoStack();
    auto* score = notation->elements()->msScore();
    if (!score || !undo || undo->isLocked() || score->readOnly() || score->undoStack()->hasActiveTransaction()
        || score->selection().isLocked()) return false;
    const auto& cursor = score->inputState();
    if (noteEntry && (!cursor.noteEntryMode() || !cursor.isValid())) return false;
    const auto& selected = score->selection().elements();
    auto* element = selected.size() == 1 ? selected.front() : nullptr;
    if (!keypad && (score->selection().isRange() || selected.size() > 1 || (element && element->isChord()))
        && ((!noteEntry && selectionMode)
            || (noteEntry && cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME)))) {
        if (!ensureSession()) return false;
        auto policy = m_callbacks.property(QStringLiteral("profileEntryCommand"));
        if (!policy.isCallable()) return false;
        const auto answer = policy.call({m_session->toScriptValue(QVariantMap{
            {"inputMethod", QStringLiteral("interval-selection")}, {"keypad", keypad},
            {"key", keyText}, {"modifier", modifier}, {"physical", sequence},
            {"text", event.text()}, {"settings", m_profileSettings}
        })});
        if (!answer.isObject() || answer.isError()
            || answer.property(QStringLiteral("kind")).toString() != QStringLiteral("interval")) return false;
        const auto value = answer.property(QStringLiteral("value"));
        const auto expected = answer.property(QStringLiteral("stock"));
        const int interval = value.toInt();
        if (!value.isNumber() || value.toNumber() != interval || interval < -9 || interval == 0
            || interval == -1 || interval > 9 || !expected.isString()) return false;
        const auto stock = expected.toString().toStdString();
        if (!stock.empty() && !stock.starts_with("command://notation/set-duration/")) return false;
        const auto registry = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
        if (!registry) return false;
        const QKeySequence physical(event.keyCombination());
        const QKeySequence canonical(QKeyCombination(rawMods, static_cast<Qt::Key>(key)));
        for (const auto& shortcut : registry->shortcuts()) {
            for (const auto& binding : shortcut.sequences) {
                if (binding.find(',') == std::string::npos) continue;
                const auto native = QKeySequence::fromString(QString::fromStdString(binding), QKeySequence::PortableText);
                if (physical.matches(native) == QKeySequence::PartialMatch
                    || canonical.matches(native) == QKeySequence::PartialMatch) return false;
            }
        }
        const auto canonicalText = canonical.toString(QKeySequence::PortableText).toStdString();
        bool foundStock = stock.empty();
        for (const auto& keySequence : {sequence.toStdString(), canonicalText}) {
            if (keySequence.empty()) continue;
            for (const auto& shortcut : registry->shortcutsForSequence(keySequence)) {
                if (shortcut.scope == "NOTATION_TEXT_EDITING" || shortcut.scope == "NOTATION_TAB") continue;
                if (stock.empty() || shortcut.scope != "NOTATION" || shortcut.command.toString() != stock) return false;
                foundStock = true;
            }
        }
        if (!foundStock) return false;
        auto notes = score->selection().noteList();
        if (notes.empty() && element && element->isChord()) notes = toChord(element)->notes();
        if (notes.empty() || std::any_of(notes.begin(), notes.end(), [](const Note* note) {
            const auto* chord = note->chord();
            return !chord || chord->noteType() != NoteType::NORMAL || !note->staff() || !note->part()
                   || note->part()->isSharedPart() || note->staff()->staffType(note->tick())->group() != StaffGroup::STANDARD;
        })) return false;
        if (event.type() == QEvent::KeyPress && !event.isAutoRepeat()) {
            undo->prepareChanges(muse::TranslatableString("undoableAction", "Add interval"));
            score->addInterval(interval, notes, true);
            undo->commitChanges();
        }
        return true;
    }
    const bool mayStartEntry = !noteEntry && (selectionMode || pointerRelease);
    if (mayStartEntry && !m_session && !ensureSession()) return false;
    if (mayStartEntry && m_profileSelectionEntrySequences.contains(sequence)) {
        const auto noteInput = interaction->noteInput();
        const auto registry = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
        if (!noteInput || !registry || !ensureSession()) return false;
        auto policy = m_callbacks.property(QStringLiteral("profileEntryCommand"));
        if (!policy.isCallable()) return false;
        const auto answer = policy.call({m_session->toScriptValue(QVariantMap{
            {"inputMethod", QStringLiteral("selection-start")}, {"keypad", keypad},
            {"modifier", modifier}, {"physical", sequence}, {"settings", m_profileSettings}
        })});
        if (!answer.isObject() || answer.isError()
            || answer.property(QStringLiteral("kind")).toString() != QStringLiteral("start-simple-entry")) return false;
        const auto id = answer.property(QStringLiteral("value")).toString();
        static const std::pair<const char*, DurationType> durations[] = {
            {"64th", DurationType::V_64TH}, {"32nd", DurationType::V_32ND},
            {"16th", DurationType::V_16TH}, {"eighth", DurationType::V_EIGHTH},
            {"quarter", DurationType::V_QUARTER}, {"half", DurationType::V_HALF},
            {"whole", DurationType::V_WHOLE}, {"breve", DurationType::V_BREVE}
        };
        // The script chooses the duration; the bridge validates the request
        // and the live stock command, without assigning digits to durations.
        const auto* duration = static_cast<const std::pair<const char*, DurationType>*>(nullptr);
        for (const auto& candidate : durations) {
            if (id == QLatin1StringView(candidate.first)) {
                duration = &candidate;
                break;
            }
        }
        if (!duration) return false;
        const auto stock = std::string("command://notation/set-duration/") + duration->first;
        const auto tab = std::string("command://notation/set-duration-") + duration->first + "-tab";
        bool stockKeypad = false;
        for (const auto& shortcut : registry->shortcutsForSequence(sequence.toStdString())) {
            const auto code = shortcut.command.toString();
            if (shortcut.scope == "NOTATION_TEXT_EDITING" || shortcut.scope == "NOTATION_NOTE_INPUT"
                || (shortcut.scope == "NOTATION_TAB" && code == tab)) continue;
            if (shortcut.scope != "NOTATION" || code != stock) return false;
            stockKeypad = true;
        }
        if (!stockKeypad) return false;
        const auto physicalSequence = QKeySequence(QKeyCombination(Qt::KeypadModifier, normalizedKey));
        const auto baseSequence = QKeySequence(normalizedKey);
        for (const auto& shortcut : registry->shortcuts()) {
            for (const auto& binding : shortcut.sequences) {
                if (binding.find(',') == std::string::npos) continue;
                const auto prefix = QKeySequence::fromString(QString::fromStdString(binding), QKeySequence::PortableText);
                if (physicalSequence.matches(prefix) == QKeySequence::PartialMatch
                    || baseSequence.matches(prefix) == QKeySequence::PartialMatch) return false;
            }
        }
        // Never fall through to a duration-writing shortcut once stock ownership is proven.
        const bool range = score->selection().isRange();
        const bool hasSelection = range || !selected.empty();
        EngravingItem* anchor = element;
        if (range) {
            anchor = score->selection().firstChordRest();
        } else if (element && !element->isNote() && !element->isChordRest()) {
            auto* parent = element->ownershipParentItem();
            anchor = parent && parent->isChordRest() ? parent : nullptr;
        } else if (!element && !selected.empty()) {
            anchor = score->selection().firstChordRest();
        }
        if (hasSelection && (!anchor || !anchor->staff() || !anchor->part()
            || anchor->part()->isSharedPart() || anchor->isMMRest()
            || (anchor->isChord() && toChord(anchor)->isGrace())
            || (anchor->isNote() && toNote(anchor)->chord()->isGrace()))) return true;
        if (event.type() == QEvent::KeyPress && !event.isAutoRepeat()) {
            if (anchor && (range || anchor != element)
                && !interaction->select({ anchor }, SelectType::SINGLE, 0)) return true;
            if (noteInput->prepareDuration(duration->second))
                noteInput->startNoteInput(mu::notation::NoteInputMethod::BY_NOTE_NAME, true);
        }
        return true;
    }
    if (!noteEntry && (!element || !element->staff() || (!element->isNote() && (!element->isRest() || element->isMMRest())))) return false;
    // Explicit, stable metadata for the script; no assumptions about which
    // input methods or kinds of staff a profile should bind.
    const auto inputMethod = [entryMethod = cursor.noteEntryMethod()]() -> QString {
        switch (entryMethod) {
        case NoteEntryMethod::BY_NOTE_NAME: return QStringLiteral("by-note-name");
        case NoteEntryMethod::BY_DURATION: return QStringLiteral("by-duration");
        case NoteEntryMethod::REPITCH: return QStringLiteral("repitch");
        case NoteEntryMethod::RHYTHM: return QStringLiteral("rhythm");
        case NoteEntryMethod::REALTIME_AUTO: return QStringLiteral("realtime-auto");
        case NoteEntryMethod::REALTIME_MANUAL: return QStringLiteral("realtime-manual");
        case NoteEntryMethod::TIMEWISE: return QStringLiteral("timewise");
        default: return {};
        }
    }();
    const auto staffGroup = [group = noteEntry ? cursor.staffGroup() : element->staff()->staffType(element->tick())->group()]() -> QString {
        switch (group) {
        case StaffGroup::STANDARD: return QStringLiteral("standard");
        case StaffGroup::TAB: return QStringLiteral("tablature");
        case StaffGroup::PERCUSSION: return QStringLiteral("percussion");
        case StaffGroup::JIANPU: return QStringLiteral("jianpu");
        default: return {};
        }
    }();
    auto* entry = element && (element->isNote() || (element->isRest() && !element->isMMRest()))
                  ? InputState::chordRest(element) : nullptr;
    if (entry && (!entry->segment() || (noteEntry && (entry->track() != cursor.track()
        || (entry->segment() != cursor.segment() && entry->segment() != cursor.lastSegment())))
        || (entry->isChord() && toChord(entry)->noteType() != NoteType::NORMAL))) entry = nullptr;
    // Cursor-only entry can be offered without borrowing a selection from
    // another voice, a grace note, a multi-measure rest or a range.
    const bool restrictedSelection = score->selection().isRange()
        || (!entry && (!selected.empty() || !noteEntry || !cursor.staff() || cursor.beyondScore() || !cursor.segment()->measure()));

    const auto registry = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
    if (!registry || !ensureSession()) return false;
    auto callback = m_callbacks.property(QStringLiteral("profileEntryCommand"));
    if (!callback.isCallable()) return false;
    auto* chord = entry && entry->isChord() && !entry->beam() ? toChord(entry) : nullptr;
    if (chord && chord->tremoloTwoChord()) chord = nullptr;
    QVariantMap input{{"key", keyText}, {"modifier", modifier}, {"keypad", keypad}, {"leftAlt", leftAltOnly},
                      {"text", event.text()}, {"physical", sequence},
                      {"inputMethod", noteEntry ? inputMethod : QStringLiteral("selection")}, {"staffGroup", staffGroup}, {"isNote", entry && element->isNote()},
                      {"hasTimedEntry", entry && !entry->isFullMeasureRest()},
                      {"settings", m_profileSettings}};
    if (const auto digit = currentLayoutShiftedRowDigit(L'/')) {
        input.insert(QStringLiteral("shiftedSlashRowDigit"), QString(QChar(static_cast<ushort>(*digit))));
    }
    if (chord && chord->stem()) input.insert(QStringLiteral("stemUp"), chord->up());
    const auto choice = callback.call({m_session->toScriptValue(input)});
    if (choice.isError() || !choice.isObject()) return false;
    const auto kind = choice.property(QStringLiteral("kind")).toString();
    const auto value = choice.property(QStringLiteral("value"));
    if (restrictedSelection && kind != QStringLiteral("clear-note-entry-selection")
        && kind != QStringLiteral("navigate-note-selection")
        && kind != QStringLiteral("prepare-duration-and-switch")) return false;
    if (event.type() == QEvent::KeyPress && !event.isAutoRepeat() && kind != QStringLiteral("set-selected-fret-digit")) {
        m_selectedTabFretting.reset();
    }
    if (!noteEntry && kind != QStringLiteral("interval") && kind != QStringLiteral("prepare-duration")
        && kind != QStringLiteral("spell-note-enharmonically") && kind != QStringLiteral("handled")) return false;
    if (!entry && kind != QStringLiteral("handled") && kind != QStringLiteral("prepare-duration")
        && kind != QStringLiteral("prepare-duration-and-switch") && kind != QStringLiteral("enter-fret")
        && kind != QStringLiteral("insert-rest")
        && kind != QStringLiteral("clear-note-entry-selection") && kind != QStringLiteral("navigate-note-selection")
        && kind != QStringLiteral("toggle-pending-dots") && kind != QStringLiteral("toggle-pending-rest")
        && kind != QStringLiteral("set-pending-accidental")
        && kind != QStringLiteral("toggle-pointer-tuplet")
        && kind != QStringLiteral("toggle-grace-entry")) return false;

    // Exact collisions are overridden in this context only; existing
    // multi-stroke sequences keep their prefix.
    const QKeySequence physical(event.keyCombination());
    const QKeySequence canonical(QKeyCombination(rawMods, static_cast<Qt::Key>(key)));
    for (const auto& shortcut : registry->shortcuts()) {
        for (const auto& sequence : shortcut.sequences) {
            // PortableText separates strokes with a comma. A single-stroke
            // binding cannot partially match this one-stroke event.
            if (sequence.find(',') == std::string::npos) continue;
            const auto native = QKeySequence::fromString(QString::fromStdString(sequence), QKeySequence::PortableText);
            if (physical.matches(native) == QKeySequence::PartialMatch
                || canonical.matches(native) == QKeySequence::PartialMatch) return false;
        }
    }

    const bool commit = event.type() == QEvent::KeyPress && !event.isAutoRepeat();
    if (kind == QStringLiteral("prepare-duration-and-switch")) {
        const auto input = interaction->noteInput();
        if (!noteEntry || !input || !value.isString()
            || choice.property(QStringLiteral("method")).toString() != QStringLiteral("by-note-name")) return false;
        const auto duration = preparedDurationFromId(value.toString());
        if (!duration) return false;
        const auto stock = std::string("command://notation/set-duration/") + value.toString().toStdString();
        bool foundStock = false;
        for (const auto& shortcut : registry->shortcutsForSequence(sequence.toStdString())) {
            if (shortcut.scope == "NOTATION_TEXT_EDITING" || shortcut.scope == "NOTATION_TAB") continue;
            if ((shortcut.scope != "NOTATION" && shortcut.scope != "NOTATION_NOTE_INPUT")
                || shortcut.command.toString() != stock) return false;
            foundStock = true;
        }
        if (!foundStock) return false;
        return prepareDurationAfterMethodSwitch(*input, cursor.noteEntryMethod(), *duration, commit);
    }
    if (kind == QStringLiteral("handled") && value.isUndefined()) return true;
    if (kind == QStringLiteral("set-selected-fret-digit") && value.isNumber()
        && element && element->isNote() && cursor.staffGroup() == StaffGroup::TAB) {
        const auto interval = choice.property(QStringLiteral("intervalMs"));
        const int digit = value.toInt();
        const int timeout = interval.toInt();
        if (value.toNumber() != digit || digit < 0 || digit > 9 || !interval.isNumber()
            || interval.toNumber() != timeout || timeout < 1 || timeout > 1500) return false;
        if (commit) m_selectedTabFretting.editDigit(*toNote(element), *undo, digit, timeout, cursor.cursorRevision());
        return true;
    }
    const bool boundedDot = value.isUndefined();
    const bool gapDot = value.isString() && value.toString() == QStringLiteral("native-gap");
    if (kind == QStringLiteral("toggle-selected-dot") && (boundedDot || gapDot) && entry
        && (!gapDot || (noteEntry && cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME)))
        && !entry->isFullMeasureRest()
        && (cursor.staffGroup() == StaffGroup::STANDARD
            || (cursor.staffGroup() == StaffGroup::TAB && entry->isChord()))) {
        auto duration = entry->durationType();
        if (duration.dots() > 1 || duration.isMeasure()) return true;
        duration.setDots(duration.dots() ? 0 : 1);
        if (commit) {
            if (gapDot) {
                retimeSelectedEntryWithNativeGap(*entry, *undo, duration);
            } else {
                retimeExplicitEntry(*entry, *undo, duration);
            }
        }
        return true;
    }
    if (kind == QStringLiteral("toggle-pointer-tuplet") && value.isObject()
        && cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME)) {
        const auto noteInput = interaction->noteInput();
        const auto a = value.property(QStringLiteral("numerator"));
        const auto b = value.property(QStringLiteral("denominator"));
        const int numerator = a.toInt();
        const int denominator = b.toInt();
        if (!noteInput || !a.isNumber() || !b.isNumber() || a.toNumber() != numerator || b.toNumber() != denominator
            || numerator < 2 || numerator > 99 || denominator < 1 || denominator > 64) return false;
        if (commit) {
            if (noteInput->hasPointerTupletOptions(m_pointerTupletOptions)
                && m_pointerTupletOptions->ratio == Fraction(numerator, denominator)) {
                m_pointerTupletOptions.reset();
            } else {
                m_pointerTupletOptions.reset();
                auto options = std::make_shared<mu::notation::TupletOptions>();
                options->ratio = Fraction(numerator, denominator);
                options->selectedDurationAs = TupletSelectedDuration::SUBDIVISION;
                if (noteInput->setPointerTupletOptions(options)) m_pointerTupletOptions = std::move(options);
            }
        }
        return true;
    }
    if (kind == QStringLiteral("toggle-grace-entry") && value.isString()
        && cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME) && cursor.staffGroup() == StaffGroup::STANDARD) {
        const auto noteInput = interaction->noteInput();
        const auto name = value.toString();
        if (!noteInput || (name != QStringLiteral("acciaccatura") && name != QStringLiteral("appoggiatura"))) return false;
        if (commit) {
            const auto type = name == QStringLiteral("acciaccatura") ? NoteType::ACCIACCATURA : NoteType::APPOGGIATURA;
            if (noteInput->hasGraceEntryOptions(m_graceEntryOptions) && m_graceEntryOptions->noteType == type) {
                m_graceEntryOptions->enabled = !m_graceEntryOptions->enabled;
            } else {
                m_graceEntryOptions.reset();
                auto options = std::make_shared<mu::notation::GraceEntryOptions>();
                options->enabled = true;
                options->noteType = type;
                if (noteInput->setGraceEntryOptions(options)) m_graceEntryOptions = std::move(options);
            }
        }
        return true;
    }
    if (kind == QStringLiteral("create-selected-tuplet") || kind == QStringLiteral("edit-selected-tuplet")) {
        if (!entry || entry->isFullMeasureRest() || entry->tuplet() || entry->links()
            || !entry->staff() || entry->staff()->links()
            || entry->durationType() < TDuration(DurationType::V_512TH)) {
            return false;
        }
        if (kind == QStringLiteral("edit-selected-tuplet")) {
            if (!value.isUndefined()) return false;
            const auto context = notation->iocContext();
            const auto interactive = context ? muse::modularity::ioc(context)->resolve<muse::IInteractive>("reprise_bridge") : nullptr;
            if (!interactive) return false;
            if (commit) {
                muse::UriQuery query("musescore://notation/othertupletdialog");
                query.addParam("fitSelectedEntry", muse::Val(true));
                interactive->open(query);
            }
            return true;
        }

        const auto a = value.property(QStringLiteral("numerator"));
        const auto b = value.property(QStringLiteral("denominator"));
        const int numerator = a.toInt();
        const int denominator = b.toInt();
        if (!a.isNumber() || !b.isNumber() || a.toNumber() != numerator || b.toNumber() != denominator
            || numerator < 2 || numerator > 99 || denominator < 1 || denominator > 64) return false;
        const Fraction ratio(numerator, denominator);
        const auto base = entry->ticks() * Fraction(1, denominator);
        if (!TDuration::isValid(base) || !score->canAddTuplet(entry, ratio, TDuration(base))) return true;
        if (commit) {
            mu::notation::TupletOptions options;
            options.ratio = ratio;
            options.numberType = static_cast<TupletNumberType>(score->style().styleI(Sid::tupletNumberType));
            options.bracketType = static_cast<TupletBracketType>(score->style().styleI(Sid::tupletBracketType));
            options.selectedDurationAs = TupletSelectedDuration::TUPLET_LENGTH;
            interaction->addTupletToSelectedChordRests(options);
        }
        return true;
    }
    if (kind == QStringLiteral("insert-rest") && value.isUndefined()) {
        // Keep the native entry-duration and overflow behavior, but never let
        // a request fall back to starting an unrelated input method.
        const auto duration = cursor.duration();
        if (!duration.isValid() || duration.isZero() || duration.isMeasure()) return false;
        if (commit) {
            if (score->selection().elements().empty() && noteEntry && cursor.isValid()
                && cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME) && !cursor.beyondScore()) {
                // Native rest insertion at the active caret also works with no
                // selected engraving element. Keep that transaction scoped here.
                undo->transaction(muse::TranslatableString("undoableAction", "Enter rest"), [&](Transaction&) {
                    score->enterRest(duration);
                });
                if (const auto input = interaction->noteInput()) input->stateChanged().notify();
            } else {
                interaction->putRestToSelection();
            }
        }
        return true;
    }
    if (kind == QStringLiteral("replace-selected-chord-with-rest") && value.isUndefined()) {
        if (!entry || !entry->isChord()) return false;
        if (commit) replacePlainChordWithRest(*toChord(entry), *undo);
        return true;
    }
    if (kind == QStringLiteral("delete-selected-entry") && value.isUndefined()) {
        // Reuse ordinary scoped Delete, not Backspace's text/edit behavior.
        // Leave whole-bar selection/delete paths to MuseScore.
        if (entry->isFullMeasureRest()) return false;
        if (commit) interaction->deleteSelection();
        return true;
    }
    if ((kind == QStringLiteral("prepare-duration") || kind == QStringLiteral("retime-selected-entry"))
        && value.isString() && (!noteEntry || cursor.noteEntryMethod() == NoteEntryMethod::BY_NOTE_NAME)) {
        static const auto durations = QHash<QString, DurationType>{
            {QStringLiteral("128th"), DurationType::V_128TH}, {QStringLiteral("64th"), DurationType::V_64TH},
            {QStringLiteral("32nd"), DurationType::V_32ND}, {QStringLiteral("16th"), DurationType::V_16TH},
            {QStringLiteral("eighth"), DurationType::V_EIGHTH}, {QStringLiteral("quarter"), DurationType::V_QUARTER},
            {QStringLiteral("half"), DurationType::V_HALF}, {QStringLiteral("whole"), DurationType::V_WHOLE},
            {QStringLiteral("breve"), DurationType::V_BREVE}
        };
        const auto duration = durations.constFind(value.toString());
        if (duration == durations.cend()) return false;
        if (kind == QStringLiteral("retime-selected-entry")) {
            if (!entry || (cursor.staffGroup() != StaffGroup::STANDARD && cursor.staffGroup() != StaffGroup::TAB)) return false;
            if (commit) retimeExplicitEntry(*entry, *undo, TDuration(duration.value()));
            return true;
        }
        if (!interaction->noteInput()) return false;
        const auto rest = choice.property(QStringLiteral("rest"));
        if (!rest.isUndefined() && !rest.isBool()) return false;
        if (rest.isUndefined()) return !commit || interaction->noteInput()->prepareDuration(duration.value());
        if (!noteEntry) return false;
        // The native by-note-name command changes only pending state and
        // normally clears rest mode. Restore the requested state explicitly.
        if (commit) {
            interaction->noteInput()->setDuration(duration.value());
            if (rest.isBool() && cursor.rest() != rest.toBool()) {
                interaction->noteInput()->toggleRest();
            }
        }
        return true;
    }
    if ((kind == QStringLiteral("toggle-pending-dots") || kind == QStringLiteral("toggle-pending-rest"))
        && value.isUndefined() && cursor.noteEntryMethod() == NoteEntryMethod::BY_NOTE_NAME) {
        if (!interaction->noteInput()) return false;
        if (commit) {
            if (kind == QStringLiteral("toggle-pending-dots")) interaction->noteInput()->toggleDots(1);
            else interaction->noteInput()->toggleRest();
        }
        return true;
    }
    if (kind == QStringLiteral("set-tab-input-string") && value.isNumber() && noteEntry
        && cursor.staffGroup() == StaffGroup::TAB && cursor.noteEntryMethod() == NoteEntryMethod::BY_NOTE_NAME) {
        const auto noteInput = interaction->noteInput();
        const int line = value.toInt();
        if (!noteInput || value.toNumber() != line || line < 0 || line > 127) return false;
        // An unavailable line must not fall through to the native fret shortcut.
        if (commit) noteInput->setTabInputString(line);
        return true;
    }
    if (kind == QStringLiteral("enter-fret") && value.isNumber() && cursor.staffGroup() == StaffGroup::TAB
        && cursor.noteEntryMethod() == NoteEntryMethod::BY_NOTE_NAME) {
        const int fret = value.toInt();
        const auto staffIndex = cursor.track() / VOICES;
        const auto* staff = score->staff(staffIndex);
        const auto* strings = staff && staff->part() ? staff->part()->stringData(cursor.tick(), staffIndex) : nullptr;
        if (value.toNumber() != fret || fret < 0 || fret > 127) return false;
        // An explicitly mapped fret outside this instrument's range is a
        // no-op. Do not replay the key as a native duration/tuplet command.
        if (!strings || fret > strings->frets() || cursor.string() < 0 || size_t(cursor.string()) >= strings->strings()
            || strings->getPitch(cursor.string(), fret, staff, cursor.tick()) < 0) return true;
        if (commit) interaction->addFret(fret);
        return true;
    }
    const bool pendingAccidental = kind == QStringLiteral("set-pending-accidental");
    if (value.isString() && ((pendingAccidental && cursor.staffGroup() == StaffGroup::STANDARD
        && cursor.noteEntryMethod() == NoteEntryMethod::BY_NOTE_NAME && interaction->noteInput())
        || (kind == QStringLiteral("set-accidental") && element && element->isNote()))) {
        const auto id = value.toString();
        static const auto types = QHash<QString, AccidentalType>{
            {QStringLiteral("double-flat"), AccidentalType::FLAT2}, {QStringLiteral("flat"), AccidentalType::FLAT},
            {QStringLiteral("natural"), AccidentalType::NATURAL}, {QStringLiteral("sharp"), AccidentalType::SHARP},
            {QStringLiteral("double-sharp"), AccidentalType::SHARP2}
        };
        if (!types.contains(id)) return false;
        if (commit) {
            if (pendingAccidental) interaction->noteInput()->setAccidental(types.value(id));
            else interaction->changeAccidental(types.value(id));
        }
        return true;
    }
    if (kind == QStringLiteral("clear-note-entry-selection") && value.isUndefined()
        && noteEntry && inputMethod == QStringLiteral("by-note-name") && staffGroup == QStringLiteral("standard")) {
        if (commit) {
            interaction->noteInput()->endNoteInput(true);
            interaction->clearSelection();
        }
        return true;
    }
    if (kind == QStringLiteral("navigate-note-selection") && value.isString()
        && noteEntry && inputMethod == QStringLiteral("by-note-name") && staffGroup == QStringLiteral("standard")) {
        const auto direction = value.toString();
        if (direction != QStringLiteral("up") && direction != QStringLiteral("down")) return false;
        // Hold the original selection at an unsupported boundary; never
        // fall through to the stock Ctrl+Arrow octave-transposition action.
        if (!commit || restrictedSelection || !entry || !element || entry->staffMove()
            || (!element->isNote() && element->type() != ElementType::REST)) return true;
        const bool up = direction == QStringLiteral("up");
        const auto* target = up ? Navigation::chordNoteAbove(score, element) : Navigation::chordNoteBelow(score, element);
        if (!target || target == element || (!target->isNote() && target->type() != ElementType::REST)
            || target->isMMRest() || !target->staff()) return true;
        const auto* targetStaffType = target->staff()->staffType(target->tick());
        if (!targetStaffType || targetStaffType->group() != StaffGroup::STANDARD) return true;
        const bool sameChord = target->isNote() && element->isNote() && toNote(target)->chord() == entry;
        const auto from = element->staffIdx(), to = target->staffIdx();
        const bool adjacentStaff = up ? to < from && from - to == 1 : from < to && to - from == 1;
        if (sameChord || adjacentStaff) {
            interaction->select(up ? mu::notation::SelectionTarget::UpNoteInChord : mu::notation::SelectionTarget::DownNoteInChord);
        }
        return true;
    }
    if (kind == QStringLiteral("spell-note-enharmonically") && value.isUndefined()
        && entry && element->isNote() && staffGroup == QStringLiteral("standard")) {
        if (commit) interaction->changeEnharmonicSpelling(false);
        return true;
    }
    if (kind == QStringLiteral("adjust-note-pitch") && value.isString() && element->isNote()) {
        const auto id = value.toString();
        const bool up = id.endsWith(QStringLiteral("-up"));
        const auto direction = up ? mu::notation::MoveDirection::Up : mu::notation::MoveDirection::Down;
        UpDownMode mode;
        if (id == QStringLiteral("chromatic-up") || id == QStringLiteral("chromatic-down")) mode = UpDownMode::CHROMATIC;
        else if (id == QStringLiteral("diatonic-up") || id == QStringLiteral("diatonic-down")) mode = UpDownMode::DIATONIC;
        else if (id == QStringLiteral("octave-up") || id == QStringLiteral("octave-down")) mode = UpDownMode::OCTAVE;
        else if (cursor.staffGroup() == StaffGroup::TAB
                 && (id == QStringLiteral("string-up") || id == QStringLiteral("string-down"))) mode = UpDownMode::OCTAVE;
        else return false;
        if (commit) interaction->movePitch(direction, mode);
        return true;
    }
    if (kind == QStringLiteral("set-stem-direction") && value.isString() && chord && chord->stem()) {
        const auto id = value.toString();
        auto direction = DirectionV::AUTO;
        if (id == QStringLiteral("up")) direction = DirectionV::UP;
        else if (id == QStringLiteral("down")) direction = DirectionV::DOWN;
        else if (id != QStringLiteral("auto")) return false;
        if (commit && direction != chord->stemDirection()) {
            undo->transaction(muse::TranslatableString("undoableAction", "Set stem direction"), [&](Transaction&) {
                chord->undoChangeProperty(Pid::STEM_DIRECTION, direction);
            });
        }
        return true;
    }
    if (kind == QStringLiteral("interval") && value.isNumber() && element->isNote()) {
        const int interval = value.toInt();
        if (value.toNumber() != interval || interval < -9 || interval == 0 || interval == -1 || interval > 9) return false;
        if (event.type() == QEvent::KeyPress && !event.isAutoRepeat()) interaction->addIntervalToSelectedNotes(interval);
        return true;
    }
    if (kind != QStringLiteral("bundle-action") || !value.isString()) return false;
    const QString codeText = value.toString();
    static const QRegularExpression safeCode(QStringLiteral("^[a-z][a-z0-9-]{0,63}$"));
    if (!safeCode.match(codeText).hasMatch()) return false;
    const auto code = codeText.toStdString();
    const auto manifest = m_extensions->manifest(m_uri);
    if (!manifest.isValid() || !m_extensions->isEnabled(m_uri)) return false;
    const auto offer = manifest.contributes.find("pointerDispatch");
    if (offer == manifest.contributes.end() || offer->second.size() > 32
        || !std::any_of(offer->second.begin(), offer->second.end(), [&](const auto& row) {
            return row.size() == 2 && row.contains("code") && row.contains("source")
                   && row.at("code").toString() == code && row.at("source").toQString() == m_script.toQString();
        })) return false;
    const auto action = manifest.action(code);
    if (!action.isValid() || action.showOnToolbar || action.showOnAppmenu || action.context != "ProjectOpened"
        || action.type != muse::extensions::ExtensionType::Macros) return false;
    const QFileInfo mf(manifest.path.toQString());
    const QFileInfo asset(action.path.toQString());
    const auto base = mf.dir().canonicalPath();
    if (base.isEmpty() || canonicalManifestBundle(manifest.path.toQString(), {base}) != base
        || !asset.isFile() || asset.suffix() != QStringLiteral("js")
        || asset.canonicalFilePath() != asset.absoluteFilePath()
        || !asset.canonicalFilePath().startsWith(base + QLatin1Char('/'))) return false;
    if (event.type() == QEvent::ShortcutOverride || event.isAutoRepeat()) return true;

    const std::weak_ptr<mu::project::IProjectSession> project = m_project;
    const std::weak_ptr<mu::notation::INotation> target = notation;
    const std::weak_ptr<muse::extensions::IExtensionsProvider> extensions = m_extensions;
    const auto uri = m_uri;
    const auto manifestPath = manifest.path;
    const auto actionPath = action.path;
    const auto revision = undo->currentStateIndex();
    const auto cursorRevision = cursor.cursorRevision();
    const auto live = m_pointerLease;
    auto* item = m_view.asItem();
    QTimer::singleShot(0, item, [project, target, extensions, live, uri, manifestPath, actionPath,
                                revision, cursorRevision, code, element, item]() {
        const auto session = project.lock();
        const auto notation = target.lock();
        const auto source = extensions.lock();
        if (!session || !notation || !source || !live() || !item->hasActiveFocus()
            || session->currentNotation() != notation || !source->isEnabled(uri)) return;
        const auto currentManifest = source->manifest(uri);
        if (!currentManifest.isValid() || currentManifest.path != manifestPath
            || currentManifest.action(code).path != actionPath) return;
        const auto undo = notation->undoStack();
        const auto interaction = notation->interaction();
        const auto* score = notation->elements()->msScore();
        if (!undo || undo->isLocked() || undo->currentStateIndex() != revision || !score || score->readOnly()
            || score->undoStack()->hasActiveTransaction() || score->selection().isLocked() || !interaction
            || interaction->isTextEditingStarted() || interaction->isEditingElement()
            || interaction->isGripEditStarted() || interaction->isDragStarted()
            || score->inputState().cursorRevision() != cursorRevision || !score->inputState().noteEntryMode()
            || score->selection().isRange() || score->selection().elements().size() != 1
            || score->selection().elements().front() != element) return;
        source->perform(uri, code);
    });
    return true;
#else
    Q_UNUSED(event)
    return false;
#endif
}


bool ScriptedPointerTool::profileNativeInputKey(const QKeyEvent& event,
                                               const mu::notation::INotationPtr& notation,
                                               const QString& sequence)
{
    auto callback = m_callbacks.property(QStringLiteral("profileNativeInputKey"));
    if (!callback.isCallable()) return false;
    const auto* score = notation->elements()->msScore();
    const auto& cursor = score->inputState();
    const auto modifiers = event.modifiers();
    const QString key = event.key() == Qt::Key_Escape ? QStringLiteral("Escape")
                        : event.key() == Qt::Key_Return ? QStringLiteral("Return")
                        : event.key() == Qt::Key_Enter ? QStringLiteral("Enter")
                        : QKeySequence(QKeyCombination::fromCombined(event.key())).toString(QKeySequence::PortableText);
    const QVariantMap input{
        {"sequence", sequence}, {"key", key}, {"plain", modifiers == Qt::NoModifier
          || (event.key() == Qt::Key_Enter && modifiers == Qt::KeypadModifier)},
        {"keypad", modifiers.testFlag(Qt::KeypadModifier)}, {"repeat", event.isAutoRepeat()},
        {"phase", event.type() == QEvent::ShortcutOverride ? QStringLiteral("override") : QStringLiteral("press")},
        {"noteNameInput", cursor.usingNoteEntryMethod(mu::engraving::NoteEntryMethod::BY_NOTE_NAME)},
        {"regularStaff", cursor.staffGroup() == mu::engraving::StaffGroup::STANDARD},
        {"settings", m_profileSettings}
    };
    m_profileArticulation.enter(notation, event.type() == QEvent::KeyPress && !event.isAutoRepeat(),
        [this, notation](int id, const QString& file, const QString& title) {
            return deferInputArticulationChooser(notation, id, file, title);
        },
        [](const QString& name) -> QVariantMap {
            for (const auto& module : installedProductModules) {
                if (name == QString::fromLatin1(module.directory)) {
                    return ScopedBundleSettings(scopedBundleSettingsPath(module.storageId))
                        .read().value(QStringLiteral("value")).toMap();
                }
            }
            return {};
        });
    const auto answer = callback.call({m_profileArticulationApi, m_session->toScriptValue(input)});
    m_profileArticulation.leave();
    return answer.isBool() && answer.toBool();
}

bool ScriptedPointerTool::deferInputArticulationChooser(const mu::notation::INotationPtr& notation,
    int id, const QString& file, const QString& title)
{
    if (!notation || !m_pointerLease || !m_pointerLease() || file.isEmpty()
        || title.isEmpty() || title.size() > 160 || m_inputArticulationChooserLifetime) return false;
    const auto ctx = notation->iocContext();
    const auto interactive = ctx ? muse::modularity::ioc(ctx)->resolve<muse::IInteractive>("reprise_bridge") : nullptr;
    if (!interactive) return false;
    const auto manifest = m_extensions->manifest(m_uri);
    const QFileInfo mf(manifest.path.toQString());
    if (!manifest.isValid() || !mf.isFile() || mf.isSymLink()) return false;
    const auto directory = m_script.toQString().section(QLatin1Char('/'), 0, 0);
    const auto root = mf.dir().canonicalPath();
    if (root.isEmpty() || canonicalManifestBundle(manifest.path.toQString(), {root}) != root)
        return false;
    const auto asset = containedInstalledModuleAsset(root, directory + QLatin1Char('/') + file, QStringLiteral("qml"),
                                                      installedProductModules);
    if (!asset) return false;
    m_inputArticulationChooserLifetime = std::make_shared<int>(id);
    const std::weak_ptr<int> ticket = m_inputArticulationChooserLifetime;
    const std::weak_ptr<mu::notation::INotation> saved = notation;
    const auto storagePath = scopedBundleSettingsPath(asset->storageId.toStdString());
    const auto path = asset->canonicalPath;
    QTimer::singleShot(0, m_view.asItem(), [this, ticket, saved, id, storagePath, path, title, interactive]() {
        if (ticket.expired()) return;
        const auto notation = saved.lock();
        const auto interactiveContext = notation ? notation->interaction() : nullptr;
        const auto input = interactiveContext ? interactiveContext->noteInput() : nullptr;
        const auto valid = [&]() {
            return !ticket.expired() && notation && m_pointerLease && m_pointerLease()
                && m_project->currentNotation() == notation && m_view.notationInteraction() == interactiveContext
                && input && input->isNoteInputMode() && !interactiveContext->isTextEditingStarted();
        };
        QString value;
        if (valid() && QFileInfo(path).canonicalFilePath() == path) {
            ScopedInputArticulationChoice choice;
            const auto offer = ScopedEditorOffer::issue(QUrl::fromLocalFile(path), storagePath, title, &choice);
            if (!offer.isEmpty()) {
                muse::UriQuery query("muse://notation-plugins/bundle-editor");
                query.addParam("ticket", muse::Val(offer));
                const auto picked = interactive->openSync(query);
                ScopedEditorOffer::revoke(offer);
                if (picked.ret) value = choice.value();
            }
        }
        // openSync can pump focus, preset and project changes. Verify the
        // weak owner token again before touching the scripting session.
        if (ticket.expired()) return;
        const auto stillValid = valid();
        m_inputArticulationChooserLifetime.reset();
        if (!m_session || !m_extensions->isEnabled(m_uri)) return;
        auto callback = m_callbacks.property(QStringLiteral("profileNativeInputChoice"));
        if (!callback.isCallable()) return;
        m_profileArticulation.enter(notation, stillValid && !value.isEmpty());
        callback.call({m_profileArticulationApi, QJSValue(id), QJSValue(stillValid ? value : QString())});
        m_profileArticulation.leave();
    });
    return true;
}

bool ScriptedPointerTool::profileNoteKey(const QKeyEvent& event, bool allowCursorTarget)
{
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    using namespace mu::engraving;
    if ((event.type() != QEvent::ShortcutOverride && event.type() != QEvent::KeyPress)
        || !m_pointerLease || !m_pointerLease()) return false;
    const auto modifiers = event.modifiers();
    const auto sequence = portableScopedShortcut(event.key(), modifiers);
    // Escape only cancels an already-armed workflow. A true left Alt chord
    // can be offered to the workflow; AltGr must stay with native text input.
    QString inputSequence = sequence;
    if (inputSequence.isEmpty() && event.key() == Qt::Key_Escape && modifiers == Qt::NoModifier)
        inputSequence = QStringLiteral("Esc");
    if (inputSequence.isEmpty() && event.key() >= Qt::Key_A && event.key() <= Qt::Key_Z
        && modifiers == (Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier)
        && currentEventLeftAltWithoutRightAlt()) {
        inputSequence = QKeySequence(event.keyCombination()).toString(QKeySequence::PortableText);
    }
    if (inputSequence.isEmpty()) return false;
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || !interaction || notation->interaction() != interaction || !m_view.asItem()->hasActiveFocus()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) return false;
    const auto ctx = notation->iocContext();
    const auto playback = ctx ? muse::modularity::ioc(ctx)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    if (!playback || playback->isPlaying()) return false;
    const auto undo = notation->undoStack();
    auto* score = notation->elements()->msScore();
    if (!score || !undo || undo->isLocked() || score->readOnly() || score->undoStack()->hasActiveTransaction()
        || score->selection().isLocked()) return false;
    const auto registry = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
    if (!registry || !ensureSession()) return false;
    auto callback = m_callbacks.property(QStringLiteral("profileNoteKey"));
    if (!callback.isCallable()) return false;
    const auto key = QKeySequence::fromString(inputSequence, QKeySequence::PortableText);
    // Do not make a native multi-stroke binding impossible to complete.
    for (const auto& shortcut : registry->shortcuts()) {
        for (const auto& binding : shortcut.sequences) {
            if (binding.find(',') != std::string::npos
                && key.matches(QKeySequence::fromString(QString::fromStdString(binding), QKeySequence::PortableText))
                == QKeySequence::PartialMatch) return false;
        }
    }
    if (!allowCursorTarget && m_view.isNoteEnterMode() && !score->selection().isRange()
        && profileNativeInputKey(event, notation, inputSequence)) return true;
    if (sequence.isEmpty()) return false;
    const QVariantMap input{{"sequence", sequence},
                            {"phase", event.type() == QEvent::ShortcutOverride ? QStringLiteral("override") : QStringLiteral("press")},
                            {"repeat", event.isAutoRepeat()}, {"noteEntry", m_view.isNoteEnterMode()},
                            {"cursorTarget", allowCursorTarget}, {"settings", m_profileSettings}};
    const auto requested = callback.call({m_session->toScriptValue(input)});
    if (requested.isError()) return false;
    if (requested.isBool()) return requested.toBool();
    if (!requested.isString() || requested.toString() != QStringLiteral("toggle-accidental-parentheses")
        || score->selection().isRange()) return false;
    const auto& selected = score->selection().elements();
    if (selected.size() > 1) return false;
    Note* note = selected.size() == 1 && selected.front()->isNote() ? toNote(selected.front()) : nullptr;
    if (allowCursorTarget && m_view.isNoteEnterMode()) {
        auto* entry = score->inputState().cr();
        if (!entry || !entry->isChord() || entry->track() != score->inputState().track()) return false;
        auto* chord = toChord(entry);
        if (!note || note->chord() != chord) note = chord->notes().size() == 1 ? chord->notes().front() : nullptr;
    }
    const auto* staff = note ? note->staff() : nullptr;
    if (!note || !staff || note->links() || staff->staffList().size() != 1
        || staff->staffType(note->tick())->group() != StaffGroup::STANDARD) return false;
    auto* accidental = note->accidental();
    if (accidental && !accidental->visible()) return false;
    const int tpc = note->tpc();
    if (!accidental && !tpcIsValid(tpc)) return false;
    const auto alter = accidental ? AccidentalVal::NATURAL : tpc2alter(tpc);
    if (!accidental && (alter < AccidentalVal::FLAT2 || alter > AccidentalVal::SHARP2)) return false;
    if (event.type() == QEvent::ShortcutOverride || event.isAutoRepeat()) return true;

    undo->transaction(muse::TranslatableString("undoableAction", "Toggle accidental parentheses"), [&](Transaction&) {
        if (accidental) {
            const auto bracket = accidental->bracket() == AccidentalBracket::PARENTHESIS
                                 ? AccidentalBracket::NONE : AccidentalBracket::PARENTHESIS;
            accidental->undoChangeProperty(Pid::ACCIDENTAL_BRACKET, int(bracket), PropertyFlags::NOSTYLE);
        } else {
            auto* courtesy = Factory::createAccidental(note);
            courtesy->setAccidentalType(Accidental::value2subtype(alter));
            courtesy->setRole(AccidentalRole::USER);
            courtesy->setBracket(AccidentalBracket::PARENTHESIS);
            score->undoAddElement(courtesy);
        }
    });
    return true;
#else
    Q_UNUSED(event)
    Q_UNUSED(allowCursorTarget)
    return false;
#endif
}

bool ScriptedPointerTool::profileSelectionActivation(const QKeyEvent& event)
{
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    if ((event.type() != QEvent::ShortcutOverride && event.type() != QEvent::KeyPress)
        || (event.modifiers() & ~Qt::KeyboardModifiers(Qt::KeypadModifier)) != Qt::NoModifier
        || !m_pointerLease || !m_pointerLease() || QGuiApplication::modalWindow()) return false;
    const auto* view = m_view.asItem();
    const auto notation = m_project ? m_project->currentNotation() : nullptr;
    auto* score = pointerSelectionScore(notation, m_view);
    if (!view || !view->hasActiveFocus() || !score || !score->selection().isSingle()) return false;
    const auto interaction = notation->interaction();
    if (interaction->isEditingElement()) return false;
    auto* selected = score->selection().elements().front();
    if (!selected || !selected->visible() || !selected->selectable() || selected->score() != score) return false;

    const auto registry = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
    if (!registry) return false;
    const auto key = static_cast<Qt::Key>(event.key());
    const QKeySequence physical(event.keyCombination());
    const QKeySequence base(key);
    const auto sequence = physical.toString(QKeySequence::PortableText);
    const auto plainSequence = base.toString(QKeySequence::PortableText);
    auto exact = registry->shortcutsForSequence(plainSequence.toStdString());
    if (physical != base) {
        const auto keypad = registry->shortcutsForSequence(sequence.toStdString());
        exact.insert(exact.end(), keypad.begin(), keypad.end());
    }
    if (!scopedSelectionActivationBinding(exact, registry->shortcuts(), physical, base) || !ensureSession()) return false;
    auto callback = m_callbacks.property(QStringLiteral("profileSelectionActivation"));
    if (!callback.isCallable()) return false;
    const QVariantMap input{{"type", QString::fromLatin1(selected->typeName())},
                            {"physical", sequence}, {"base", plainSequence}, {"settings", m_profileSettings}};
    const auto answer = callback.call({m_session->toScriptValue(input)});
    if (!answer.isObject() || answer.isError()) return false;
    const auto kind = answer.property(QStringLiteral("kind")).toString();
    const bool execute = event.type() == QEvent::KeyPress && !event.isAutoRepeat();
    if (kind == QStringLiteral("dispatch-selection"))
        return deferProfileSelectionAction(answer.property(QStringLiteral("code")).toString(), execute);
    if (kind != QStringLiteral("start-note-input")) return false;
    using namespace mu::engraving;
    auto* note = selected->isNote() ? toNote(selected) : selected->isChord() ? toChord(selected)->upNote() : nullptr;
    const auto inputMethod = interaction->noteInput();
    if (!note || !note->part() || note->part()->isSharedPart() || !inputMethod || inputMethod->isNoteInputMode()) return false;
    if (execute && interaction->select({note}, SelectType::SINGLE, 0).success()) {
        inputMethod->startNoteInput(mu::notation::NoteInputMethod::BY_NOTE_NAME, true);
    }
    return true;
#else
    Q_UNUSED(event)
    return false;
#endif
}

bool ScriptedPointerTool::admitsProfilePlaybackKey(const QKeyEvent& event)
{
    if (!m_pointerLease || (!m_session && !ensureSession())) return false;
    return std::find(m_profilePlaybackKeys.cbegin(), m_profilePlaybackKeys.cend(), event.key())
           != m_profilePlaybackKeys.cend();
}

bool ScriptedPointerTool::profileAuditionKey(const QKeyEvent& event)
{
    if (!m_view.isNoteEnterMode()) return false;
    const auto type = event.type();
    if (event.key() == Qt::Key_Escape || type == QEvent::KeyRelease) {
        return isProfileAuditionTracking() && profileKey(event, true);
    }
    return (type == QEvent::KeyPress || type == QEvent::ShortcutOverride)
           && admitsProfilePlaybackKey(event) && profileKey(event, true);
}

bool ScriptedPointerTool::profileKey(const QKeyEvent& event, bool noteEntryAudition)
{
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
    if (!noteEntryAudition && m_pointerLease && (m_session || ensureSession())
        && std::find(m_profileSelectionActivationKeys.cbegin(), m_profileSelectionActivationKeys.cend(), event.key())
           != m_profileSelectionActivationKeys.cend()) {
        return profileSelectionActivation(event);
    }
    if (event.key() != Qt::Key_Escape && !admitsProfilePlaybackKey(event)) return false;
    if (!m_pointerLease || !m_pointerLease()) { resetInputState(); return false; }
    const auto notation = m_project->currentNotation();
    const auto interaction = m_view.notationInteraction();
    if (!notation || notation->interaction() != interaction || !interaction || !m_view.asItem()->hasActiveFocus()
        || (m_view.isNoteEnterMode() && !noteEntryAudition) || QGuiApplication::modalWindow()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        resetInputState();
        return false;
    }
    const auto ctx = notation->iocContext();
    const auto playback = ctx ? muse::modularity::ioc(ctx)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    auto* global = muse::modularity::globalIoc();
    const auto registry = global->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
    if (!registry || !playback || !playback->isPlaybackInited() || !ensureSession()) return false;
    const auto modifiers = profileModifiers(event.modifiers());
    const bool release = event.type() == QEvent::KeyRelease;
    const QString phase = event.type() == QEvent::ShortcutOverride ? QStringLiteral("override")
                        : release ? QStringLiteral("release") : QStringLiteral("press");
    const auto key = event.key() == Qt::Key_Escape ? QStringLiteral("Escape")
                     : portableScopedShortcut(event.key(), Qt::NoModifier);
    const auto sequence = portableScopedShortcut(event.key(), event.modifiers());
    const QVariantMap offer{{"key",key}, {"physical",sequence}, {"phase",phase},
                            {"modifiers",modifiers}, {"noteEntry",noteEntryAudition}};
    auto binding = m_callbacks.property(QStringLiteral("profilePlaybackBinding"));
    const auto proposed = binding.isCallable() ? binding.call({m_session->toScriptValue(offer)}) : QJSValue();
    std::optional<std::string> fallback;
    QString safeName;
    if (proposed.isString() && !sequence.isEmpty()) {
        // These are the only native transport operations this capability may replay.
        // Which physical sequence requests one of them is entirely script policy.
        const auto name = proposed.toString();
        using namespace mu::playback;
        std::optional<std::string> required;
        if (name.isEmpty()) required = std::string();
        else if (name == QStringLiteral("play")) required = PLAY_TOGGLE_COMMAND.toString();
        else if (name == QStringLiteral("play-selection")) required = PLAY_SELECTION_COMMAND.toString();
        else if (name == QStringLiteral("pause-and-select")) required = PAUSE_AND_SELECT_COMMAND.toString();
        if (required) {
            fallback = scopedNativeFallback(registry->shortcutsForSequence(sequence.toStdString()), *required, "NOTATION_TEXT_EDITING");
            if (fallback) {
                const auto physicalSequence = QKeySequence::fromString(sequence, QKeySequence::PortableText);
                for (const auto& shortcut : registry->shortcuts()) {
                    for (const auto& candidate : shortcut.sequences) {
                        if (candidate.find(',') == std::string::npos) continue;
                        const auto prefix = QKeySequence::fromString(QString::fromStdString(candidate), QKeySequence::PortableText);
                        if (physicalSequence.matches(prefix) == QKeySequence::PartialMatch) {
                            fallback.reset();
                            break;
                        }
                    }
                    if (!fallback) break;
                }
            }
            safeName = name;
        }
    }
    const auto nativeBinding = fallback && !fallback->empty() ? safeName : QString();
    const QVariantMap input{{"active",true}, {"key",key},
        {"phase",phase}, {"modifiers",modifiers}, {"repeat",event.isAutoRepeat()}, {"blocked",!fallback || !playback->isPlayAllowed()},
        {"playing",playback->isPlaying()}, {"nativeFallback",nativeBinding}, {"noteEntry",noteEntryAudition}};
    auto callback = m_callbacks.property(QStringLiteral("profileKey"));
    if (!callback.isCallable()) return false;
    const auto answer = callback.call({m_hostApi, m_session->toScriptValue(input)});
    if (answer.isError()) { resetInputState(); m_loadFailed = true; return false; }
    const auto consume = answer.property(QStringLiteral("consume"));
    if (!consume.isBool() || !consume.toBool()) return false;
    if (event.type() != QEvent::ShortcutOverride) {
        const auto trackPointer = answer.property(QStringLiteral("trackPointer"));
        if (trackPointer.isBool() && trackPointer.toBool()) {
            if (!m_profilePointerTimer.isActive()) {
                if (!m_profilePointerTimerConnected) {
                    QObject::connect(&m_profilePointerTimer, &QTimer::timeout, &m_profilePointerTimer,
                                     [this]() { sampleProfilePointer(); });
                    m_profilePointerTimerConnected = true;
                }
                m_profilePointerTimer.start(32);
                sampleProfilePointer();
            }
        } else {
            m_profilePointerTimer.stop();
            m_host.stopHeldAudition();
        }
    }
    const auto request = answer.property(QStringLiteral("fallback"));
    if (!noteEntryAudition && event.key() != Qt::Key_Escape && release && request.isString() && !nativeBinding.isEmpty()
        && request.toString() == nativeBinding && m_pointerLease()
        && m_project->currentNotation() == notation && m_view.asItem()->hasActiveFocus()) {
        if (nativeBinding == QStringLiteral("play")) playback->togglePlay();
        else if (nativeBinding == QStringLiteral("play-selection")) playback->playFromSelection(false);
        else if (nativeBinding == QStringLiteral("pause-and-select")) playback->pause(true);
    }
    return true;
#else
    Q_UNUSED(event)
    Q_UNUSED(noteEntryAudition)
    return false;
#endif
}

void ScriptedPointerTool::sampleProfilePointer()
{
    const auto notation = m_project ? m_project->currentNotation() : nullptr;
    const auto interaction = m_view.notationInteraction();
    const auto* item = m_view.asItem();
    if (!m_profilePointerTimer.isActive() || !m_pointerLease || !m_pointerLease() || !m_session
        || !notation || notation->interaction() != interaction || !interaction || !item
        || !item->hasActiveFocus() || !item->isVisible() || QGuiApplication::modalWindow()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        resetInputState();
        return;
    }
    auto callback = m_callbacks.property(QStringLiteral("profilePointerPosition"));
    if (!callback.isCallable()) {
        m_host.stopHeldAudition();
        m_profilePointerTimer.stop();
        return;
    }
    // A profile may observe an otherwise idle pointer without intercepting
    // native hover or overlapping a captured mouse gesture.
    if (QGuiApplication::mouseButtons() != Qt::NoButton) return;
    const auto global = QCursor::pos();
    const auto position = item->mapFromGlobal(global);
    const bool inside = item->window() && QGuiApplication::topLevelAt(global) == item->window()
                        && item->contains(position);
    const QVariantMap sample{{"inside", inside}, {"x", position.x()}, {"y", position.y()},
                             {"modifiers", profileModifiers(QGuiApplication::queryKeyboardModifiers())}};
    if (inside) m_host.open(notation);
    const auto result = callback.call({m_hostApi, m_session->toScriptValue(sample)});
    if (inside) m_host.clear();
    if (result.isError()) {
        resetInputState();
        m_loadFailed = true;
    }
}

std::vector<muse::RectF> ScriptedPointerTool::renderInputOverlay(const mu::notation::NoteInputOverlayGeometry& g)
{
    if (!QThread::isMainThread()) return {};
    if (!m_extensions->isEnabled(m_uri) || !m_view.isNoteEnterMode() || !m_session || m_loadFailed) return {};
    auto callback = m_callbacks.property(QStringLiteral("inputOverlay"));
    if (!callback.isCallable()) return {};
    const auto result = callback.call({m_session->toScriptValue(QVariantMap{
        {"entryX", g.entry.center().x()}, {"entryTop", g.entry.top()}, {"entryHeight", g.entry.height()},
        {"measureLeft", g.measureLeft}, {"measureWidth", g.measureWidth}, {"staffSpace", g.staffSpace},
        {"referencePitchY", g.referencePitchY}, {"diatonicStepHeight", g.diatonicStepHeight}
    })});
    if (result.isError() || !result.isArray()) return {};
    const int size = result.property(QStringLiteral("length")).toInt();
    if (size <= 0 || size > 32) return {};
    const double margin = 32 * g.staffSpace;
    std::vector<muse::RectF> marks;
    marks.reserve(size);
    for (int i = 0; i < size; ++i) {
        const auto row = result.property(i);
        if (!row.isArray() || row.property(QStringLiteral("length")).toInt() != 4) return {};
        double v[4];
        for (int j = 0; j < 4; ++j) {
            const auto part = row.property(j);
            if (!part.isNumber() || !qIsFinite(part.toNumber())) return {};
            v[j] = part.toNumber();
        }
        if (v[2] <= 0 || v[3] <= 0 || v[0] < g.measureLeft - margin
            || v[0] + v[2] > g.measureLeft + g.measureWidth + margin
            || v[1] < g.entry.top() - margin || v[1] + v[3] > g.entry.bottom() + margin) return {};
        marks.emplace_back(v[0], v[1], v[2], v[3]);
    }
    return marks;
}

bool ScriptedPointerTool::allowsPointerInNoteInput() const
{
    if (!m_session || m_loadFailed || !m_extensions->isEnabled(m_uri) || ownsScopedInputDialog()) return false;
    const auto enabled = m_callbacks.property(QStringLiteral("pointerInNoteInput"));
    return enabled.isBool() && enabled.toBool();
}

bool ScriptedPointerTool::useCursorOnlyPointerInNoteInput()
{
    if (m_inputSource == ScriptInputSource::Pointer || !ensureSession() || !allowsPointerInNoteInput()) return false;
    const auto policy = m_callbacks.property(QStringLiteral("noteInputPointerPolicy"));
    return policy.isString() && policy.toString() == QStringLiteral("cursor-only");
}

bool ScriptedPointerTool::rhythmicKey(const QKeyEvent& event)
{
    if (event.type() == QEvent::KeyPress && !event.isAutoRepeat() && !m_rhythmicDialogActive) {
        m_rhythmicOfferLifetime.reset();
    }
    // Escape is always a native safety cancellation. The active extension
    // declares additional physical keys that cancel its fixed-duration latch.
    if (event.key() == Qt::Key_Escape
        || (m_fixedMidiTimer.isActive()
            && std::find(m_fixedMidiCancelKeys.cbegin(), m_fixedMidiCancelKeys.cend(), event.key()) != m_fixedMidiCancelKeys.cend())) {
        stopFixedMidi();
    }
    const auto input = normalizeRhythmicKeyEvent(event);
    if (!input) {
        return false;
    }
    const auto& value = input->logical;
    const bool heldMode = m_inputSource == ScriptInputSource::PhysicalMidiRhythm;

    const auto notation = m_project->currentNotation();
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
    std::shared_ptr<muse::midi::IMidiInPort> port;
    std::optional<muse::midi::MidiPortHeldSnapshot> held;
    if (heldMode) {
        const auto context = notation ? notation->iocContext() : nullptr;
        const auto remote = context ? muse::modularity::ioc(context)->resolve<muse::midiremote::IMidiRemote>("reprise_bridge") : nullptr;
        const auto configuration = muse::modularity::globalIoc()->resolve<mu::notation::INotationConfiguration>("reprise_bridge");
        if (configuration && configuration->isMidiInputEnabled() && !configuration->midiUseWrittenPitch().val
            && remote && !remote->isSettingMode()) {
            const auto& mappings = remote->midiMappings();
            if (std::none_of(mappings.cbegin(), mappings.cend(), [](const auto& mapping) {
                return mapping.isValid() && mapping.event.type == muse::midiremote::RemoteEventType::Note;
            })) {
                port = muse::modularity::globalIoc()->resolve<muse::midi::IMidiInPort>("reprise_bridge");
                held = port ? port->heldPortSnapshot() : std::nullopt;
            }
        }
    }
#else
    if (heldMode) return false;
#endif
    if (m_inputObservation.rebind(notation)) {
        m_inputLifetime.invalidate();
        auto interaction = notation->interaction();
        const auto undo = notation->undoStack();
        if (interaction && interaction->noteInput() && undo) {
            const auto noteInput = interaction->noteInput();
            m_inputObservation.add(noteInput->stateChanged());
            m_inputObservation.add(noteInput->noteInputStarted());
            m_inputObservation.add(noteInput->noteInputEnded());
            m_inputObservation.add(interaction->selectionChanged());
            m_inputObservation.add(undo->changesChannel());
            m_inputObservation.add(undo->undoRedoNotification());
        } else {
            m_inputObservation.rebind({});
            return false;
        }
    }
    const auto epoch = m_inputEpoch.snapshot();
    const auto lifetime = m_inputLifetime.snapshot();
    const auto resolveCurrent = [this, notation, lifetime]() -> mu::engraving::leasedinput::Target {
        if (!m_inputLifetime.matches(lifetime)) return {};
        const auto interaction = m_view.notationInteraction();
        if (!notation || notation != m_project->currentNotation() || !interaction || notation->interaction() != interaction
            || !m_extensions->isEnabled(m_uri) || !m_view.asItem()->hasActiveFocus() || !m_view.isNoteEnterMode()
            || QGuiApplication::modalWindow() || interaction->isTextEditingStarted() || interaction->isEditingElement()
            || interaction->isGripEditStarted() || interaction->isDragStarted()) {
            return {};
        }
        const auto undo = notation->undoStack();
        auto* score = notation->elements()->msScore();
        if (!undo || undo->isLocked() || !score || !score->isMaster()) return {};
        const auto& input = score->inputState();
        if (!input.cursorRevision() || !score->undoStack()->editRevision() || score->undoStack()->hasActiveTransaction()) return {};
        return { static_cast<mu::engraving::MasterScore*>(score), input.tick(), input.track(),
                 score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };

    const auto resolve = [this, resolveCurrent, epoch]() -> mu::engraving::leasedinput::Target {
        return m_inputEpoch.matches(epoch) ? resolveCurrent() : mu::engraving::leasedinput::Target {};
    };
    const auto generationFor = [this, lifetime](const mu::engraving::leasedinput::Target& target) {
        return QStringLiteral("%1:%2:%3:%4")
            .arg(lifetime).arg(m_inputEpoch.snapshot()).arg(target.cursorRevision).arg(target.revision);
    };
    RhythmicInputScope scope(resolve, heldMode ? mu::notation::NoteInputMethod::BY_DURATION
                                                 : mu::notation::NoteInputMethod::BY_NOTE_NAME);
    const auto token = scope.cursorToken();
    if (token.isEmpty() || !ensureSession()) return false;
    auto callback = m_callbacks.property(QStringLiteral("rhythmKey"));
    if (!callback.isCallable()) return false;

    const bool canRequest = event.type() == QEvent::KeyPress && !value.repeat;
    auto wantsState = m_callbacks.property(QStringLiteral("usesScopedKeyboardState"));
    QVariantMap snapshot;
    const auto before = resolve();
    if (wantsState.isBool() && wantsState.toBool()) {
        const auto& target = before;
        if (!target.score) return false;
        snapshot.insert(QStringLiteral("ctrl"), event.modifiers().testFlag(Qt::ControlModifier));
        snapshot.insert(QStringLiteral("shift"), event.modifiers().testFlag(Qt::ShiftModifier));
        snapshot.insert(QStringLiteral("alternateModifier"),
                        bool(event.modifiers() & (Qt::AltModifier | Qt::MetaModifier | Qt::GroupSwitchModifier)));
        if (!value.keypad && event.nativeVirtualKey() >= '0' && event.nativeVirtualKey() <= '9') {
            snapshot.insert(QStringLiteral("rowDigit"), QString(QChar(static_cast<ushort>(event.nativeVirtualKey()))));
            if (const auto digit = currentLayoutShiftedRowDigit(L'/')) {
                snapshot.insert(QStringLiteral("shiftedSlashRowDigit"), QString(QChar(static_cast<ushort>(*digit))));
            }
        }
#ifdef MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW
        // A bundled rhythmic policy can request displacement of one specific
        // stock command. Recompute the decision for each dispatched phase.
        const auto portable = portableScopedShortcut(event.key(), event.modifiers() | (value.keypad ? Qt::KeypadModifier : Qt::NoModifier));
        const auto claims = m_callbacks.property(QStringLiteral("scopedRhythmicNativeOverrides"));
        const auto claim = !portable.isEmpty() && claims.isObject() && !claims.isArray()
                           ? claims.property(portable) : QJSValue();
        const bool allowUnbound = claim.isObject() && !claim.isArray()
                                  && claim.property(QStringLiteral("allowUnbound")).isBool()
                                  && claim.property(QStringLiteral("allowUnbound")).toBool();
        const auto stockChoice = claim.isString() ? claim : claim.property(QStringLiteral("command"));
        if (stockChoice.isString()) {
            const auto stock = stockChoice.toString().toStdString();
            const auto key = QKeySequence::fromString(portable, QKeySequence::PortableText);
            const auto registry = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>("reprise_bridge");
            if (registry && !stock.empty() && key.count() == 1) {
                unsigned matches = 0;
                bool blocked = false;
                for (const auto& shortcut : registry->shortcutsForSequence(portable.toStdString())) {
                    if (shortcut.scope == "NOTATION_TEXT_EDITING") continue; // Excluded by resolve().
                    if (shortcut.scope != "NOTATION_SELECTION" || shortcut.command.toString() != stock) blocked = true;
                    else ++matches;
                }
                if (!blocked && (matches == 1 || (allowUnbound && matches == 0))) {
                    for (const auto& shortcut : registry->shortcuts()) {
                        if (shortcut.scope == "NOTATION_TEXT_EDITING") continue;
                        for (const auto& binding : shortcut.sequences) {
                            if (binding.find(',') != std::string::npos
                                && key.matches(QKeySequence::fromString(QString::fromStdString(binding), QKeySequence::PortableText))
                                   == QKeySequence::PartialMatch) blocked = true;
                        }
                    }
                    if (!blocked) snapshot.insert(QStringLiteral("nativeRhythmicOverride"), portable);
                }
            }
        }
#endif
        snapshot.insert(QStringLiteral("generation"), generationFor(target));
        snapshot.insert(QStringLiteral("navigationOnly"), scope.navigationOnly());
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
        snapshot.insert(QStringLiteral("heldMidiMode"), heldMode);
        if (held) {
            QVariantList pitches;
            for (int pitch = 0; pitch < 128; ++pitch) {
                unsigned velocity = 0;
                for (int channel = 0; channel < 16; ++channel) {
                    velocity = std::max(velocity, unsigned(held->velocities[channel * 128 + pitch]));
                }
                if (velocity) pitches.append(QVariantMap{{"pitch", pitch}, {"velocity", int(velocity)}});
            }
            snapshot.insert(QStringLiteral("heldMidiPitches"), pitches);
        }
#endif
        const auto* entry = target.score->inputState().cr();
        if (entry && !entry->isFullMeasureRest() && (entry->isChord() || entry->isRest())) {
            const auto nominal = mu::engraving::TDuration(entry->actualDurationType().type()).fraction();
            snapshot.insert(QStringLiteral("entryIsChord"), entry->isChord());
            snapshot.insert(QStringLiteral("entryIsRest"), entry->type() == mu::engraving::ElementType::REST);
            snapshot.insert(QStringLiteral("entryHasTuplet"), entry->tuplet() != nullptr);
            snapshot.insert(QStringLiteral("entryDots"), entry->actualDurationType().dots());
            snapshot.insert(QStringLiteral("entryBaseNumerator"), nominal.numerator());
            snapshot.insert(QStringLiteral("entryBaseDenominator"), nominal.denominator());
        }
        const auto appearance = scope.cursorAppearance();
        if (appearance.visible) snapshot.insert(QStringLiteral("entryVisible"), *appearance.visible);
        if (appearance.stemUp) snapshot.insert(QStringLiteral("entryStemUp"), *appearance.stemUp);
        snapshot.insert(QStringLiteral("canResetRestOffset"), appearance.canResetRestOffset);
        snapshot.insert(QStringLiteral("entryCanCycleSpelling"), appearance.canCycleNoteSpelling);
        if (appearance.noteTiedForward) snapshot.insert(QStringLiteral("entryTiedForward"), *appearance.noteTiedForward);
        if (const auto capsLock = currentEventCapsLock()) {
            snapshot.insert(QStringLiteral("windows"), true);
            snapshot.insert(QStringLiteral("capsLock"), *capsLock);
        }
    }
    const auto response = callback.call({ value.phase, value.key, value.plain, value.keypad, value.repeat, true,
                                          canRequest ? token : QString(), m_session->toScriptValue(m_host.storedSettings()),
                                          input->layoutBracket, m_session->toScriptValue(snapshot) });
    if (response.isError()) {
        LOGE() << "Notation rhythmic key callback failed: " << response.toString();
        m_loadFailed = true;
        return false;
    }
    if (!m_inputLifetime.matches(lifetime) || !m_inputEpoch.matches(epoch)) return false;
    if (canRequest && ((response.isBool() && response.toBool()) || response.isObject())) m_view.scheduleRedraw();
    // Handle a same-track navigation request even at the end boundary,
    // before admitting any MIDI or editable operation.
    if (canRequest && !input->layoutBracket) {
        if (const auto move = parseScopedEntryMove(response)) {
            if (move->token != token) return false;
            if (scope.moveEntry(move->token, move->direction) == RhythmicInputScope::EntryResult::Applied) stopFixedMidi();
            return true;
        }
    }
    if (scope.navigationOnly()) return !canRequest && response.isBool() && response.toBool();
    // Cursor navigation is independent from held-note admission and never
    // writes to the score. Validate it before MIDI-only write handling.
    if (canRequest) {
        if (const auto move = parseScopedMeasureMove(response)) {
            if (move->token != token || (input->layoutBracket && move->direction == RhythmicInputScope::MeasureDirection::Current)) return false;
            if (scope.moveMeasure(move->token, move->direction) == RhythmicInputScope::EntryResult::Applied) {
                stopFixedMidi(); // Never deliver a pending batch at the previous cursor.
            }
            return true;
        }
        if (!input->layoutBracket) {
            if (const auto move = parseScopedStaffMove(response)) {
                if (move->token != token) return false;
                if (scope.moveStaff(move->token, move->direction) == RhythmicInputScope::EntryResult::Applied) {
                    stopFixedMidi();
                }
                return true;
            }
            if (const auto note = parseScopedCursorNoteChange(response)) {
                if (note->token != token) return false;
                using Kind = ScopedCursorNoteChange::Kind;
                if (note->kind == Kind::CycleAlignedSpelling
                    && !snapshot.value(QStringLiteral("nativeRhythmicOverride")).isValid()) return false;
                const auto result = note->kind == Kind::CycleSpelling ? scope.cycleCursorNoteSpelling(note->token, note->enabled)
                                    : note->kind == Kind::CycleAlignedSpelling ? scope.cycleAlignedCursorNoteSpelling(note->token, note->displayedStep)
                                    : scope.setNextCursorNoteTie(note->token, note->enabled);
                if (result == RhythmicInputScope::EntryResult::Applied) stopFixedMidi();
                return true;
            }
            if (const auto pitch = parseScopedCursorChordPitchEdit(response)) {
                if (pitch->token != token) return false;
                if (scope.editCursorChordPitch(pitch->token, pitch->operation, pitch->displayedStep)
                    == RhythmicInputScope::EntryResult::Applied) stopFixedMidi();
                return true;
            }
            if (const auto rest = parseScopedCursorRestReplacement(response)) {
                if (rest->token != token) return false;
                if (scope.replaceCursorChordWithRest(rest->token, rest->mode) == RhythmicInputScope::EntryResult::Applied) {
                    stopFixedMidi();
                }
                return true;
            }
            if (const auto appearance = parseScopedAppearanceChange(response)) {
                if (appearance->token != token) return false;
                if (scope.setCursorAppearance(appearance->token, appearance->edit) == RhythmicInputScope::EntryResult::Applied) {
                    stopFixedMidi();
                }
                return true;
            }
        }
    }
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
    if (held && port->heldPortSnapshot() != held) return (response.isBool() && response.toBool()) || (canRequest && response.isObject());
    if (heldMode && (response.isBool() || !held)) return response.isBool() ? response.toBool() : response.isObject();
    if (heldMode && canRequest && held && response.isObject()) {
        if (response.property(QStringLiteral("kind")).toString() == QStringLiteral("latch-midi-duration")
            && response.property(QStringLiteral("token")).toString() == token) {
            stopFixedMidi();
            m_fixedMidiExpected = fixedMidiTarget();
            if (!m_fixedMidiExpected.score) return true;
            m_fixedMidiGeneration = held->generation;
            m_fixedMidiPanic = held->panicCount;
            m_fixedMidiSeen = held->onsetCount;
            m_fixedMidiClock.start();
            if (!m_fixedMidiTimerConnected) {
                m_fixedMidiTimerConnected = true;
                // Use the member timer as QObject context; destruction stops delivery.
                QObject::connect(&m_fixedMidiTimer, &QTimer::timeout, &m_fixedMidiTimer, [this]() { pollFixedMidi(); });
            }
            m_fixedMidiTimer.start(10);
            return true;
        }
        stopFixedMidi();
    }
#endif
    if (!canRequest) return response.isBool() && response.toBool();
    if (input->layoutBracket) return false; // Group symbols cannot issue score writes.
    if (const auto offer = parseScopedRhythmicInsertOffer(response)) {
        if (offer->request.token != token) return false;
        if (m_rhythmicOfferLifetime) return true;
        const auto context = notation->iocContext();
        const auto interactive = context ? muse::modularity::ioc(context)->resolve<muse::IInteractive>("reprise_bridge") : nullptr;
        const auto manifest = m_extensions->manifest(m_uri);
        const QFileInfo mf(manifest.path.toQString());
        const auto root = mf.dir().canonicalPath();
        if (!interactive || !manifest.isValid() || mf.isSymLink()
            || root.isEmpty() || canonicalManifestBundle(manifest.path.toQString(), {root}) != root) return true;
        const auto asset = containedAssetForInstalledEntry(root, QDir(root).filePath(m_script.toQString()),
                                                            offer->file, QStringLiteral("qml"), installedProductModules);
        if (!asset) return true;
        const auto entry = offer->request.entry;
        mu::engraving::leasedinput::ResolveTarget resolveOffer = resolve;
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
        if (heldMode) {
            // Held input is captured on the duration-key event; the dialog
            // never substitutes pitches from a later device state.
            if (!held || !port) return true;
            size_t i = 0;
            for (int pitch = 0; pitch < 128; ++pitch) {
                unsigned velocity = 0;
                for (int channel = 0; channel < 16; ++channel)
                    velocity = std::max(velocity, unsigned(held->velocities[channel * 128 + pitch]));
                if (!velocity) continue;
                if (i >= entry.notes.size()) return true;
                const auto& note = entry.notes[i++];
                if (note.displayedStep || note.concertPitch != pitch || note.velocity != int(velocity)) return true;
            }
            if (i != entry.notes.size()) return true;
            const auto stamp = heldMidiInsertionStamp(*held);
            const std::weak_ptr<muse::midi::IMidiInPort> capturedPort = port;
            resolveOffer = [this, resolve, stamp, capturedPort]() -> mu::engraving::leasedinput::Target {
                const auto target = resolve();
                if (!target.score || fixedMidiTarget().score != target.score) return {};
                const auto originPort = capturedPort.lock();
                const auto currentPort = muse::modularity::globalIoc()->resolve<muse::midi::IMidiInPort>("reprise_bridge");
                if (!originPort || currentPort != originPort) return {};
                const auto live = originPort->heldPortSnapshot();
                return live && stamp.permits(heldMidiInsertionStamp(*live)) ? target : mu::engraving::leasedinput::Target {};
            };
        }
#endif
        const auto previewFor = [before, resolve = resolveOffer, entry]() {
            QVariantMap summary;
            const auto next = previewRhythmicInsertBefore(before, resolve, entry.denominator, entry.dots, entry.notes);
            if (!next.isEmpty()) summary.insert(QStringLiteral("next"), next);
            const auto cascade = previewRhythmicInsertBefore(before, resolve, entry.denominator, entry.dots, entry.notes,
                                                                        RhythmicInsertSpill::ThroughOccupiedMeasures);
            if (!cascade.isEmpty()) summary.insert(QStringLiteral("cascade"), cascade);
            const auto trim = previewRhythmicInsertBefore(before, resolve, entry.denominator, entry.dots, entry.notes,
                                                          RhythmicInsertSpill::TruncateAtMeasureEnd);
            if (!trim.isEmpty()) summary.insert(QStringLiteral("trim"), trim);
            return summary;
        };
        if (previewFor().isEmpty()) return true;
        m_rhythmicOfferLifetime = std::make_shared<bool>(true);
        const std::weak_ptr<bool> pending = m_rhythmicOfferLifetime;
        const auto path = asset->canonicalPath;
        const auto storagePath = scopedBundleSettingsPath(asset->storageId.toStdString());
        QTimer::singleShot(0, m_view.asItem(), [this, pending, path, storagePath, title = offer->title,
                                               interactive, before, resolve = resolveOffer, entry, previewFor, notation]() {
            if (pending.expired()) return;
            const auto preview = previewFor();
            if (QFileInfo(path).canonicalFilePath() != path || preview.isEmpty()) {
                m_rhythmicOfferLifetime.reset();
                return;
            }
            ScopedEditPreview port(preview);
            const auto ticket = ScopedEditorOffer::issue(QUrl::fromLocalFile(path), storagePath, title, &port);
            if (ticket.isEmpty()) {
                m_rhythmicOfferLifetime.reset();
                return;
            }
            muse::UriQuery query("muse://notation-plugins/bundle-editor");
            query.addParam("ticket", muse::Val(ticket));
            m_rhythmicDialogActive = true;
            const auto result = interactive->openSync(query);
            ScopedEditorOffer::revoke(ticket);
            if (pending.expired()) return;
            m_rhythmicDialogActive = false;
            const auto choice = port.choice();
            if (!result.ret || choice.isEmpty()) {
                m_rhythmicOfferLifetime.reset();
                return;
            }
            // Let the modal return focus. Never force it back: selection,
            // cursor, score, view, or ownership changes simply cancel.
            const auto spill = choice == QStringLiteral("cascade") ? RhythmicInsertSpill::ThroughOccupiedMeasures
                               : choice == QStringLiteral("trim") ? RhythmicInsertSpill::TruncateAtMeasureEnd
                                                                  : RhythmicInsertSpill::NextEmptyMeasure;
            QTimer::singleShot(0, m_view.asItem(), [this, pending, before, resolve, entry, spill, notation]() {
                if (pending.expired()) return;
                m_rhythmicOfferLifetime.reset();
                if (applyRhythmicInsertBefore(before, resolve, entry.denominator, entry.dots, entry.notes, spill)
                    == mu::engraving::leasedinput::EntryResult::Applied) {
                    notation->interaction()->noteInput()->stateChanged().notify();
                }
            });
        });
        return true;
    }
    if (const auto edit = parseScopedEntryRetiming(response)) {
        if (edit->token != token) return false;
        if (edit->consumesRests) {
            scope.lengthenEntryOverRests(edit->token, edit->numerator, edit->denominator, edit->dots);
        } else {
            scope.shortenEntry(edit->token, edit->numerator, edit->denominator, edit->dots);
        }
        return true;
    }
    if (const auto accidental = parseScopedAccidentalChange(response)) {
        if (accidental->token != token) return false;
        scope.applyAccidental(accidental->token, accidental->edit);
        return true;
    }
    const auto request = parseScopedRhythmicRequest(response);
    if (!request || request->token != token) return false;

    // A valid mapped request claims the key even when the score guards refuse
    // its target. Do not replay that key through native entry/shortcuts.
    const auto outcome = scope.requestEntry(request->token, request->entry);
    auto receipt = m_callbacks.property(QStringLiteral("rhythmicEntryResult"));
    if (receipt.isCallable() && snapshot.contains(QStringLiteral("generation"))) {
        const auto after = resolveCurrent();
        // This receipt only advances the script's generation across exactly
        // this synchronous commit. Never suppress future native notifications
        // or rebase across another command, view, staff, or lease.
        const bool sameWrite = isOwnedRhythmicContinuation(before, after, request->entry, outcome)
                               && m_inputEpoch.snapshot();
        if (receipt.call({ token, snapshot.value(QStringLiteral("generation")).toString(),
                           sameWrite ? generationFor(after) : QString() }).isError()) {
            LOGE() << "Notation rhythmic entry result callback failed";
            resetInputState();
            m_loadFailed = true;
        }
    }
    return true;
}
mu::engraving::leasedinput::Target ScriptedPointerTool::fixedMidiTarget() const
{
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
    const auto notation = m_project ? m_project->currentNotation() : nullptr;
    const auto context = notation ? notation->iocContext() : nullptr;
    const auto interaction = m_view.notationInteraction();
    const auto configuration = muse::modularity::globalIoc()->resolve<mu::notation::INotationConfiguration>("reprise_bridge");
    const auto remote = context ? muse::modularity::ioc(context)->resolve<muse::midiremote::IMidiRemote>("reprise_bridge") : nullptr;
    if (!notation || !interaction || notation->interaction() != interaction || !m_extensions->isEnabled(m_uri)
        || !m_view.asItem()->hasActiveFocus() || !m_view.isNoteEnterMode() || QGuiApplication::modalWindow()
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted() || !configuration
        || !configuration->isMidiInputEnabled() || configuration->midiUseWrittenPitch().val
        || !remote || remote->isSettingMode()) return {};
    const auto& mappings = remote->midiMappings();
    if (std::any_of(mappings.cbegin(), mappings.cend(), [](const auto& mapping) {
        return mapping.isValid() && mapping.event.type == muse::midiremote::RemoteEventType::Note;
    })) return {};
    const auto playback = muse::modularity::ioc(context)->resolve<mu::playback::IPlaybackController>("reprise_bridge");
    if (playback && playback->isPlaying()) return {};
    const auto undo = notation->undoStack();
    auto* score = notation->elements()->msScore();
    if (!undo || undo->isLocked() || !score || !score->isMaster()) return {};
    const auto& input = score->inputState();
    if (input.noteEntryMethod() != mu::notation::NoteInputMethod::BY_DURATION || !input.cursorRevision()
        || !score->undoStack()->editRevision() || score->undoStack()->hasActiveTransaction()) return {};
    return {static_cast<mu::engraving::MasterScore*>(score), input.tick(), input.track(),
            score->undoStack()->editRevision(), undo, input.cursorRevision()};
#else
    return {};
#endif
}

void ScriptedPointerTool::stopFixedMidi()
{
    m_fixedMidiTimer.stop();
    m_fixedMidiExpected = {};
    m_fixedMidiPending = false;
}

void ScriptedPointerTool::pollFixedMidi()
{
#ifdef MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW
    const auto before = fixedMidiTarget();
    const auto& expected = m_fixedMidiExpected;
    if (!before.score || before.score != expected.score || before.track != expected.track || before.tick != expected.tick
        || before.revision != expected.revision || before.notationUndo != expected.notationUndo
        || before.cursorRevision != expected.cursorRevision || !m_session || m_loadFailed) {
        stopFixedMidi();
        return;
    }
    const auto port = muse::modularity::globalIoc()->resolve<muse::midi::IMidiInPort>("reprise_bridge");
    const auto current = port ? port->heldPortSnapshot() : std::nullopt;
    if (!current || current->generation != m_fixedMidiGeneration || current->panicCount != m_fixedMidiPanic
        || current->onsetCount < m_fixedMidiSeen
        || current->onsetCount - m_fixedMidiSeen > muse::midi::MidiPortHeldSnapshot::MAX_ONSETS) {
        stopFixedMidi();
        return;
    }
    if (current->onsetCount == m_fixedMidiSeen && !m_fixedMidiPending) return;
    QVariantList presses;
    while (m_fixedMidiSeen < current->onsetCount) {
        const auto ordinal = ++m_fixedMidiSeen;
        const auto& item = current->onsets[(ordinal - 1) % current->MAX_ONSETS];
        if (item.ordinal != ordinal) { stopFixedMidi(); return; }
        presses.append(QVariantMap{{"channel", int(item.channel)}, {"pitch", int(item.pitch)},
                                   {"velocity", int(item.velocity)}, {"tick", double(item.tick)}});
    }
    RhythmicInputScope scope([this]() { return fixedMidiTarget(); }, mu::notation::NoteInputMethod::BY_DURATION);
    const auto token = scope.cursorToken();
    auto consumer = m_callbacks.property(QStringLiteral("fixedMidiBatch"));
    if (token.isEmpty() || !consumer.isCallable()) { stopFixedMidi(); return; }
    const auto result = consumer.call({m_session->toScriptValue(presses), int(m_fixedMidiClock.elapsed()), token});
    if (result.isError()) { stopFixedMidi(); m_loadFailed = true; return; }
    if (!m_fixedMidiTimer.isActive()) return;
    m_fixedMidiPending = !result.isBool() || result.toBool();
    const auto request = parseScopedRhythmicRequest(result);
    if (!request || request->token != token) return;
    const auto stillConnected = port->heldPortSnapshot();
    if (!stillConnected || stillConnected->generation != m_fixedMidiGeneration || stillConnected->panicCount != m_fixedMidiPanic) {
        stopFixedMidi();
        return;
    }
    const auto resultCode = scope.requestEntry(request->token, request->entry);
    const auto after = fixedMidiTarget();
    if (isOwnedRhythmicContinuation(before, after, request->entry, resultCode)) m_fixedMidiExpected = after;
    else if (resultCode != RhythmicInputScope::EntryResult::Unchanged) stopFixedMidi();
#endif
}

void ScriptedPointerTool::resetInputState()
{
    if (m_entryDragTracking) m_host.cancelVerticalNoteDrag();
    m_entryDragTracking = false;
    m_entryDragMoved = false;
    m_entryDragRetime = false;
    m_entryRemoveChordNote = false;
    m_entryReplacePitch = false;
    m_entryAuditionChangedPitch = false;
    clearHover();
    m_hoverPolicy.reset();
    m_completedFilteredClick = false;
    m_filteredClickContinuation = false;
    m_profilePointerTimer.stop();
    m_host.stopHeldAudition();
    m_inputArticulationChooserLifetime.reset();
    m_rhythmicOfferLifetime.reset();
    m_rhythmicDialogActive = false;
    m_profileArticulation.reset();
    m_selectedTabFretting.reset();
    m_pointerTupletOptions.reset();
    m_graceEntryOptions.reset();
    stopFixedMidi();
    m_actionTicket.reset();
    m_inputLifetime.invalidate();
    m_inputEpoch.invalidate();
    m_host.clearChordAnchor();
    m_host.discardRememberedMeasureInterval();
    m_lastPlainPress.reset();
    if (!m_session || m_loadFailed || !m_extensions->isEnabled(m_uri)) {
        return;
    }
    auto callback = m_callbacks.property(QStringLiteral("inputReset"));
    if (callback.isCallable() && callback.call().isError()) {
        m_loadFailed = true;
    }
}

void ScriptedPointerTool::enableProfileGestures(std::function<bool()> live)
{
    m_pointerLease = std::move(live);
    if (m_project) {
        m_project->currentNotationChanged().onNotify(this, [this]() { resetInputState(); });
    }
    m_profileSettings = m_host.storedSettings();
    scopedBundleSettingsChanged().onNotify(this, [this]() {
        if (m_pointerLease && m_pointerLease()) m_profileSettings = m_host.storedSettings();
    });
}

bool ScriptedPointerTool::begin(const QMouseEvent& event)
{
    m_selectedTabFretting.reset();
    const bool mayContinue = std::exchange(m_completedFilteredClick, false);
    m_filteredClickContinuation = false;
    const auto modifiers = event.modifiers();
    if ((m_pointerLease ? !m_pointerLease() || profileModifiers(modifiers).isEmpty()
                        : (modifiers != Qt::NoModifier && modifiers != Qt::ShiftModifier))
        || !ensureSession()) {
        return false;
    }
    if (!m_pointerLease && modifiers == Qt::ShiftModifier) {
        const auto accepts = m_callbacks.property(QStringLiteral("acceptsModifiedPointer"));
        if (!accepts.isCallable() || !accepts.call({m_hostApi, QStringLiteral("shift")}).equals(QJSValue(true))) return false;
    }
    m_host.open(m_project->currentNotation());
    m_actionTicket.reset();
    const auto* hints = QGuiApplication::styleHints();
    const auto position = event.position();
    const bool adjacent = m_lastPlainPress && m_plainPressClock.isValid()
        && m_plainPressClock.elapsed() <= hints->mouseDoubleClickInterval()
        && std::abs(position.x() - m_lastPlainPress->x()) <= hints->mouseDoubleClickDistance()
        && std::abs(position.y() - m_lastPlainPress->y()) <= hints->mouseDoubleClickDistance();
    // A shifted selection click and a plain click are separate tool gestures,
    // even if Qt supplies them as one double click.
    const bool sameModifiers = modifiers == m_lastPressModifiers;
    const auto click = classifyPointerClick(event.type() == QEvent::MouseButtonDblClick, mayContinue, adjacent, sameModifiers);
    m_filteredClickContinuation = click.mayReuseSelection;
    m_doublePress = click.isDoublePress;
    m_host.allowImmediateRangeContinuation(m_filteredClickContinuation);
    m_host.prepareMeasureSurfacePress(adjacent && sameModifiers, m_doublePress);
    if (qEnvironmentVariableIsSet("REPRISE_RANGE_QA") && m_script.toQString().startsWith(QStringLiteral("metatools/"))) {
        LOGI() << "Range QA: mark press; native event=" << int(event.type()) << "; continuation=" << m_filteredClickContinuation;
    }
    if (qEnvironmentVariableIsSet("REPRISE_RANGE_QA") && m_script.toQString().endsWith(QStringLiteral("measure-gesture.js"))) {
        LOGI() << "Range QA: editor press; double=" << m_doublePress;
    }
    if (!m_doublePress) {
        m_host.prepareMeasureIntervalPress(adjacent && sameModifiers);
        m_lastPlainPress = position;
        m_lastPressModifiers = modifiers;
        m_plainPressClock.start();
    } else {
        m_lastPlainPress.reset();
    }
    m_moveFailed = false;
    QJSValue result;
    const bool captured = call(QStringLiteral("begin"), event, &result) && result.isBool() && result.toBool();
    static const bool pointerQa = qEnvironmentVariableIsSet("REPRISE_RANGE_QA")
                                   || QCoreApplication::arguments().contains(QStringLiteral("--debug"));
    if (pointerQa && m_pointerLease) {
        LOGI() << "Range QA: profile press; event=" << int(event.type()) << "; adjacent=" << adjacent
               << "; double=" << m_doublePress << "; captured=" << captured;
    }
    if (captured) {
        return true;
    }
    m_host.clear();
    return false;
}

void ScriptedPointerTool::hover(const QHoverEvent& event)
{
    const auto notation = m_project ? m_project->currentNotation() : nullptr;
    auto* view = m_view.asItem();
    const auto interaction = m_view.notationInteraction();
    const auto scale = m_view.currentScaling();
    if (m_pointerLease || m_inputSource != ScriptInputSource::Pointer || !view || !view->window()
        || m_view.isNoteEnterMode() || event.modifiers() != Qt::NoModifier
        || QGuiApplication::mouseButtons() != Qt::NoButton || QGuiApplication::modalWindow()
        || !std::isfinite(scale) || scale <= 0 || !liveSelectionScore(notation, m_view)
        || !interaction || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted() || !ensureSession()) {
        clearHover();
        return;
    }
    if (!m_hoverPolicy) {
        auto callback = m_callbacks.property(QStringLiteral("additionCursor"));
        m_hoverPolicy.emplace();
        if (callback.isCallable()) {
            const auto settings = ScopedBundleSettings(m_hoverSettingsPath).read().value(QStringLiteral("value")).toMap();
            // The script receives settings values only. It cannot consume the
            // hover, start a gesture or modify selection/notation here.
            const auto request = callback.call({m_session->toScriptValue(settings)});
            if (request.isObject() && !request.isError()) {
                const auto types = request.property(QStringLiteral("types"));
                const auto unmarked = request.property(QStringLiteral("onlyUnmarked"));
                const auto count = types.property(QStringLiteral("length")).toUInt();
                if (types.isArray() && count > 0 && count <= 16 && unmarked.isBool()) {
                    QStringList parsed;
                    for (quint32 i = 0; i < count; ++i) {
                        const auto type = types.property(i);
                        if (!type.isString()) break;
                        parsed.append(type.toString());
                    }
                    if (quint32(parsed.size()) == count && rectangleTypesValid(parsed)) {
                        auto artwork = HoverCursorArtwork::parse(request.property(QStringLiteral("artwork")));
                        if (artwork) {
                            m_hoverPolicy->types = std::move(parsed);
                            m_hoverPolicy->onlyUnmarked = unmarked.toBool();
                            m_hoverPolicy->artwork = std::move(artwork);
                        }
                    }
                }
            }
        }
    }
    auto& policy = *m_hoverPolicy;
    const auto& types = policy.types;
    if (types.isEmpty() || !policy.artwork) return;

    const auto* score = notation->elements()->msScore();
    const auto pos = m_view.toLogical(event.position());
    const auto hits = interaction->hitElements(pos, float(7 / scale));
    const ChordRest* target = nullptr;
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        const auto* item = *it;
        if (!item || !item->visible() || item->generated() || item->score() != score) continue;
        if (matchesRectangleType(item, types) && item->hitShape().contains(pos - item->canvasPos())) {
            clearHover();
            return;
        }
        if (target) continue;
        const auto* rhythm = item->isNote() ? toNote(item)->chord() : (item->isChordRest() ? toChordRest(item) : nullptr);
        if (rhythm && rhythm->visible() && !rhythm->generated() && !rhythm->isMMRest()
            && !(rhythm->isChord() && toChord(rhythm)->isGrace())) target = rhythm;
    }
    if (!target || (policy.onlyUnmarked && hasMatchingAttachedMark(*target, types))) {
        clearHover();
        return;
    }

    const auto current = view->cursor();
    if (current.shape() != Qt::ArrowCursor) return; // Native drag/edit cursors always win.
    const auto dpr = view->window()->effectiveDevicePixelRatio();
    if (!policy.cursor || policy.cursorDpr != dpr) {
        policy.cursor = policy.artwork->render(dpr);
        policy.cursorDpr = dpr;
    }
    m_hoverCursorPixmapKey = policy.cursor->pixmap().cacheKey();
    view->setCursor(*policy.cursor);
}

void ScriptedPointerTool::clearHover()
{
    if (!m_hoverCursorPixmapKey) return;
    if (auto* view = m_view.asItem(); view && view->cursor().pixmap().cacheKey() == m_hoverCursorPixmapKey) {
        view->unsetCursor();
    }
    m_hoverCursorPixmapKey = 0;
}

mu::notation::SelectedItemOverlayFilter ScriptedPointerTool::selectedItemOverlayFilter() const
{
    if (m_loadFailed) return {};
    auto overlay = m_host.selectedItemOverlayFilter();
    if (!overlay || !m_extensions->isEnabled(m_uri)) return {};
    return overlay;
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
    if (!m_moveFailed && (!m_pointerLease || m_pointerLease())) {
        m_host.setReleasePhase();
        QJSValue result;
        if (call(QStringLiteral("finish"), event, &result)) {
            if (qEnvironmentVariableIsSet("REPRISE_RANGE_QA")
                && m_script.toQString().startsWith(QStringLiteral("metatools/"))) {
                LOGI() << "Range QA: mark release; double=" << m_doublePress << "; result=" << result.toString();
            }
            if (m_doublePress && m_pointerLease && result.isString()) deferProfileSelectionAction(result.toString());
            else if ((m_doublePress || m_host.mayDeferMarqueeEditor()) && result.isString()) deferOwnAction(result.toString());
            m_completedFilteredClick = !m_doublePress && result.isBool() && result.toBool();
            if (m_pointerLease) {
                if (const auto request = m_host.takePassageEditorRequest()) deferPassageEditor(*request);
            }
        }
    }
    if (!m_profilePointerTimer.isActive()) m_host.stopHeldAudition();
    m_host.clear();
}

void ScriptedPointerTool::cancel()
{
    m_host.stopHeldAudition();
    m_rhythmicOfferLifetime.reset();
    m_rhythmicDialogActive = false;
    m_actionTicket.reset();
    m_doublePress = false;
    m_completedFilteredClick = false;
    m_filteredClickContinuation = false;
    m_lastPlainPress.reset();
    m_host.discardRememberedMeasureInterval();
    m_host.clearChordAnchor();
    m_host.clear();
}

void ScriptedPointerTool::deferPassageEditor(const PassageEditorRequest& request)
{
    if (!m_pointerLease || !m_pointerLease()) return;
    const auto notation = m_project->currentNotation();
    const auto ctx = notation ? notation->iocContext() : nullptr;
    auto interactive = ctx ? muse::modularity::ioc(ctx)->resolve<muse::IInteractive>("reprise_bridge") : nullptr;
    if (!interactive) return;
    const auto manifest = m_extensions->manifest(m_uri);
    const QFileInfo manifestFile(manifest.path.toQString());
    if (!manifest.isValid() || !manifestFile.isFile() || manifestFile.isSymLink()) return;
    const auto directory = m_script.toQString().section(QLatin1Char('/'), 0, 0);
    const auto expected = manifestFile.dir().filePath(directory);
    if (QDir(expected).canonicalPath() != expected) return;
    const auto file = containedBundleFile(expected, request.file, QStringLiteral("qml"));
    if (file.isEmpty()) return;
    const auto authority = m_pointerLease;
    m_actionTicket = std::make_shared<bool>(true);
    const std::weak_ptr<bool> ticket = m_actionTicket;
    auto port = std::make_shared<PassageCopyEditor>(m_project, notation, request.source, request.target,
                                                    request.markings, authority);
    if (!port->available()) return;
    const auto storagePath = scopedBundleSettingsPath(m_uri.toString());
    QTimer::singleShot(0, m_view.asItem(), [ticket, port, interactive, file, title = request.title, storagePath]() {
        auto pending = ticket.lock();
        if (!pending || !*pending || !port->available() || QFileInfo(file).canonicalFilePath() != file) return;
        *pending = false;
        const auto offered = ScopedEditorOffer::issue(QUrl::fromLocalFile(file), storagePath, title, port.get());
        if (offered.isEmpty()) return;
        muse::UriQuery query("muse://notation-plugins/bundle-editor");
        query.addParam("ticket", muse::Val(offered));
        interactive->openSync(query);
        ScopedEditorOffer::revoke(offered);
    });
}

bool ScriptedPointerTool::deferProfileSelectionAction(const QString& codeText, bool dispatch)
{
    static const QRegularExpression safeCode(QStringLiteral("^[a-z][a-z0-9-]{0,63}$"));
    if (!m_pointerLease || !m_pointerLease() || !safeCode.match(codeText).hasMatch()) return false;
    const auto code = codeText.toStdString();
    const auto manifest = m_extensions->manifest(m_uri);
    if (!manifest.isValid() || !m_extensions->isEnabled(m_uri)) return false;
    const auto offer = manifest.contributes.find("pointerDispatch");
    if (offer == manifest.contributes.end() || offer->second.size() > 32
        || !std::any_of(offer->second.begin(), offer->second.end(), [&](const auto& row) {
            return row.size() == 2 && row.contains("code") && row.contains("source")
                   && row.at("code").toString() == code && row.at("source").toQString() == m_script.toQString();
        })) return false;
    const auto action = manifest.action(code);
    if (!action.isValid() || action.showOnToolbar || action.showOnAppmenu || action.context != "ProjectOpened"
        || action.type != muse::extensions::ExtensionType::Macros) return false;
    const QFileInfo mf(manifest.path.toQString());
    const auto base = mf.dir().canonicalPath();
    if (base.isEmpty() || canonicalManifestBundle(manifest.path.toQString(), {base}) != base
        || !containedInstalledAction(base, action.path.toQString(), installedProductModules)) return false;
    const auto notation = m_project->currentNotation();
    auto* score = pointerSelectionScore(notation, m_view, true);
    if (!score || score->selection().isRange() || score->selection().elements().size() != 1) return false;
    auto* selected = score->selection().elements().front();
    if (!dispatch) return true;
    const auto revision = score->undoStack()->editRevision();
    const auto live = m_pointerLease;
    const auto uri = m_uri;
    const auto manifestPath = manifest.path;
    const auto actionPath = action.path;
    const std::weak_ptr<mu::project::IProjectSession> project = m_project;
    const std::weak_ptr<mu::notation::INotation> target = notation;
    const std::weak_ptr<muse::extensions::IExtensionsProvider> registry = m_extensions;
    m_actionTicket = std::make_shared<bool>(true);
    const std::weak_ptr<bool> ticket = m_actionTicket;
    QTimer::singleShot(0, m_view.asItem(), [ticket, registry, project, target, live, uri, manifestPath,
                                            actionPath, code, selected, revision, view = &m_view]() {
        const auto pending = ticket.lock();
        const auto source = registry.lock();
        const auto session = project.lock();
        const auto notation = target.lock();
        if (!pending || !*pending || !source || !session || !notation || !live() || !view->asItem()->hasActiveFocus()
            || session->currentNotation() != notation || !source->isEnabled(uri)) return;
        const auto current = source->manifest(uri);
        if (!current.isValid() || current.path != manifestPath || current.action(code).path != actionPath) return;
        auto* score = pointerSelectionScore(notation, *view, true);
        if (!score || score->undoStack()->editRevision() != revision || score->selection().isRange()
            || score->selection().elements().size() != 1 || score->selection().elements().front() != selected) return;
        *pending = false;
        source->perform(uri, code);
    });
    return true;
}

void ScriptedPointerTool::deferOwnAction(const QString& localCode)
{
    static const QRegularExpression safeCode(QStringLiteral("^[a-z][a-z0-9-]{0,47}$"));
    if (!safeCode.match(localCode).hasMatch()) return;
    const auto& manifest = m_extensions->manifest(m_uri);
    if (!manifest.isValid() || !m_extensions->isEnabled(m_uri)) return;
    const auto entry = m_script.toQString();
    const auto directory = entry.contains(QLatin1Char('/')) ? entry.section(QLatin1Char('/'), 0, 0) : QString();
    const auto code = (directory.isEmpty() ? localCode : directory + QLatin1Char('-') + localCode).toStdString();
    const auto action = manifest.action(code);
    if (!action.isValid() || action.showOnToolbar || action.context != "ProjectOpened"
        || action.type != muse::extensions::ExtensionType::Macros) return;

    // Menu visibility is only presentation. Hidden actions need an explicit
    // grant from this bundle's exact leased script to the target action code.
    if (!action.showOnAppmenu) {
        const auto offered = manifest.contributes.find("pointerDispatch");
        if (offered == manifest.contributes.end() || offered->second.size() > 32) return;
        const auto allowed = std::any_of(offered->second.begin(), offered->second.end(), [&](const auto& row) {
            return row.size() == 2 && row.contains("code") && row.contains("source")
                   && row.at("code").toString() == code && row.at("source").toQString() == entry;
        });
        if (!allowed) return;
    }
    const QFileInfo mf(manifest.path.toQString());
    const QFileInfo asset(action.path.toQString());
    const auto expected = directory.isEmpty() ? mf.absolutePath() : QDir(mf.absolutePath()).filePath(directory);
    if (!mf.isFile() || !asset.isFile() || asset.canonicalPath() != expected || asset.suffix() != QStringLiteral("js")) return;

    m_actionTicket = std::make_shared<bool>(true);
    const std::weak_ptr<bool> ticket = m_actionTicket;
    const std::weak_ptr<mu::project::IProjectSession> project = m_project;
    const auto notation = std::weak_ptr<mu::notation::INotation>(m_project->currentNotation());
    const std::weak_ptr<muse::extensions::IExtensionsProvider> registry = m_extensions;
    const auto uri = m_uri;
    const auto manifestPath = manifest.path;
    const auto actionPath = action.path;
    QTimer::singleShot(0, m_view.asItem(), [ticket, registry, project, notation, uri, manifestPath, actionPath, code]() {
        const auto live = ticket.lock();
        const auto source = registry.lock();
        const auto current = project.lock();
        const auto score = notation.lock();
        if (!live || !*live || !source || !current || !score || current->currentNotation() != score || !source->isEnabled(uri)) return;
        const auto& manifest = source->manifest(uri);
        if (!manifest.isValid() || manifest.path != manifestPath || manifest.action(code).path != actionPath) return;
        *live = false;
        source->perform(uri, code);
    });
}

bool ScriptedPointerTool::call(const QString& function, const QMouseEvent& event, QJSValue* result)
{
    if (!m_extensions->isEnabled(m_uri)) {
        return false;
    }
    const QPointF position = event.position();
    const bool doublePress = function == QStringLiteral("begin")
                             ? m_doublePress : event.type() == QEvent::MouseButtonDblClick;
    const QJSValue value = m_callbacks.property(function).call({m_hostApi, position.x(), position.y(), doublePress,
                                                                 m_toolOption, profileModifiers(event.modifiers()),
                                                                 m_view.isNoteEnterMode()});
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

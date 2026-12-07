// SPDX-License-Identifier: GPL-3.0-only
#include "smartshapegesture.h"

#include <algorithm>
#include <vector>

#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QQuickPaintedItem>
#include <QStyleHints>

#include "draw/painter.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/line.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/rendering/score/autoplace.h"
#include "engraving/rendering/single/singledraw.h"
#include "engraving/rendering/single/singlelayout.h"
#include "engraving/editing/editslur.h"
#include "engraving/editing/editspanner.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationundostack.h"
#include "notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"
#include "translation.h"

namespace reprise {
namespace {
using namespace mu::engraving;
using namespace mu::notation;

class ShapePreview final : public QQuickPaintedItem
{
public:
    explicit ShapePreview(IControlledView& view) : QQuickPaintedItem(view.asItem()), m_view(view)
    {
        setAcceptedMouseButtons(Qt::NoButton);
        setClip(true);
        setZ(20);
        const auto resize = [this]() { setSize(QSizeF(m_view.width(), m_view.height())); };
        connect(parentItem(), &QQuickItem::widthChanged, this, resize);
        connect(parentItem(), &QQuickItem::heightChanged, this, resize);
        if (auto* notationView = qobject_cast<AbstractNotationPaintView*>(parentItem())) {
            connect(notationView, &AbstractNotationPaintView::matrixChanged, this, [this]() { update(); });
        }
        resize();
    }

    void show(Shape shape, const muse::PointF& a, const muse::PointF& b, bool valid, bool snapped)
    {
        m_lines.clear();
        m_shape = shape;
        m_a = a;
        m_b = b;
        m_valid = valid;
        m_snapped = snapped;
        update();
    }


    bool showLine(const SLine& preset, const Segment* first, const Segment* last, staff_idx_t staffIndex)
    {
        const auto* startSystem = first->system();
        const auto* endSystem = last->system();
        auto* score = const_cast<Score*>(first->score());
        const auto& systems = score->systems();
        const auto firstSystem = std::find(systems.begin(), systems.end(), startSystem);
        const auto lastSystem = std::find(systems.begin(), systems.end(), endSystem);
        const auto* staff = score->staff(staffIndex);
        if (!staff || !startSystem || !endSystem || firstSystem == systems.end()
            || lastSystem == systems.end() || firstSystem > lastSystem) {
            return false;
        }

        // Layout palette clones, never live score items. The drawing and segment
        // types come from the engraving engine; the pointer supplies no vertical offset.
        auto* rightAnchor = last;
        if (preset.isHairpin()) {
            const auto* previous = last->prev1(SegmentType::EndBarLine);
            if (previous && previous->tick() == last->tick() && previous->system() == endSystem) {
                rightAnchor = previous;
            }
        } else {
            const auto* previous = rightAnchor->prev1();
            while (previous && previous->tick() == last->tick() && previous->system() == endSystem) {
                rightAnchor = previous;
                previous = rightAnchor->prev1();
            }
        }

        std::vector<LinePart> parts;
        for (auto it = firstSystem; it <= lastSystem; ++it) {
            const auto* system = *it;
            const auto* sysStaff = system->staff(staffIndex);
            if (system->vbox() || !system->firstMeasure() || !sysStaff || !sysStaff->show()) {
                continue;
            }
            const bool begins = it == firstSystem;
            const bool ends = it == lastSystem;
            const auto tick = begins ? first->tick() : system->firstMeasure()->tick();
            const auto staffSpace = staff->spatium(tick);
            const auto origin = system->canvasPos();
            double x1 = begins ? first->canvasPos().x() : origin.x() + system->firstNoteRestSegmentX(true);
            double x2 = ends ? rightAnchor->canvasPos().x() - staffSpace : origin.x() + system->endingXForOpenEndedLines();
            if (preset.isHairpin()) {
                const auto track = staff2track(staffIndex);
                const auto gap = score->style().styleAbsolute(Sid::autoplaceHairpinDynamicsDistance) * staff->staffMag(tick);
                if (begins) {
                    const auto* dynamic = first->findAnnotation(ElementType::DYNAMIC, track, track + VOICES - 1);
                    if (dynamic && dynamic->visible()) {
                        x1 = std::max(x1, dynamic->canvasPos().x() + dynamic->ldata()->bbox().right() + gap);
                    }
                }
                if (ends) {
                    const auto* dynamic = last->findAnnotation(ElementType::DYNAMIC, track, track + VOICES - 1);
                    if (dynamic && dynamic->visible()) {
                        x2 = std::min(x2, dynamic->canvasPos().x() + dynamic->ldata()->bbox().left() - gap);
                    }
                }
            }
            if (x2 <= x1) {
                continue;
            }
            auto line = std::unique_ptr<SLine>(static_cast<SLine*>(preset.clone()));
            line->setScore(score);
            line->setTrack(staff2track(staffIndex));
            line->setTrack2(line->track());
            line->setTick(tick);
            line->setTick2(last->tick());
            line->setLen(x2 - x1);
            auto* segment = line->frontSegment();
            segment->setTrack(line->track());
            segment->setSpannerSegmentType(begins
                                          ? (ends ? SpannerSegmentType::SINGLE : SpannerSegmentType::BEGIN)
                                          : (ends ? SpannerSegmentType::END : SpannerSegmentType::MIDDLE));
            rendering::single::SingleLayout::layoutItem(line.get());
            const auto offset = segment->defaultPos();
            const double staffY = system->staffCanvasYpage(staffIndex);
            double y = segment->staffOffsetY() + (line->placeBelow() ? staff->staffHeight(tick) : 0.0) + offset.y();
            if (segment->autoplace()) {
                auto bounds = segment->ldata()->shape();
                if (bounds.empty()) {
                    bounds = mu::engraving::Shape(segment->ldata()->bbox(), segment);
                }
                const bool above = line->placeAbove();
                const auto& skyline = above ? sysStaff->skyline().north() : sysStaff->skyline().south();
                bounds.translate({ x1 + offset.x() - origin.x(), y });
                y += rendering::score::Autoplace::distanceToMoveItem(segment, skyline, bounds, above,
                                                                   0.0, segment->minDistance().toAbsolute(staffSpace));
            }
            parts.push_back({ std::move(line), { x1 + offset.x(), staffY + y } });
        }
        m_lines = std::move(parts);
        update();
        return !m_lines.empty();
    }

    void paint(QPainter* painter) override
    {
        if (!m_lines.empty()) {
            const double scale = m_view.currentScaling();
            if (scale <= 0.0) {
                return;
            }
            muse::draw::Painter native(painter, "reprise-smart-shape-preview");
            native.setAntialiasing(true);
            rendering::PaintOptions options;
            options.overrideItemColor = [](const EngravingItem*, muse::Color) { return muse::Color(25, 125, 220); };
            for (const auto& part : m_lines) {
                native.save();
                native.translate(m_view.fromLogical(part.position));
                native.scale(scale, scale);
                rendering::single::SingleDraw::drawItem(part.line->frontSegment(), &native, options);
                native.restore();
            }
            return;
        }
        const auto a = m_view.fromLogical(m_a).toQPointF();
        const auto b = m_view.fromLogical(m_b).toQPointF();
        const auto span = b - a;
        painter->setRenderHint(QPainter::Antialiasing);
        QPen pen(m_valid ? QColor(25, 125, 220) : QColor(150, 150, 150), 2);
        if (!m_valid) {
            pen.setStyle(Qt::DashLine);
        }
        painter->setPen(pen);
        if (m_shape == Shape::Slur) {
            const auto lift = QPointF(0, qBound(8.0, qAbs(span.x()) * 0.2, 30.0));
            QPainterPath path(a);
            path.cubicTo(a + span * 0.3 - lift, a + span * 0.7 - lift, b);
            painter->drawPath(path);
        } else if (m_shape == Shape::Crescendo || m_shape == Shape::Diminuendo) {
            const auto narrow = m_shape == Shape::Crescendo ? a : b;
            const auto wide = m_shape == Shape::Crescendo ? b : a;
            painter->drawLine(narrow, wide + QPointF(0, 5));
            painter->drawLine(narrow, wide - QPointF(0, 5));
        } else {
            painter->drawLine(a, b);
        }
        if (m_valid && m_snapped) {
            painter->drawEllipse(b, 4, 4);
        }
    }

private:
    struct LinePart {
        std::unique_ptr<SLine> line;
        muse::PointF position;
    };
    std::vector<LinePart> m_lines;
    IControlledView& m_view;
    muse::PointF m_a;
    muse::PointF m_b;
    Shape m_shape = Shape::Slur;
    bool m_valid = false;
    bool m_snapped = false;
};

bool glissando(Shape shape)
{
    return shape == Shape::StraightGlissando || shape == Shape::WavyGlissando;
}
}

struct SmartShapeGesture::Anchor {
    Fraction tick;
    SegmentType segmentType = SegmentType::ChordRest;
    track_idx_t track = muse::nidx;
    const Note* note = nullptr;
    int noteIndex = -1;
    std::optional<NotationAnchors::ChordAnchor> chord;
    muse::PointF point;
    bool snapped = false;
    const ChordRest* rest = nullptr;
};

struct SmartShapeGesture::Drag {
    IControlledView& view;
    std::weak_ptr<INotation> notation;
    size_t undoIndex;
    Shape shape;
    mu::palette::PaletteCellPtr preset;
    QPointF pressed;
    std::unique_ptr<NotationAnchors> chordAnchors;
    Anchor start;
    std::optional<Anchor> last;
    QPointer<ShapePreview> preview;
};

SmartShapeGesture::SmartShapeGesture() = default;
SmartShapeGesture::~SmartShapeGesture()
{
    cancel();
}

bool SmartShapeGesture::cancel()
{
    if (!m_drag) {
        return false;
    }
    if (m_drag->preview) {
        m_drag->preview->setVisible(false);
        m_drag->preview->deleteLater();
    }
    if (auto notation = m_drag->notation.lock()) {
        notation->undoStack()->changesChannel().disconnect(this);
    }
    m_drag.reset();
    return true;
}

void SmartShapeGesture::forget(const IControlledView& view)
{
    if (m_capture == &view) {
        cancel();
        m_capture = nullptr;
    }
}

std::optional<SmartShapeGesture::Anchor> SmartShapeGesture::locate(const Drag& drag, const QMouseEvent& event) const
{
    const auto notation = drag.notation.lock();
    if (!notation || drag.view.notationInteraction() != notation->interaction()
        || drag.undoIndex != notation->undoStack()->currentStateIndex()) {
        return {};
    }
    auto* score = notation->elements()->msScore();
    if (!score || score->readOnly() || score->undoStack()->hasActiveTransaction()) {
        return {};
    }

    if (drag.shape == Shape::Slur) {
        const auto hit = drag.chordAnchors->hitChord(event.position());
        auto* chord = hit ? drag.chordAnchors->resolveChord(*hit) : nullptr;
        if (chord) {
            return Anchor { chord->tick(), SegmentType::ChordRest, chord->track(), nullptr, -1, hit, hit->position(), true, nullptr };
        }
        const auto point = drag.view.toLogical(event.position());
        const double scale = drag.view.currentScaling();
        if (scale > 0) {
            const auto hits = notation->interaction()->hitElements(point, float(9.0 / scale));
            const auto rest = std::find_if(hits.rbegin(), hits.rend(), [](const EngravingItem* item) {
                return item->isRest() && !item->isMMRest();
            });
            if (rest != hits.rend()) {
                const auto* cr = toChordRest(*rest);
                return Anchor { cr->tick(), SegmentType::ChordRest, cr->track(), nullptr, -1, {}, cr->canvasPos(), true, cr };
            }
        }
        return {};
    }

    const auto point = drag.view.toLogical(event.position());
    const bool noteOnly = glissando(drag.shape);

    const double scale = drag.view.currentScaling();
    if (scale <= 0.0) {
        return {};
    }
    {
        const auto radius = (drag.last && drag.last->snapped ? 14.0 : 9.0) / scale;
        const auto hits = notation->interaction()->hitElements(point, float(radius));
        for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
            const auto* item = *it;
            if (item->isNote()) {
                const auto* note = toNote(item);
                const auto* chord = note->chord();
                if (!chord || chord->isGrace()) {
                    continue;
                }
                const auto& notes = chord->notes();
                const auto index = std::find(notes.begin(), notes.end(), note) - notes.begin();
                return Anchor { chord->tick(), SegmentType::ChordRest, chord->track(), note, int(index), {}, note->canvasPos(), true };
            }
            if (!noteOnly && item->isChordRest()) {
                const auto* cr = toChordRest(item);
                if (cr->isChord() && toChord(cr)->isGrace()) {
                    continue;
                }
                return Anchor { cr->tick(), SegmentType::ChordRest, cr->track(), nullptr, -1, {}, cr->canvasPos(), true };
            }
        }
    }
    if (noteOnly) {
        return {};
    }
    staff_idx_t staff = muse::nidx;
    Segment* segment = nullptr;
    if (!score->pos2measure(point, &staff, nullptr, &segment, nullptr) || !segment || staff >= score->nstaves()) {
        return {};
    }
    // Use the same rhythmic target search as the native line handle, including
    // native time-tick anchors that are available in the view.
    auto handleStaff = staff;
    Segment* handleSegment = nullptr;
    score->dragPosition(point, &handleStaff, &handleSegment, 0.5, true);
    if (handleSegment && handleStaff == staff) {
        segment = handleSegment;
    }
    return Anchor { segment->tick(), segment->segmentType(), staff2track(staff), nullptr, -1, {}, segment->canvasPos(), false };
}

bool SmartShapeGesture::handle(IControlledView& view, const INotationPtr& notation, QEvent& event,
                               const mu::palette::PaletteCellPtr& preset, bool eligible)
{
    if (m_capture == &view) {
        if (event.type() == QEvent::MouseMove) {
            if (!m_drag) {
                return true;
            }
            const auto& mouse = static_cast<QMouseEvent&>(event);
            const auto end = locate(*m_drag, mouse);
            const auto& start = m_drag->start;
            const bool valid = end && start.tick < end->tick && track2staff(start.track) == track2staff(end->track);
            if (m_drag->preview) {
                const bool line = m_drag->preset->element->isSLine() && !glissando(m_drag->shape);
                if (line && valid && m_drag->last && m_drag->last->tick == end->tick
                    && m_drag->last->segmentType == end->segmentType && m_drag->last->track == end->track) {
                    return true;
                }
                bool drawn = false;
                if (line && valid) {
                    const auto activeNotation = m_drag->notation.lock();
                    auto* score = activeNotation ? activeNotation->elements()->msScore() : nullptr;
                    const auto* first = score ? score->tick2segment(start.tick, true, start.segmentType, true) : nullptr;
                    const auto* last = score ? score->tick2segment(end->tick, true, end->segmentType, true) : nullptr;
                    if (first && last) {
                        drawn = m_drag->preview->showLine(*static_cast<const SLine*>(m_drag->preset->element.get()), first, last, track2staff(start.track));
                    }
                }
                if (!drawn) {
                    m_drag->preview->show(m_drag->shape, start.point,
                                          line ? start.point : (valid ? end->point : view.toLogical(mouse.position())),
                                          !line && valid, !line && valid && end->snapped);
                }
            }
            m_drag->last = valid ? end : std::nullopt;
            return true;
        }
        if (event.type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent&>(event).button() == Qt::LeftButton) {
            const auto& mouse = static_cast<QMouseEvent&>(event);
            m_capture = nullptr;
            if (m_drag && (mouse.position() - m_drag->pressed).manhattanLength() >= QGuiApplication::styleHints()->startDragDistance()) {
                auto drag = std::move(m_drag);
                if (const auto current = drag->notation.lock()) {
                    current->undoStack()->changesChannel().disconnect(this);
                }
                if (drag->preview) {
                    drag->preview->setVisible(false);
                    drag->preview->deleteLater();
                }
                if (const auto end = locate(*drag, mouse)) {
                    commit(*drag, *end);
                }
            }
            cancel();
            return true;
        }
    }
    if (event.type() != QEvent::MouseButtonDblClick || !eligible || !notation || !preset || !preset->element) {
        return false;
    }
    const auto& mouse = static_cast<QMouseEvent&>(event);
    if (mouse.button() != Qt::LeftButton || mouse.modifiers() != Qt::NoModifier) {
        return false;
    }

    forget(view);
    const auto shape = classifyShape(*preset->element);
    auto drag = std::make_unique<Drag>(Drag { view, notation, notation->undoStack()->currentStateIndex(), shape, preset, mouse.position() });
    if (shape == Shape::Slur) {
        const auto config = muse::modularity::globalIoc()->resolve<INotationConfiguration>("reprise_product");
        if (config) {
            drag->chordAnchors = std::make_unique<NotationAnchors>(view, *config);
            drag->chordAnchors->begin(notation);
        }
    }
    m_capture = &view;
    if (shape == Shape::Count || (shape == Shape::Slur && !drag->chordAnchors)) {
        return true;
    }
    if (const auto start = locate(*drag, mouse)) {
        drag->start = *start;
        drag->preview = new ShapePreview(view);
        drag->preview->show(shape, start->point, start->point, false, false);
        m_drag = std::move(drag);
        notation->undoStack()->changesChannel().onReceive(this, [this](const ScoreChanges&) { cancel(); });
    }
    return true;
}

bool SmartShapeGesture::commit(Drag& drag, const Anchor& end)
{
    const auto notation = drag.notation.lock();
    const auto& start = drag.start;
    if (!notation || start.tick >= end.tick || track2staff(start.track) != track2staff(end.track)
        || drag.undoIndex != notation->undoStack()->currentStateIndex()) {
        return false;
    }
    auto* score = notation->elements()->msScore();
    const auto undo = notation->undoStack();
    if (!score || score->readOnly() || undo->isLocked() || score->undoStack()->hasActiveTransaction()) {
        return false;
    }
    const auto label = muse::TranslatableString("reprise", "Smart Shape");
    const auto* original = toSpanner(drag.preset->element.get());
    const auto exactSegment = [score](const Anchor& anchor) {
        return score->tick2segment(anchor.tick, true, anchor.segmentType, true);
    };
    if (drag.shape == Shape::Slur) {
        const auto resolve = [&](const Anchor& anchor) -> ChordRest* {
            if (anchor.chord) {
                return drag.chordAnchors->resolveChord(*anchor.chord);
            }
            const auto* segment = exactSegment(anchor);
            auto* item = segment ? segment->element(anchor.track) : nullptr;
            return item && item == anchor.rest ? toChordRest(item) : nullptr;
        };
        auto* first = resolve(start);
        auto* last = resolve(end);
        if (!first || !last) {
            return false;
        }
        undo->transaction(label, [&](Transaction& tx) { EditSlur::addSlur(tx, score, first, last, toSlur(original)); });
        return undo->currentStateIndex() != drag.undoIndex;
    }
    auto* first = exactSegment(start);
    auto* last = exactSegment(end);
    if (!first || !last || first == last) {
        return false;
    }
    std::unique_ptr<Spanner> element(toSpanner(original->clone()));
    element->setScore(score);
    Note* fromNote = nullptr;
    Note* toNote = nullptr;
    if (glissando(drag.shape)) {
        const auto noteAt = [](const Segment* segment, const Anchor& anchor) -> Note* {
            auto* item = segment->element(anchor.track);
            if (!item || !item->isChord() || anchor.noteIndex < 0) {
                return nullptr;
            }
            const auto& notes = toChord(item)->notes();
            return size_t(anchor.noteIndex) < notes.size() && notes[anchor.noteIndex] == anchor.note ? notes[anchor.noteIndex] : nullptr;
        };
        fromNote = noteAt(first, start);
        toNote = noteAt(last, end);
        if (!fromNote || !toNote) {
            return false;
        }
    }
    auto* hairpin = element->isHairpin() ? toHairpin(element.get()) : nullptr;
    undo->transaction(label, [&](Transaction& tx) {
        auto* spanner = element.release();
        if (fromNote) {
            spanner->setNoteSpan(fromNote, toNote);
            score->undoAddElement(spanner);
        } else {
            EditSpanner::addSpanner(tx, score, spanner, track2staff(start.track), first, last);
        }
    });
    if (undo->currentStateIndex() == drag.undoIndex) {
        return false;
    }
    // Same destination chooser as the native right grip. Only after committing,
    // and only if a musical endpoint does not already have a dynamic/expression.
    if (hairpin && last->isChordRestType() && score->tick2measure(hairpin->tick2())
        && !hairpin->spannerSegments().empty()) {
        auto* segment = toHairpinSegment(hairpin->backSegment());
        if (!segment->findElementToSnapAfter()) {
            const auto interaction = notation->interaction();
            interaction->select({ segment });
            interaction->startEditGrip(segment, Grip::END);
            interaction->toggleDynamicPopup();
        }
    }
    return undo->currentStateIndex() != drag.undoIndex;
}
}

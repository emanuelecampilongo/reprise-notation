// SPDX-License-Identifier: GPL-3.0-only
#include "cleftool.h"

#include <algorithm>
#include <array>
#include <QStringList>
#include <QBuffer>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QUrl>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QQuickItem>

#include "engraving/dom/barline.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/volta.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"
#include "palette/internal/palettecelliconengine.h"
#include "palette/internal/palettecreator.h"
#include "palette/internal/palettetree.h"
#include "translation.h"

namespace reprise {
namespace {
using namespace mu::engraving;
using namespace mu::notation;

struct RepeatAction {
    const char* id;
    const char* label;
};

constexpr std::array repeatActions {
    RepeatAction{ "simple", QT_TRANSLATE_NOOP("reprise/repeats", "Create a simple repeat") },
    RepeatAction{ "pair", QT_TRANSLATE_NOOP("reprise/repeats", "Create first and second endings") },
    RepeatAction{ "start", QT_TRANSLATE_NOOP("reprise/repeats", "Start repeat") },
    RepeatAction{ "end", QT_TRANSLATE_NOOP("reprise/repeats", "End repeat") },
    RepeatAction{ "end-start", QT_TRANSLATE_NOOP("reprise/repeats", "End and start repeat") },
    RepeatAction{ "custom", QT_TRANSLATE_NOOP("reprise/repeats", "Create a custom ending") }
};

QString repeatLabel(const char* label)
{
    return muse::qtrc("reprise/repeats", label);
}

QString repeatKey(const EngravingItem& e)
{
    switch (e.type()) {
    case ElementType::BAR_LINE:
        switch (toBarLine(&e)->barLineType()) {
        case BarLineType::START_REPEAT: return QStringLiteral("start");
        case BarLineType::END_REPEAT: return QStringLiteral("end");
        case BarLineType::END_START_REPEAT: return QStringLiteral("end-start");
        default: return {};
        }
    case ElementType::VOLTA: {
        const auto& volta = static_cast<const Volta&>(e);
        const auto endings = volta.endings();
        if (endings.size() != 1 || endings.front() < 1 || endings.front() > 3) {
            return {};
        }
        const int n = endings.front();
        if (volta.voltaType() == Volta::Type::OPEN && n != 2) {
            return {};
        }
        return QStringLiteral("volta:%1:%2").arg(n).arg(volta.voltaType() == Volta::Type::OPEN ? 1 : 0);
    }
    case ElementType::MARKER:
        return QStringLiteral("marker:%1").arg(e.subtype());
    case ElementType::JUMP:
        return QStringLiteral("jump:%1").arg(e.subtype());
    default: return {};
    }
}

QUrl nativeRepeatPreview(const mu::palette::PaletteCellConstPtr& cell, qreal magnification, const QSize& size)
{
    // Use the same cell painter as the native palette. Trim only transparent margins
    // so compound actions can place several genuine cells side by side.
    constexpr int scale = 2;
    QImage image(size * scale, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.scale(scale, scale);
        mu::palette::PaletteCellIconEngine engine(cell, magnification);
        engine.paint(&painter, QRect(QPoint(), size), QIcon::Normal, QIcon::Off);
    }
    int left = image.width();
    int right = -1;
    for (int y = 0; y < image.height(); ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(row[x]) != 0) {
                left = std::min(left, x);
                right = std::max(right, x);
            }
        }
    }
    if (right < 0) {
        return {};
    }
    const QRect inset = QRect(QPoint(left - 2, 0), QPoint(right + 2, image.height() - 1)).intersected(image.rect());
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.copy(inset).save(&buffer, "PNG")) {
        return {};
    }
    return QUrl::fromEncoded("data:image/png;base64," + png.toBase64());
}

QString repeatRangeName(const Measure& first, const Measure& last)
{
    return &first == &last
           ? muse::qtrc("reprise/repeats", "Measure %1").arg(first.measureIndex() + 1)
           : muse::qtrc("reprise/repeats", "Measures %1–%2").arg(first.measureIndex() + 1).arg(last.measureIndex() + 1);
}

bool canSetBoundary(Score& score, const Measure& measure, bool start)
{
    for (Score* linked : score.scoreList()) {
        const Measure* m = linked->tick2measure(measure.tick());
        if (!m || m->tick() != measure.tick()) {
            return false;
        }
        for (size_t staff = 0; staff < linked->nstaves(); ++staff) {
            if (start ? m->isMeasureRepeatGroupWithPrevM(staff) : m->isMeasureRepeatGroupWithNextM(staff)) {
                return false;
            }
        }
    }
    return true;
}

void setBoundary(Score& score, const Measure& measure, bool start, int count = 0)
{
    // Match the native repeat barline drop: set a boundary in the score and all parts.
    for (Score* linked : score.scoreList()) {
        auto* m = linked->tick2measure(measure.tick());
        const auto pid = start ? Pid::REPEAT_START : Pid::REPEAT_END;
        if (!(start ? m->repeatStart() : m->repeatEnd())) {
            m->undoChangeProperty(pid, true);
        }
        if (!start) {
            if (count > 0 && m->repeatCount() != count) {
                m->undoChangeProperty(Pid::REPEAT_COUNT, count);
            }
            linked->undoUpdatePlayCountText(m);
        }
    }
}

bool voltaOverlaps(Score& score, const Fraction& first, const Fraction& end)
{
    for (const auto& pair : score.spannerMap().map()) {
        const auto* spanner = pair.second;
        if (spanner && spanner->type() == ElementType::VOLTA && spanner->tick() < end && spanner->tick2() > first) {
            return true;
        }
    }
    return false;
}

void createVolta(Score& score, const Measure& first, const Measure& last, const std::vector<int>& endings, bool open)
{
    auto* volta = Factory::createVolta(score.dummy());
    volta->setTrack(0);
    volta->setTrack2(0);
    volta->setTick(first.tick());
    volta->setTick2(last.endTick());
    volta->setEndings(endings);
    volta->setVoltaType(open ? Volta::Type::OPEN : Volta::Type::CLOSED);
    QStringList labels;
    for (int n : endings) {
        labels << QString::number(n) + QLatin1Char('.');
    }
    volta->setText(muse::String::fromQString(labels.join(QStringLiteral(", "))));
    score.undoAddElement(volta);
}

template<typename Fn>
bool repeatEdit(const INotationPtr& notation, Fn apply)
{
    auto* score = notation->elements()->msScore();
    const auto undo = notation->undoStack();
    if (!score || !undo || undo->isLocked() || score->readOnly()) {
        return false;
    }
    undo->prepareChanges(muse::TranslatableString("reprise/repeats", "Edit repeats"));
    apply();
    score->setUpdateAll();
    undo->commitChanges();
    return true;
}

bool isRepeatElement(const EngravingItem* element)
{
    return element && (element->type() == ElementType::VOLTA_SEGMENT || !repeatKey(*element).isEmpty());
}
}

const muse::Uri& ClefTool::repeatUri()
{
    static const muse::Uri uri("musescore://reprise/repeats");
    return uri;
}

QVariantList ClefTool::repeatOptions(bool graphics) const
{
    const auto native = mu::palette::PaletteCreator(iocContext()).newRepeatsPalette(false);
    const auto nativeSize = native->scaledGridSize();
    const qreal mag = native->mag() * nativeSize.width() / native->gridSize().width();
    // Give text jumps extra room in the temporary canvas, before trimming transparent pixels.
    const QSize canvas = nativeSize.expandedTo(QSize(144, 34));
    QHash<QString, mu::palette::PaletteCellConstPtr> cells;
    const auto indexCells = [&cells](const mu::palette::PalettePtr& palette) {
        for (const auto& cell : palette->cells()) {
            if (cell && cell->element) {
                const auto key = repeatKey(*cell->element);
                if (!key.isEmpty()) {
                    cells.insert(key, cell);
                }
            }
        }
    };
    indexCells(native);
    // Prefer exactly the objects the ordinary palette displays, including localized jump text.
    indexCells(mu::palette::PaletteCreator(iocContext()).newRepeatsPalette(true));
    QHash<QString, QUrl> images;
    const auto preview = [&](const QStringList& keys) {
        QVariantList result;
        for (const auto& key : keys) {
            if (!images.contains(key)) {
                if (const auto cell = cells.value(key)) {
                    images.insert(key, nativeRepeatPreview(cell, mag, canvas));
                }
            }
            const auto image = images.value(key);
            if (!image.isEmpty()) {
                result.push_back(QVariant::fromValue(image));
            }
        }
        return result;
    };

    QVariantList list;
    if (graphics) {
        for (const auto& action : repeatActions) {
            const auto id = QString::fromLatin1(action.id);
            QStringList parts{ id };
            if (id == QLatin1String("simple")) {
                parts = { QStringLiteral("start"), QStringLiteral("end") };
            } else if (id == QLatin1String("pair")) {
                parts = { QStringLiteral("volta:1:0"), QStringLiteral("end"), QStringLiteral("volta:2:1") };
            } else if (id == QLatin1String("custom")) {
                parts.clear(); // No native preset represents the custom editor.
            }
            list.push_back(QVariantMap{ { "id", id }, { "label", repeatLabel(action.label) }, { "preview", preview(parts) } });
        }
    }
    for (const auto& cell : native->cells()) {
        if (!cell || !cell->element) {
            continue;
        }
        const auto type = cell->element->type();
        if (graphics ? type != ElementType::VOLTA : type != ElementType::MARKER && type != ElementType::JUMP) {
            continue;
        }
        const auto id = repeatKey(*cell->element);
        if (!id.isEmpty()) {
            list.push_back(QVariantMap{ { "id", id }, { "label", cell->translatedName() }, { "preview", preview({ id }) } });
        }
    }
    return list;
}

bool ClefTool::repeatPaletteHas(const EngravingItem& element) const
{
    const auto key = repeatKey(element);
    if (key.isEmpty()) {
        return false;
    }
    if (!m_repeatKeys) {
        QSet<QString> keys;
        const auto native = mu::palette::PaletteCreator(iocContext()).newRepeatsPalette(false);
        for (const auto& cell : native->cells()) {
            if (cell && cell->element) {
                const auto cellKey = repeatKey(*cell->element);
                if (!cellKey.isEmpty()) {
                    keys.insert(cellKey);
                }
            }
        }
        m_repeatKeys = std::move(keys);
    }
    return m_repeatKeys->contains(key);
}

std::optional<ClefTool::RangeSnapshot> ClefTool::repeatRange(IControlledView& view, const QPointF& point, bool onExisting) const
{
    const auto notation = project()->currentNotation();
    if (!repeatActive() || !notation || notation->interaction() != view.notationInteraction()) {
        return std::nullopt;
    }
    const auto interaction = notation->interaction();
    if (interaction->isEditingElement() || interaction->isGripEditStarted()) {
        return std::nullopt;
    }
    auto* score = notation->elements()->msScore();
    if (!score || score->readOnly()) {
        return std::nullopt;
    }
    const auto pos = view.toLogical(point);
    if (!onExisting && isRepeatElement(interaction->hitElement(pos, 4.0 / view.currentScaling()))) {
        return std::nullopt;
    }
    staff_idx_t staff = muse::nidx;
    Measure* clicked = score->pos2measure(pos, &staff, nullptr, nullptr, nullptr);
    if (!clicked || staff >= score->nstaves()) {
        return std::nullopt;
    }
    const Measure* first = clicked->isMMRest() ? clicked->mmRestFirst() : clicked;
    const Measure* last = clicked->isMMRest() ? clicked->mmRestLast() : clicked;
    if (!first || !last) {
        return std::nullopt;
    }
    const auto selection = interaction->selection();
    if (selection->isRange()) {
        const auto range = selection->range()->measureBaseRange();
        if (range.startMeasureBase && range.endMeasureBase && range.startMeasureBase->isMeasure() && range.endMeasureBase->isMeasure()) {
            const auto* a = toMeasure(range.startMeasureBase);
            const auto* b = toMeasure(range.endMeasureBase);
            a = a->isMMRest() ? a->mmRestFirst() : a;
            b = b->isMMRest() ? b->mmRestLast() : b;
            if (a && b && first->tick() >= a->tick() && last->tick() <= b->tick()) {
                first = a;
                last = b;
            }
        }
    }
    return RangeSnapshot{ notation, notation->undoStack()->currentStateIndex(), first->tick(), last->tick() };
}

QString ClefTool::repeatTargetLabel() const
{
    if (!m_repeatTarget) {
        return {};
    }
    const auto notation = m_repeatTarget->notation.lock();
    if (!notation || notation->undoStack()->currentStateIndex() != m_repeatTarget->undoIndex) {
        return {};
    }
    const auto* score = notation->elements()->msScore();
    const auto* first = score ? score->tick2measure(m_repeatTarget->first) : nullptr;
    const auto* last = score ? score->tick2measure(m_repeatTarget->last) : nullptr;
    return first && last ? repeatRangeName(*first, *last) : QString();
}

bool ClefTool::openRepeat(RangeSnapshot target, bool custom)
{
    if (!interactive() || m_repeatTarget) {
        return false;
    }
    m_repeatTarget = std::move(target);
    m_repeatCustom = custom;
    auto opened = interactive()->open(repeatUri());
    opened.onResolve(this, [this](const muse::Val&) { m_repeatTarget.reset(); });
    opened.onReject(this, [this](int, const std::string&) { m_repeatTarget.reset(); });
    return true;
}

void ClefTool::cancelRepeat()
{
    if (m_repeatTarget) {
        m_repeatTarget.reset();
        interactive()->close(repeatUri());
    }
}

bool ClefTool::repeatContextMenu(IControlledView& view, const QContextMenuEvent& event,
                                 const std::optional<RangeSnapshot>& previous)
{
    if (!m_repeatContext || event.reason() != QContextMenuEvent::Mouse || event.modifiers() != Qt::NoModifier) {
        return false;
    }
    // Match the native notation context menu: event.pos() may be window-relative.
    auto target = repeatRange(view, view.asItem()->mapFromGlobal(event.globalPos()), false);
    if (target && previous && previous->notation.lock() == target->notation.lock()
        && previous->undoIndex == target->undoIndex && previous->first <= target->first && previous->last >= target->last) {
        target = previous;
    }
    if (!target) {
        return false;
    }
    const auto notation = target->notation.lock();
    auto* score = notation ? notation->elements()->msScore() : nullptr;
    const auto* first = score ? score->tick2measure(target->first) : nullptr;
    const auto* last = score ? score->tick2measure(target->last) : nullptr;
    if (!first || !last) {
        return false;
    }

    QMenu menu;
    menu.addSection(repeatRangeName(*first, *last));
    for (const auto& action : repeatActions) {
        auto* item = menu.addAction(repeatLabel(action.label));
        item->setData(QString::fromLatin1(action.id));
        if (QString::fromLatin1(action.id) == QStringLiteral("pair")) {
            item->setEnabled(last->nextMeasure() != nullptr);
            if (last->nextMeasure()) {
                item->setText(item->text() + QStringLiteral(" (%1)").arg(
                    repeatRangeName(*last->nextMeasure(), *last->nextMeasure())));
            }
        }
    }
    menu.addSeparator();
    auto* more = menu.addAction(muse::qtrc("reprise/repeats", "All repeat symbols…"));
    const auto* chosen = menu.exec(event.globalPos());
    if (!chosen || !repeatActive()) {
        return true;
    }
    const auto id = chosen->data().toString();
    if (chosen == more || id == QStringLiteral("custom")) {
        openRepeat(*target, id == QStringLiteral("custom"));
    } else {
        const auto error = applyRepeatTo(*target, id, {}, false);
        if (!error.isEmpty()) {
            QMessageBox::information(nullptr, muse::qtrc("reprise/repeats", "Repeats"), error);
        }
    }
    return true;
}

QString ClefTool::applyRepeat(const QString& id, const QString& passes, bool open)
{
    return m_repeatTarget ? applyRepeatTo(*m_repeatTarget, id, passes, open)
           : muse::qtrc("reprise/repeats", "The selection is no longer available.");
}

QString ClefTool::applyRepeatTo(const RangeSnapshot& range, const QString& id, const QString& passes, bool open)
{
    auto notation = range.notation.lock();
    if (!repeatActive() || !notation || notation != project()->currentNotation()
        || notation->undoStack()->currentStateIndex() != range.undoIndex) {
        return muse::qtrc("reprise/repeats", "The score has changed. Select the measures again.");
    }
    auto* score = notation->elements()->msScore();
    auto* first = score ? score->tick2measure(range.first) : nullptr;
    auto* last = score ? score->tick2measure(range.last) : nullptr;
    if (!first || !last || first->tick() != range.first || last->tick() != range.last || score->readOnly()) {
        return muse::qtrc("reprise/repeats", "The measures are no longer available.");
    }

    const bool paired = id == QStringLiteral("pair");
    const bool starts = id == QStringLiteral("start") || id == QStringLiteral("simple");
    const bool ends = id == QStringLiteral("end") || id == QStringLiteral("simple") || paired || id == QStringLiteral("end-start");
    const bool nextStarts = id == QStringLiteral("end-start");
    auto* next = last->nextMeasure();
    if ((paired || nextStarts) && !next) {
        return muse::qtrc("reprise/repeats", "This command requires a following measure.");
    }
    if (starts || ends) {
        if ((starts && !canSetBoundary(*score, *first, true)) || (ends && !canSetBoundary(*score, *last, false))
            || (nextStarts && !canSetBoundary(*score, *next, true))) {
            return muse::qtrc("reprise/repeats", "The boundary would split a repeated group of measures.");
        }
        if (paired && voltaOverlaps(*score, first->tick(), next->endTick())) {
            return muse::qtrc("reprise/repeats", "These measures already have a repeat ending.");
        }
        if (paired && last->repeatEnd() && last->repeatCount() > 2) {
            return muse::qtrc("reprise/repeats", "The existing repeat has more than two passes. Edit it in Properties.");
        }
        if (!repeatEdit(notation, [&] {
            if (starts) { setBoundary(*score, *first, true); }
            if (ends) { setBoundary(*score, *last, false, paired ? 2 : 0); }
            if (nextStarts) { setBoundary(*score, *next, true); }
            if (paired) {
                createVolta(*score, *first, *last, { 1 }, false);
                createVolta(*score, *next, *next, { 2 }, true);
            }
        })) {
            return muse::qtrc("reprise/repeats", "Could not edit the score.");
        }
        return {};
    }

    if (id.startsWith(QStringLiteral("volta:")) || id == QStringLiteral("custom")) {
        std::vector<int> numbers;
        if (id == QStringLiteral("custom")) {
            for (const auto& part : passes.split(QLatin1Char(','))) {
                bool ok = false;
                const int n = part.trimmed().toInt(&ok);
                if (!ok || n < 1 || n > 99 || std::find(numbers.begin(), numbers.end(), n) != numbers.end()) {
                    return muse::qtrc("reprise/repeats", "Enter distinct passes from 1 to 99, separated by commas.");
                }
                numbers.push_back(n);
            }
        } else {
            const auto parts = id.split(QLatin1Char(':'));
            bool ok = false;
            const int n = parts.size() == 3 ? parts[1].toInt(&ok) : 0;
            if (!ok || n < 1 || n > 3 || (parts[2] != QLatin1String("0") && (n != 2 || parts[2] != QLatin1String("1")))) {
                return muse::qtrc("reprise/repeats", "This symbol is unavailable.");
            }
            numbers.push_back(n);
            open = parts[2] == QLatin1String("1");
        }
        if (voltaOverlaps(*score, first->tick(), last->endTick())) {
            return muse::qtrc("reprise/repeats", "These measures already have a repeat ending.");
        }
        std::sort(numbers.begin(), numbers.end());
        return repeatEdit(notation, [&] { createVolta(*score, *first, *last, numbers, open); })
               ? QString() : muse::qtrc("reprise/repeats", "Could not edit the score.");
    }

    const auto native = mu::palette::PaletteCreator(iocContext()).newRepeatsPalette(false);
    for (const auto& cell : native->cells()) {
        if (!cell || !cell->element || (!cell->element->isMarker() && !cell->element->isJump()) || repeatKey(*cell->element) != id) {
            continue;
        }
        const auto* preset = cell->element.get();
        const bool right = preset->isJump() || toMarker(preset)->isRightMarker();
        auto* measure = right ? last : first;
        for (const auto* element : measure->el()) {
            if (element && repeatKey(*element) == id) {
                return muse::qtrc("reprise/repeats", "This symbol is already in the measure.");
            }
        }
        return repeatEdit(notation, [&] {
            EngravingItem* e = preset->clone();
            e->setScore(score);
            e->setOwnershipParent(measure);
            e->setTrack(0);
            e->styleChanged();
            score->undoAddElement(e);
        }) ? QString() : muse::qtrc("reprise/repeats", "Could not edit the score.");
    }
    return muse::qtrc("reprise/repeats", "This symbol is unavailable.");
}
}

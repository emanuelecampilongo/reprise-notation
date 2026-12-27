// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>
#include <chrono>
#include <algorithm>
#include <map>
#include <tuple>
#include <QDir>
#include <QFile>
#include <QJSEngine>
#include <QMouseEvent>
#include "scriptedpointertool.h"
#include "pointertoolrouter.h"
#include "notationscene/qml/MuseScore/NotationScene/tests/mocks/controlledviewmock.h"

#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/input.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/editing/editclef.h"
#include "engraving/editing/edittuplet.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/tempotext.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/dom/key.h"
#include "engraving/dom/keylist.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/dom/timesig.h"
#include "engraving/tests/utils/scorerw.h"
#include "global/modularity/ioc.h"
#include "notation/internal/notation.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/internal/notationundostack.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationselectionrangemock.h"
#include "project/tests/mocks/projectsessionmock.h"
#include "staffnotationedits.h"
#include "anchoredmark.h"
#include "durationreflow.h"
#include "boundedstaffcopy.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/tie.h"
#include "boundedkeyedit.h"
#include "boundedmeteredit.h"
#include "typedtempo.h"
#include "engraving/dom/factory.h"
#include "repeatendingedits.h"
#include "engraving/dom/volta.h"
#include "engraving/dom/spannermap.h"
#include "engraving/dom/repeatlist.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/marker.h"
#include "repeatnavigation.h"

using namespace mu::engraving;
using namespace mu::notation;
using ::testing::NiceMock;
using ::testing::Return;

namespace reprise {
namespace {
class ScoreSource final : public IGetScore
{
public:
    Score* score() const override { return value; }
    muse::async::Notification scoreInited() const override { return {}; }
    Score* value = nullptr;
};

class StaffNotationEditsTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        score.reset(ScoreRW::readScore(muse::String(u"slur_data/addSlurs.mscx")));
        ASSERT_TRUE(score);
        auto* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
        ASSERT_TRUE(chord);
        auto* note = chord->upNote();
        ASSERT_TRUE(note);
        source.value = score.get();
        undo = std::make_shared<NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
        ON_CALL(*project, currentNotation()).WillByDefault(Return(notation));
        ON_CALL(*notation, interaction()).WillByDefault(Return(interaction));
        ON_CALL(*notation, elements()).WillByDefault(Return(elements));
        ON_CALL(*notation, undoStack()).WillByDefault(Return(undo));
        ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
        ON_CALL(*selection, element()).WillByDefault(Return(note));
        ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    }

    std::unique_ptr<MasterScore> score;
    ScoreSource source;
    std::shared_ptr<NotationUndoStack> undo;
    std::shared_ptr<NiceMock<mu::project::ProjectSessionMock> > project =
        std::make_shared<NiceMock<mu::project::ProjectSessionMock> >();
    std::shared_ptr<NiceMock<NotationMock> > notation = std::make_shared<NiceMock<NotationMock> >();
    std::shared_ptr<NiceMock<NotationElementsMock> > elements = std::make_shared<NiceMock<NotationElementsMock> >();
    std::shared_ptr<NiceMock<NotationInteractionMock> > interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
    std::shared_ptr<NiceMock<NotationSelectionMock> > selection = std::make_shared<NiceMock<NotationSelectionMock> >();
};

TEST(StaffCopyTargetTests, InterstaffPointResolvesWholeMeasureAndRejectsAnOverlappingOrOutOfScoreTarget)
{
    const std::unique_ptr<MasterScore> score(ScoreRW::readScore(muse::String(u"spanners_data/glissando01.mscx")));
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), 2u);
    const auto* a = score->firstMeasure();
    const auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && b->system());
    const auto* system = b->system();
    const auto topBounds = system->staff(0)->bbox().translated(system->canvasPos());
    const auto secondBounds = system->staff(1)->bbox().translated(system->canvasPos());
    ASSERT_GT(secondBounds.top(), topBounds.bottom());
    const auto x = b->canvasBoundingRect().center().x();
    const muse::PointF between(x, topBounds.bottom() + (secondBounds.top() - topBounds.bottom()) * 0.4);
    const CopyArea source{a->tick(), a->ticks(), 0, 2};
    const CopyArea target{b->tick(), a->ticks(), 0, 2};
    EXPECT_EQ(measureAlignedCopyTargetAt(*score, source, between, CopyAlignment::WholeMeasures), std::optional(target));
    EXPECT_EQ(measureAlignedCopyTargetAt(*score, source, between, CopyAlignment::PreserveBeatOffsets), std::optional(target));
    const muse::PointF lowerStaff(x, secondBounds.center().y());
    EXPECT_FALSE(measureAlignedCopyTargetAt(*score, source, lowerStaff, CopyAlignment::WholeMeasures));
    const muse::PointF inSource(a->canvasBoundingRect().center().x(), topBounds.center().y());
    EXPECT_FALSE(measureAlignedCopyTargetAt(*score, source, inSource, CopyAlignment::WholeMeasures));
    const muse::PointF outside(-100, -100);
    EXPECT_FALSE(measureAlignedCopyTargetAt(*score, source, outside, CopyAlignment::WholeMeasures));
}

TEST_F(StaffNotationEditsTests, NativeAlignedCopyDelegatesOnlyAnUnchangedEligibleRangeAndCleansUpFailure)
{
    const auto* a = score->firstMeasure();
    const auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && b->system() && b->system()->staff(0));
    const auto offset = Fraction(5, 8);
    const auto length = Fraction(1, 8);
    const CopyArea src{a->tick() + offset, length, 0, 1};
    const CopyArea dst{b->tick() + offset, length, 0, 1};
    const auto undoBefore = undo->currentStateIndex();
    const muse::PointF position(b->canvasBoundingRect().center().x(),
                                b->system()->staff(0)->bbox().center().y() + b->system()->canvasPos().y());
    const auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, canCopy()).WillByDefault(Return(muse::make_ok()));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(src.tick));
    ON_CALL(*range, endTick()).WillByDefault(Return(src.tick + src.length));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    auto* start = score->tick2segment(src.tick, false, SegmentType::ChordRest);
    auto* end = score->tick2segment(src.tick + length, false, SegmentType::ChordRest);
    ASSERT_TRUE(start && end);
    score->selection().setRange(start, end, 0, 1);
    score->selection().updateSelectedElements();
    const auto data = score->selection().mimeData();
    ASSERT_FALSE(data.empty());
    ON_CALL(*selection, mimeData()).WillByDefault(Return(data));

    EXPECT_EQ(nativeCopyableRange(notation, CopyAlignment::PreserveBeatOffsets), std::optional(src));
    EXPECT_FALSE(nativeCopyableRange(notation, CopyAlignment::WholeMeasures));
    EXPECT_EQ(nativeAlignedCopyTargetAt(*score, src, position), std::optional(dst));
    EXPECT_EQ(undo->currentStateIndex(), undoBefore);
    EXPECT_CALL(*interaction, startDropRange(src.tick, src.length, src.staff, src.staves, true)).Times(0);
    EXPECT_FALSE(dropNativeAlignedCopy(notation, src, dst, position, CopyAlignment::WholeMeasures));
    EXPECT_FALSE(dropNativeAlignedCopy(notation, src, src, position, CopyAlignment::PreserveBeatOffsets));
    EXPECT_FALSE(dropNativeAlignedCopy(notation, {src.tick + length, length, 0, 1}, dst,
                                      position, CopyAlignment::PreserveBeatOffsets));
    ::testing::Mock::VerifyAndClearExpectations(interaction.get());

    ::testing::InSequence order;
    EXPECT_CALL(*interaction, startDropRange(src.tick, src.length, src.staff, src.staves, true)).WillOnce(Return(true));
    EXPECT_CALL(*interaction, dropRange(data.toQByteArrayNoCopy(), position, false)).WillOnce(Return(false));
    EXPECT_CALL(*interaction, endDrop());
    EXPECT_FALSE(dropNativeAlignedCopy(notation, src, dst, position, CopyAlignment::PreserveBeatOffsets));
    EXPECT_EQ(undo->currentStateIndex(), undoBefore);
}

TEST_F(StaffNotationEditsTests, NativeAlignedCopyThroughNotationPreservesOffsetAndUsesOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && b->system() && b->system()->staff(0));
    const auto offset = Fraction(5, 8);
    const auto length = Fraction(1, 8);
    const CopyArea src{a->tick() + offset, length, 0, 1};
    const CopyArea dst{b->tick() + offset, length, 0, 1};
    auto* start = score->tick2segment(src.tick, false, SegmentType::ChordRest);
    auto* end = score->tick2segment(src.tick + length, false, SegmentType::ChordRest);
    ASSERT_TRUE(start && end && start->element(0) && start->element(0)->isChord());
    const int pitch = toChord(start->element(0))->upNote()->pitch();
    score->selection().setRange(start, end, 0, 1);
    score->selection().updateSelectedElements();
    // The test runner initializes engraving but not the notation module.
    // The real Notation constructor subscribes to canvasOrientation().
    struct ScopedNotationConfiguration {
        const std::string module = "reprise-native-copy-test";
        bool ownsExport = false;

        ScopedNotationConfiguration()
        {
            auto* ioc = muse::modularity::globalIoc();
            if (!ioc->resolve<INotationConfiguration>(module)) {
                ioc->registerExport<INotationConfiguration>(module,
                    std::make_shared<NiceMock<NotationConfigurationMock>>());
                ownsExport = true;
            }
        }

        ~ScopedNotationConfiguration()
        {
            if (ownsExport) {
                muse::modularity::globalIoc()->unregister<INotationConfiguration>(module);
            }
        }
    } configuration;
    ASSERT_TRUE(muse::modularity::globalIoc()->resolve<INotationConfiguration>(configuration.module));
    auto real = std::make_shared<Notation>(nullptr, score->iocContext(), score.get());
    const auto nativeUndo = real->undoStack();
    const auto before = nativeUndo->currentStateIndex();
    const muse::PointF position(b->canvasBoundingRect().center().x(),
                                b->system()->staff(0)->bbox().center().y() + b->system()->canvasPos().y());
    ASSERT_EQ(nativeCopyableRange(real, CopyAlignment::PreserveBeatOffsets), std::optional(src));
    ASSERT_EQ(nativeAlignedCopyTargetAt(*score, src, position), std::optional(dst));
    // Click near either end of the destination measure: keep the original
    // fractional beat offset, not the rhythmic onset under the pointer.
    for (double fraction : {0.15, 0.85}) {
        const auto bounds = b->canvasBoundingRect();
        const muse::PointF elsewhere(bounds.left() + bounds.width() * fraction, position.y());
        EXPECT_EQ(nativeAlignedCopyTargetAt(*score, src, elsewhere, true), std::optional(dst));
    }
    ASSERT_TRUE(dropNativeAlignedCopy(real, src, dst, position, CopyAlignment::PreserveBeatOffsets));
    const auto* pasted = score->tick2segment(dst.tick, false, SegmentType::ChordRest);
    ASSERT_TRUE(pasted && pasted->element(0) && pasted->element(0)->isChord());
    EXPECT_EQ(toChord(pasted->element(0))->upNote()->pitch(), pitch);
    EXPECT_EQ(toChord(pasted->element(0))->ticks(), length);
    EXPECT_EQ(nativeUndo->currentStateIndex(), before + 1);
    nativeUndo->undo(nullptr);
    EXPECT_EQ(nativeUndo->currentStateIndex(), before);
    EXPECT_FALSE(score->tick2segment(dst.tick, false, SegmentType::ChordRest));

    // The full Qt mouse sequence enters the installed profile script, invokes
    // the real scoped GestureHost, and uses the native notation copy/Undo path.
    // No OS-level input is synthesized by this test.
    class CopyPointerAdapter final : public PointerTool {
    public:
        CopyPointerAdapter(QJSEngine& engine, QJSValue callbacks, GestureHost& host, const INotationPtr& notation)
            : m_callbacks(std::move(callbacks)), m_host(host), m_notation(notation)
        {
            QJSEngine::setObjectOwnership(&host, QJSEngine::CppOwnership);
            m_port = engine.newQObject(&host);
        }
        bool begin(const QMouseEvent& event) override {
            m_host.open(m_notation);
            return call(QStringLiteral("begin"), event).toBool();
        }
        void move(const QMouseEvent& event) override { call(QStringLiteral("move"), event); }
        void finish(const QMouseEvent& event) override {
            m_host.setReleasePhase();
            call(QStringLiteral("finish"), event);
            m_host.clear();
        }
        void cancel() override { m_host.clear(); }
        void resetInputState() override { m_callbacks.property(QStringLiteral("inputReset")).call(); }
    private:
        QJSValue call(const QString& name, const QMouseEvent& event) {
            const auto response = m_callbacks.property(name).call({m_port, event.position().x(), event.position().y(),
                event.type() == QEvent::MouseButtonDblClick, QString(), profileModifiers(event.modifiers()), false});
            EXPECT_FALSE(response.isError()) << response.toString().toStdString();
            return response;
        }
        QJSValue m_callbacks, m_port;
        GestureHost& m_host;
        INotationPtr m_notation;
    };

    QJSEngine engine;
    auto registry = engine.newObject();
    engine.globalObject().setProperty(QStringLiteral("modules"), registry);
    ASSERT_FALSE(engine.evaluate(QStringLiteral("function require(key) { return modules[key]; }")).isError());
    const auto load = [&](const QString& name) -> QJSValue {
        // On a separate QA machine the compiled source-data path can name an
        // earlier checkout. Point this integration case at the exact installed
        // candidate bundle if supplied; otherwise use the current source tree.
        const auto candidate = qEnvironmentVariable("REPRISE_QA_BUNDLE_ROOT");
        const auto product = candidate.isEmpty() ? QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../product-info")
                             : QDir(candidate).filePath(QStringLiteral("product-info"));
        QFile file(QDir(product).filePath(name));
        if (!file.open(QIODevice::ReadOnly)) return {};
        return engine.evaluate(QStringLiteral("(function(){let exports = {};\n") + QString::fromUtf8(file.readAll())
                               + QStringLiteral("\nreturn exports;})()"), file.fileName());
    };
    for (const QString& key : {QStringLiteral("./score-shortcuts.js"), QStringLiteral("./selected-tab-edit.js"),
            QStringLiteral("./finale-beam-policy.js"), QStringLiteral("./backward-tie.js"),
            QStringLiteral("./tie-direction.js"), QStringLiteral("./finale-pointer-policy.js"),
            QStringLiteral("./sticky-articulation-policy.js"), QStringLiteral("../metatools/policy.js"),
            QStringLiteral("./sticky-articulation-routing.js")}) {
        const auto exports = load(key.startsWith(QStringLiteral("./")) ? key.mid(2) : key);
        ASSERT_TRUE(exports.isObject() && !exports.isError()) << key.toStdString() << ": " << exports.toString().toStdString();
        registry.setProperty(key, exports);
    }
    const auto callbacks = load(QStringLiteral("finale-pointer.js"));
    ASSERT_TRUE(callbacks.property(QStringLiteral("begin")).isCallable()) << callbacks.toString().toStdString();
    NiceMock<ControlledViewMock> view;
    NiceMock<NotationConfigurationMock> config;
    ON_CALL(view, notationInteraction()).WillByDefault(Return(real->interaction()));
    ON_CALL(view, currentScaling()).WillByDefault(Return(1.0));
    ON_CALL(view, toLogical(::testing::A<const QPointF&>())).WillByDefault([](const QPointF& point) {
        return muse::PointF(point.x(), point.y());
    });
    GestureHost host(view, config);
    PointerToolRouter router;
    router.setTool(std::make_shared<CopyPointerAdapter>(engine, callbacks, host, real));
    auto reselect = [&]() {
        auto* srcStart = score->tick2segment(src.tick, false, SegmentType::ChordRest);
        auto* srcEnd = score->tick2segment(src.tick + src.length, false, SegmentType::ChordRest);
        score->selection().setRange(srcStart, srcEnd, 0, 1);
        score->selection().updateSelectedElements();
    };
    const QPointF point(position.x(), position.y());
    const auto event = [&](QEvent::Type phase, Qt::MouseButtons buttons, Qt::KeyboardModifiers mods, const QPointF& p) {
        QMouseEvent mouse(phase, p, p, phase == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, mods);
        return router.handleEvent(mouse, true);
    };
    reselect();
    EXPECT_FALSE(event(QEvent::MouseButtonPress, Qt::LeftButton, Qt::AltModifier, point));
    EXPECT_FALSE(event(QEvent::MouseButtonRelease, Qt::NoButton, Qt::AltModifier, point));
    EXPECT_EQ(nativeUndo->currentStateIndex(), before);
    ASSERT_TRUE(event(QEvent::MouseButtonPress, Qt::LeftButton, Qt::ControlModifier, point));
    ASSERT_TRUE(event(QEvent::MouseMove, Qt::LeftButton, Qt::NoModifier, point));
    ASSERT_TRUE(event(QEvent::MouseButtonRelease, Qt::NoButton, Qt::ControlModifier, point));
    EXPECT_EQ(nativeUndo->currentStateIndex(), before);
    ASSERT_TRUE(event(QEvent::MouseButtonPress, Qt::LeftButton, Qt::ControlModifier, point));
    ASSERT_TRUE(event(QEvent::MouseButtonRelease, Qt::NoButton, Qt::ControlModifier, point));
    const auto* clickedPaste = score->tick2segment(dst.tick, false, SegmentType::ChordRest);
    ASSERT_TRUE(clickedPaste && clickedPaste->element(0) && clickedPaste->element(0)->isChord());
    EXPECT_EQ(toChord(clickedPaste->element(0))->upNote()->pitch(), pitch);
    EXPECT_EQ(nativeUndo->currentStateIndex(), before+1);
    nativeUndo->undo(nullptr);
    EXPECT_EQ(nativeUndo->currentStateIndex(), before);
    EXPECT_FALSE(score->tick2segment(dst.tick, false, SegmentType::ChordRest));

    // Both conventional two-staff fixtures have a four-measure score. One
    // contains different passages in m2 and m3; the other has material in
    // both staves and voices. Copy the original m2-m3 rather than letting an
    // overlapping destination change the second half of the source mid-copy.
    for (const auto* fixture : {"copypaste50.mscx", "copypaste22.mscx"}) {
        SCOPED_TRACE(fixture);
        const auto path = QStringLiteral("copypaste_data/") + QString::fromLatin1(fixture);
        const std::unique_ptr<MasterScore> multi(ScoreRW::readScore(muse::String::fromQString(path)));
        ASSERT_TRUE(multi);
        ASSERT_EQ(multi->nstaves(), 2u);
        auto* m1 = multi->firstMeasure();
        auto* m2 = m1 ? m1->nextMeasure() : nullptr;
        auto* m3 = m2 ? m2->nextMeasure() : nullptr;
        auto* m4 = m3 ? m3->nextMeasure() : nullptr;
        ASSERT_TRUE(m1 && m2 && m3 && m4 && !m4->nextMeasure());
        const auto passageLength = m4->tick() - m2->tick();
        const CopyArea from{m2->tick(), passageLength, 0, 2};
        const CopyArea right{m3->tick(), passageLength, 0, 2};
        const CopyArea left{m1->tick(), passageLength, 0, 2};
        const auto multiReal = std::make_shared<Notation>(nullptr, multi->iocContext(), multi.get());
        ON_CALL(view, notationInteraction()).WillByDefault(Return(multiReal->interaction()));
        router.setTool(std::make_shared<CopyPointerAdapter>(engine, callbacks, host, multiReal));
        const auto multiUndo = multiReal->undoStack();
        const auto multiBefore = multiUndo->currentStateIndex();
        const auto selectPassage = [&] {
            multi->selection().setRange(m2->first(SegmentType::ChordRest), m4->first(SegmentType::ChordRest), 0, 2);
            multi->selection().updateSelectedElements();
        };
        const auto pointInBar = [](Measure* measure, staff_idx_t staff, double horizontal) {
            const auto* system = measure->system();
            const auto bounds = measure->canvasBoundingRect();
            return muse::PointF(bounds.left() + bounds.width() * horizontal,
                                system->staff(staff)->bbox().center().y() + system->canvasPos().y());
        };
        using Entry = std::tuple<track_idx_t, int, int, bool, std::vector<int>>;
        const auto entries = [multiScore = multi.get()](Measure* measure) {
            std::vector<Entry> result;
            for (auto* seg = measure->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
                for (track_idx_t track = 0; track < multiScore->nstaves() * VOICES; ++track) {
                    const auto* item = seg->element(track);
                    if (!item || !item->isChordRest()) continue;
                    if (item->isRest() && toRest(item)->isGap()) continue;
                    const auto* cr = toChordRest(item);
                    std::vector<int> pitches;
                    if (item->isChord()) {
                        for (const auto* note : toChord(item)->notes()) pitches.push_back(note->pitch());
                    }
                    std::sort(pitches.begin(), pitches.end());
                    result.emplace_back(track, (seg->tick() - measure->tick()).ticks(), cr->ticks().ticks(),
                                        item->isRest(), std::move(pitches));
                }
            }
            return result;
        };
        selectPassage();
        ASSERT_EQ(nativeCopyableRange(multiReal, CopyAlignment::WholeMeasures), std::optional(from));
        const auto original1 = entries(m1), original2 = entries(m2), original3 = entries(m3), original4 = entries(m4);
        ASSERT_NE(original2, original3);
        const auto assertOriginal = [&] {
            EXPECT_EQ(entries(m1), original1);
            EXPECT_EQ(entries(m2), original2);
            EXPECT_EQ(entries(m3), original3);
            EXPECT_EQ(entries(m4), original4);
            EXPECT_EQ(multiUndo->currentStateIndex(), multiBefore);
        };
        EXPECT_FALSE(nativeAlignedCopyTargetAt(*multi, from, pointInBar(m3, 0, 0.8)));
        EXPECT_FALSE(nativeAlignedCopyTargetAt(*multi, from, pointInBar(m2, 0, 0.7), true)); // exact self
        EXPECT_FALSE(nativeAlignedCopyTargetAt(*multi, from, pointInBar(m3, 1, 0.7), true)); // two staves do not fit
        EXPECT_FALSE(nativeAlignedCopyTargetAt(*multi, from, pointInBar(m4, 0, 0.7), true)); // two measures do not fit
        for (const auto fraction : {0.25, 0.8}) {
            EXPECT_EQ(nativeAlignedCopyTargetAt(*multi, from, pointInBar(m3, 0, fraction), true), std::optional(right));
            EXPECT_EQ(nativeAlignedCopyTargetAt(*multi, from, pointInBar(m1, 0, fraction), true), std::optional(left));
        }
        EXPECT_FALSE(dropNativeAlignedCopy(multiReal, from, right, pointInBar(m3, 0, 0.8), CopyAlignment::WholeMeasures));
        assertOriginal();
        // Full Qt gesture -> installed plugin -> scoped native range-copy API.
        // Move right into the selected range, then Undo and move left.
        for (bool moveRight : {true, false}) {
            selectPassage();
            const auto canvas = pointInBar(moveRight ? m3 : m1, 0, 0.8);
            const QPointF click(canvas.x(), canvas.y());
            ASSERT_TRUE(event(QEvent::MouseButtonPress, Qt::LeftButton, Qt::ControlModifier, click));
            ASSERT_TRUE(event(QEvent::MouseButtonRelease, Qt::NoButton, Qt::ControlModifier, click));
            EXPECT_EQ(entries(moveRight ? m3 : m1), original2);
            auto expectedSecond = original3;
            if (!moveRight && QString::fromLatin1(fixture) == QStringLiteral("copypaste22.mscx")) {
                // Native paste retains a destination voice when the source
                // measure has no entries in that voice. In this fixture, m3
                // has no voice 2 and the original m2 has exactly two. This
                // scoped copy must not erase either unrelated target entry.
                ASSERT_TRUE(std::none_of(original3.begin(), original3.end(), [](const Entry& entry) {
                    return std::get<0>(entry) == 1;
                }));
                for (const auto& entry : original2) {
                    if (std::get<0>(entry) == 1) expectedSecond.push_back(entry);
                }
                ASSERT_EQ(expectedSecond.size(), original3.size() + 2u);
                std::sort(expectedSecond.begin(), expectedSecond.end(), [](const Entry& a, const Entry& b) {
                    return std::tie(std::get<1>(a), std::get<0>(a)) < std::tie(std::get<1>(b), std::get<0>(b));
                });
            }
            EXPECT_EQ(entries(moveRight ? m4 : m2), expectedSecond);
            EXPECT_EQ(entries(moveRight ? m2 : m3), moveRight ? original2 : original3);
            EXPECT_EQ(entries(moveRight ? m1 : m4), moveRight ? original1 : original4);
            EXPECT_EQ(multiUndo->currentStateIndex(), multiBefore + 1);
            multiUndo->undo(nullptr);
            assertOriginal();
        }
        // A single-staff selection copied to a different staff at the same
        // ticks must start on the independently clicked staff. The second
        // fixture has cross-staff slurs; use the ordinary two-part fixture
        // here to test staff placement without conflating linked anchors.
        if (QString::fromLatin1(fixture) == QStringLiteral("copypaste50.mscx")) {
            multi->selection().setRange(m2->first(SegmentType::ChordRest), m4->first(SegmentType::ChordRest), 0, 1);
            multi->selection().updateSelectedElements();
            const CopyArea oneStaff{from.tick, from.length, 0, 1};
            const CopyArea otherStaff{from.tick, from.length, 1, 1};
            const auto canvas = pointInBar(m2, 1, 0.8);
            ASSERT_EQ(nativeAlignedCopyTargetAt(*multi, oneStaff, canvas, true), std::optional(otherStaff));
            const QPointF click(canvas.x(), canvas.y());
            ASSERT_TRUE(event(QEvent::MouseButtonPress, Qt::LeftButton, Qt::ControlModifier, click));
            ASSERT_TRUE(event(QEvent::MouseButtonRelease, Qt::NoButton, Qt::ControlModifier, click));
            auto expected = [](const std::vector<Entry>& original) {
                std::vector<Entry> both;
                for (auto entry : original) {
                    if (std::get<0>(entry) >= VOICES) continue;
                    both.push_back(entry);
                    std::get<0>(entry) += VOICES;
                    both.push_back(entry);
                }
                return both;
            };
            EXPECT_EQ(entries(m2), expected(original2));
            EXPECT_EQ(entries(m3), expected(original3));
            EXPECT_EQ(entries(m1), original1);
            EXPECT_EQ(entries(m4), original4);
            EXPECT_EQ(multiUndo->currentStateIndex(), multiBefore + 1);
            multiUndo->undo(nullptr);
            assertOriginal();
        }
        router.setTool(std::make_shared<CopyPointerAdapter>(engine, callbacks, host, real));
        ON_CALL(view, notationInteraction()).WillByDefault(Return(real->interaction()));
    }
}

TEST_F(StaffNotationEditsTests, PartialMeasureCopyPreservesBeatOffsetAndUndoIntoAnUnsplitRest)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b);
    const auto offset = Fraction(5, 8);
    const auto length = Fraction(1, 8);
    const CopyArea src{a->tick() + offset, length, 0, 1};
    const CopyArea dst{b->tick() + offset, length, 0, 1};
    const auto undoBefore = undo->currentStateIndex();
    auto* srcStart = score->tick2segment(src.tick, false, SegmentType::ChordRest);
    auto* srcEnd = score->tick2segment(src.tick + length, false, SegmentType::ChordRest);
    ASSERT_TRUE(srcStart && srcEnd && srcStart->element(0) && srcStart->element(0)->isChord());
    const int expectedPitch = toChord(srcStart->element(0))->upNote()->pitch();
    auto* destFirst = b->first(SegmentType::ChordRest);
    ASSERT_TRUE(destFirst && destFirst->element(0) && destFirst->element(0)->isChord());
    const auto oldEntry = destFirst->element(0);
    const auto oldLength = toChord(oldEntry)->ticks();

    EXPECT_FALSE(measureAlignedCopyTarget(*score, src, b->tick(), 0));
    EXPECT_FALSE(measureAlignedCopyTarget(*score, src, a->tick(), 0, CopyAlignment::PreserveBeatOffsets));
    EXPECT_FALSE(measureAlignedCopyTarget(*score, src, dst.tick, 0, CopyAlignment::PreserveBeatOffsets));
    EXPECT_FALSE(measureAlignedCopyTarget(*score, {a->tick() + Fraction(1, 4), length, 0, 1},
                                                 b->tick(), 0, CopyAlignment::PreserveBeatOffsets));
    EXPECT_EQ(measureAlignedCopyTarget(*score, src, b->tick(), 0, CopyAlignment::PreserveBeatOffsets), std::optional(dst));
    ASSERT_TRUE(b->system() && b->system()->staff(0));
    const muse::PointF point(b->canvasBoundingRect().center().x(), b->system()->staff(0)->bbox().center().y()
                              + b->system()->canvasPos().y());
    EXPECT_EQ(measureAlignedCopyTargetAt(*score, src, point, CopyAlignment::PreserveBeatOffsets), std::optional(dst));
    EXPECT_FALSE(measureAlignedCopyTargetAt(*score, src, point, CopyAlignment::WholeMeasures));
    EXPECT_FALSE(score->tick2segment(dst.tick, false, SegmentType::ChordRest));
    EXPECT_EQ(undo->currentStateIndex(), undoBefore); // Preview wrote nothing.

    score->selection().setRange(srcStart, srcEnd, 0, 1);
    score->selection().updateSelectedElements();
    const auto data = score->selection().mimeData();
    ASSERT_FALSE(data.empty());
    EXPECT_FALSE(pasteMeasureAlignedCopy(*score, *undo, src, {dst.tick + length, length, 0, 1}, data));
    ASSERT_TRUE(pasteMeasureAlignedCopy(*score, *undo, src, dst, data));
    auto* pasted = score->tick2segment(dst.tick, false, SegmentType::ChordRest);
    ASSERT_TRUE(pasted && pasted->element(0) && pasted->element(0)->isChord());
    EXPECT_EQ(toChord(pasted->element(0))->upNote()->pitch(), expectedPitch);
    EXPECT_EQ(toChord(pasted->element(0))->ticks(), length);
    EXPECT_EQ(destFirst->element(0), oldEntry);
    EXPECT_EQ(toChord(oldEntry)->ticks(), oldLength);
    EXPECT_EQ(toChord(srcStart->element(0))->upNote()->pitch(), expectedPitch);
    EXPECT_EQ(undo->currentStateIndex(), undoBefore + 1);
    undo->undo(nullptr);
    EXPECT_FALSE(score->tick2segment(dst.tick, false, SegmentType::ChordRest));
    EXPECT_EQ(destFirst->element(0), oldEntry);
    EXPECT_EQ(undo->currentStateIndex(), undoBefore);
}

TEST_F(StaffNotationEditsTests, FilteredPassageCopiesMatchingMarksInOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b);
    auto* start = a->first(SegmentType::ChordRest);
    auto* end = b->first(SegmentType::ChordRest);
    ASSERT_TRUE(start && end && start->element(0) && start->element(0)->isChord()
                && end->element(0) && end->element(0)->isChord());
    auto* from = toChord(start->element(0));
    auto* dest = toChord(end->element(0));
    const auto duration = dest->ticks();
    const auto pitch = dest->upNote()->pitch();
    const auto marks = dest->articulations().size();
    const CopyArea src{a->tick(), a->ticks(), 0, 1};
    const CopyArea dst{b->tick(), b->ticks(), 0, 1};
    ASSERT_TRUE(measureBoundariesMatch(*score, src, dst));
    EXPECT_FALSE(measureBoundariesMatch(*score, src, src));
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture markings"));
    auto* mark = Factory::createArticulation(score->dummy());
    mark->setSymId(SymId::articStaccatoAbove);
    mark->setOwnershipParent(from);
    mark->setTrack(from->track());
    score->undoAddElement(mark);
    auto* dynamic = Factory::createDynamic(score->dummy());
    dynamic->setOwnershipParent(start);
    dynamic->setTrack(from->track());
    dynamic->setDynamicType(DynamicType::F);
    score->undoAddElement(dynamic);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();

    EXPECT_EQ(copyAreaMarkings(*score, *undo, src, src, true, true), 0u);
    EXPECT_EQ(copyAreaMarkings(*score, *undo, src, dst, false, false), 0u);
    ASSERT_EQ(copyAreaMarkings(*score, *undo, src, dst, true, true), 2u);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    EXPECT_EQ(dest->articulations().size(), marks + 1);
    EXPECT_EQ(dest->ticks(), duration);
    EXPECT_EQ(dest->upNote()->pitch(), pitch);
    EXPECT_EQ(copyAreaMarkings(*score, *undo, src, dst, true, true), 0u);
    undo->undo(nullptr);
    EXPECT_EQ(dest->articulations().size(), marks);
    EXPECT_FALSE(end->findAnnotation(ElementType::DYNAMIC, dest->track(), dest->track()));
}

TEST_F(StaffNotationEditsTests, DurationReflowPreviewIsReadOnlyAndSplitIsOneUndo)
{
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* second = first->nextMeasure();
    const auto position = first->tick() + Fraction(3, 4);

    const auto* slot = first->findSegment(SegmentType::ChordRest, position);
    auto* item = slot ? slot->element(0) : nullptr;
    ASSERT_TRUE(item && item->isChord());
    auto* original = toChord(item);
    const auto revision = undo->currentStateIndex();
    EXPECT_TRUE(durationReflowPreview(original, 1, 3, 0).isEmpty());
    EXPECT_TRUE(durationReflowPreview(original, 1, 4, 0).isEmpty());
    const auto preview = durationReflowPreview(original, 1, 2, 0);
    ASSERT_EQ(preview.value("measures").toInt(), 2);
    EXPECT_EQ(preview.value("split").toInt(), 1);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_FALSE(original->upNote()->tieFor());
    EXPECT_EQ(applyDurationReflow(notation, original, 1, 2, 0), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(original->upNote()->tieFor() && original->upNote()->tieFor()->endNote());
    EXPECT_EQ(original->upNote()->tieFor()->endNote()->tick(), second->tick());

    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(original->ticks(), Fraction(1, 4));
    EXPECT_FALSE(original->upNote()->tieFor());
    ASSERT_TRUE(second->first(SegmentType::ChordRest)->element(0));
    EXPECT_TRUE(toChordRest(second->first(SegmentType::ChordRest)->element(0))->isFullMeasureRest());
}

TEST_F(StaffNotationEditsTests, InsertBeforeShiftPreservesTheExistingNoteAndIsOneUndo)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* second = first->nextMeasure();
    const auto tick = first->tick() + Fraction(3, 4);
    auto* precedingSegment = first->findSegment(SegmentType::ChordRest, first->tick());
    ASSERT_TRUE(precedingSegment && precedingSegment->element(0));
    auto* preceding = precedingSegment->element(0);
    auto* origin = first->findSegment(SegmentType::ChordRest, tick);
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isChord());
    auto* original = toChord(origin->element(0));
    auto* originalNote = original->upNote();
    const auto originalPitch = originalNote->pitch();
    auto* secondStart = second->findSegment(SegmentType::ChordRest, second->tick());
    ASSERT_TRUE(secondStart && secondStart->element(0) && secondStart->element(0)->isRest());
    auto* originalRest = secondStart->element(0);
    auto& input = score->inputState();
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setSegment(origin);
    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    const auto revision = undo->currentStateIndex();
    const std::vector<Pitch> notes{{67, 82}};
    const auto expected = capture();
    const auto preview = previewRhythmicInsertBefore(expected, capture, 4, 0, notes);
    ASSERT_EQ(preview.value("measures").toInt(), 2);
    EXPECT_EQ(preview.value("moved").toInt(), 1);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(secondStart->element(0), originalRest);
    EXPECT_TRUE(previewRhythmicInsertBefore(expected, capture, 1, 0, notes).isEmpty());

    input.setSegment(secondStart);
    input.setSegment(origin);
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 4, 0, notes), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);

    const auto fresh = capture();
    EXPECT_EQ(applyRhythmicInsertBefore(fresh, capture, 4, 0, {{67, 82}, {67, 85}}), EntryResult::Invalid);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    int reads = 0;
    const auto revokesWhilePreparing = [&]() -> Target { return reads++ == 0 ? fresh : Target{}; };
    EXPECT_EQ(applyRhythmicInsertBefore(fresh, revokesWhilePreparing, 4, 0, notes), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(origin->element(0), original);
    ASSERT_EQ(applyRhythmicInsertBefore(fresh, capture, 4, 0, notes), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(origin->element(0) && origin->element(0)->isChord());
    EXPECT_EQ(toChord(origin->element(0))->upNote()->pitch(), 67);
    EXPECT_EQ(toChord(origin->element(0))->ticks(), Fraction(1, 4));
    EXPECT_EQ(secondStart->element(0), original);
    EXPECT_EQ(original->upNote(), originalNote);
    EXPECT_EQ(originalNote->pitch(), originalPitch);
    EXPECT_EQ(original->ticks(), Fraction(1, 4));
    EXPECT_EQ(first->first(SegmentType::ChordRest)->element(0), preceding);
    EXPECT_EQ(score->inputState().tick(), second->tick());
    EXPECT_EQ(first->ticks(), Fraction(1, 1));
    EXPECT_EQ(second->ticks(), Fraction(1, 1));
    const auto* inserted = origin->element(0);
    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(secondStart->element(0), originalRest);
    undo->undoRedoToIndex(revision + 1, &ed);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(secondStart->element(0), original);

    score->inputState().setNoteEntryMode(true);
    score->inputState().setTrack(0);
    score->inputState().setSegment(origin);
    const auto occupied = capture();
    EXPECT_TRUE(previewRhythmicInsertBefore(occupied, capture, 4, 0, notes).isEmpty());
    EXPECT_EQ(applyRhythmicInsertBefore(occupied, capture, 4, 0, notes), EntryResult::Unsupported);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(secondStart->element(0), original);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
}

TEST_F(StaffNotationEditsTests, InsertBeforeCascadesThroughOccupiedMeasureOnlyWithTerminalRest)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && first->nextMeasure()->nextMeasure());
    auto* second = first->nextMeasure();
    auto* third = second->nextMeasure();
    auto* origin = first->findSegment(SegmentType::ChordRest, first->tick() + Fraction(3, 4));
    auto* secondStart = second->findSegment(SegmentType::ChordRest, second->tick());
    auto* thirdStart = third->findSegment(SegmentType::ChordRest, third->tick());
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isChord());
    ASSERT_TRUE(secondStart && secondStart->element(0) && secondStart->element(0)->isRest());
    ASSERT_TRUE(thirdStart && thirdStart->element(0) && thirdStart->element(0)->isRest());
    auto* original = toChord(origin->element(0));
    auto* finalRest = thirdStart->element(0);
    score->inputState().setTrack(0);
    score->inputState().setNoteEntryMode(true);
    score->inputState().setSegment(secondStart);

    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    ASSERT_EQ(replacePlainRest(capture(), capture, TDuration(Fraction(1, 1)), {{71, 0}}), EntryResult::Applied);
    ASSERT_TRUE(secondStart->element(0) && secondStart->element(0)->isChord());
    auto* steady = toChord(secondStart->element(0));
    score->inputState().setSegment(origin);

    const auto cascade = RhythmicInsertSpill::ThroughOccupiedMeasures;
    finalRest->setVisible(false);
    EXPECT_TRUE(previewRhythmicInsertBefore(capture(), capture, 2, 0, {{67, 82}}, cascade).isEmpty());
    finalRest->setVisible(true);
    const auto expected = capture();
    const auto revision = undo->currentStateIndex();
    const std::vector<Pitch> notes{{67, 82}};
    EXPECT_TRUE(previewRhythmicInsertBefore(expected, capture, 4, 0, notes).isEmpty());
    const auto preview = previewRhythmicInsertBefore(expected, capture, 2, 0, notes, cascade);
    ASSERT_EQ(preview.value("measures").toInt(), 3);
    EXPECT_EQ(preview.value("moved").toInt(), 2);
    EXPECT_EQ(preview.value("split").toInt(), 2);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(secondStart->element(0), steady);
    EXPECT_EQ(thirdStart->element(0), finalRest);

    score->inputState().setSegment(secondStart);
    score->inputState().setSegment(origin);
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 2, 0, notes, cascade), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    ASSERT_EQ(applyRhythmicInsertBefore(capture(), capture, 2, 0, notes, cascade), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    auto* inserted = toChord(origin->element(0));
    EXPECT_EQ(inserted->upNote()->pitch(), 67);
    EXPECT_EQ(inserted->ticks(), Fraction(1, 4));
    ASSERT_TRUE(inserted->upNote()->tieFor() && inserted->upNote()->tieFor()->endNote());
    EXPECT_EQ(inserted->upNote()->tieFor()->endNote()->tick(), second->tick());
    EXPECT_EQ(original->tick(), second->tick() + Fraction(1, 4));
    EXPECT_EQ(original->ticks(), Fraction(1, 4));
    EXPECT_EQ(steady->tick(), second->tick() + Fraction(1, 2));
    EXPECT_EQ(steady->ticks(), Fraction(1, 2));
    ASSERT_TRUE(steady->upNote()->tieFor() && steady->upNote()->tieFor()->endNote());
    EXPECT_EQ(steady->upNote()->tieFor()->endNote()->tick(), third->tick());
    EXPECT_EQ(third->ticks(), Fraction(1, 1));

    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(secondStart->element(0), steady);
    EXPECT_EQ(steady->ticks(), Fraction(1, 1));
    EXPECT_FALSE(steady->upNote()->tieFor());
    EXPECT_EQ(thirdStart->element(0), finalRest);
    undo->undoRedoToIndex(revision + 1, &ed);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(original->tick(), second->tick() + Fraction(1, 4));
}

TEST_F(StaffNotationEditsTests, InsertBeforeTruncatesOnlyTheConfirmedVoiceAtTheBarline)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* second = first->nextMeasure();
    auto* origin = first->findSegment(SegmentType::ChordRest, first->tick());
    auto* tail = first->findSegment(SegmentType::ChordRest, first->tick() + Fraction(3, 4));
    auto* next = second->findSegment(SegmentType::ChordRest, second->tick());
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isRest());
    ASSERT_TRUE(tail && tail->element(0) && tail->element(0)->isChord());
    ASSERT_TRUE(next && next->element(0) && next->element(0)->isRest());
    auto* originalRest = toRest(origin->element(0));
    auto* oldLast = toChord(tail->element(0));
    auto* nextRest = next->element(0);

    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture second voice"));
    auto* voiceTwo = Factory::createChord(origin);
    voiceTwo->setTrack(1);
    voiceTwo->setDurationType(TDuration(Fraction(1, 1)));
    voiceTwo->setTicks(Fraction(1, 1));
    auto* secondVoiceNote = Factory::createNote(voiceTwo);
    voiceTwo->add(secondVoiceNote);
    secondVoiceNote->setNval(NoteVal(76), first->tick());
    score->undoAddCR(voiceTwo, first, first->tick());
    undo->commitChanges();
    ASSERT_EQ(origin->element(1), voiceTwo);

    score->inputState().setTrack(0);
    score->inputState().setNoteEntryMode(true);
    score->inputState().setSegment(origin);
    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    const auto truncate = RhythmicInsertSpill::TruncateAtMeasureEnd;
    const auto expected = capture();
    const auto revision = undo->currentStateIndex();
    const std::vector<Pitch> notes{{67, 82}};
    oldLast->setVisible(false);
    EXPECT_TRUE(previewRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate).isEmpty());
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate), EntryResult::Unsupported);
    EXPECT_EQ(tail->element(0), oldLast);
    oldLast->setVisible(true);

    const auto preview = previewRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate);
    ASSERT_EQ(preview.value("measures").toInt(), 1);
    EXPECT_EQ(preview.value("moved").toInt(), 1);
    EXPECT_EQ(preview.value("removed").toInt(), 1);
    EXPECT_EQ(preview.value("shortened").toInt(), 1);
    EXPECT_EQ(preview.value("split").toInt(), 0);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(origin->element(0), originalRest);
    EXPECT_EQ(tail->element(0), oldLast);

    score->inputState().setSegment(tail);
    score->inputState().setSegment(origin);
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);

    ASSERT_EQ(applyRhythmicInsertBefore(capture(), capture, 2, 0, notes, truncate), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(origin->element(0) && origin->element(0)->isChord());
    const auto* inserted = toChord(origin->element(0));
    EXPECT_EQ(inserted->upNote()->pitch(), 67);
    EXPECT_EQ(inserted->ticks(), Fraction(1, 2));
    EXPECT_EQ(originalRest->tick(), first->tick() + Fraction(1, 2));
    EXPECT_EQ(originalRest->ticks(), Fraction(1, 2));
    EXPECT_EQ(tail->element(0), nullptr);
    EXPECT_EQ(next->element(0), nextRest);
    EXPECT_EQ(origin->element(1), voiceTwo);
    EXPECT_EQ(voiceTwo->ticks(), Fraction(1, 1));
    EXPECT_EQ(voiceTwo->upNote(), secondVoiceNote);
    EXPECT_EQ(secondVoiceNote->pitch(), 76);
    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), originalRest);
    EXPECT_EQ(originalRest->ticks(), Fraction(3, 4));
    EXPECT_EQ(tail->element(0), oldLast);
    EXPECT_EQ(origin->element(1), voiceTwo);
    undo->undoRedoToIndex(revision + 1, &ed);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(tail->element(0), nullptr);
}

TEST_F(StaffNotationEditsTests, InsertBeforeTruncationShortensTheNewNoteWithoutTyingIt)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* origin = first->findSegment(SegmentType::ChordRest, first->tick() + Fraction(3, 4));
    auto* afterward = first->nextMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isChord());
    ASSERT_TRUE(afterward && afterward->element(0) && afterward->element(0)->isRest());
    auto* original = origin->element(0);
    auto* nextRest = afterward->element(0);
    score->inputState().setTrack(0);
    score->inputState().setNoteEntryMode(true);
    score->inputState().setSegment(origin);
    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    const auto truncate = RhythmicInsertSpill::TruncateAtMeasureEnd;
    const std::vector<Pitch> notes{{67, 82}};
    const auto preview = previewRhythmicInsertBefore(capture(), capture, 2, 0, notes, truncate);
    ASSERT_EQ(preview.value("removed").toInt(), 1);
    EXPECT_EQ(preview.value("shortened").toInt(), 1);
    EXPECT_EQ(preview.value("moved").toInt(), 0);
    const auto revision = undo->currentStateIndex();
    ASSERT_EQ(applyRhythmicInsertBefore(capture(), capture, 2, 0, notes, truncate), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(origin->element(0) && origin->element(0)->isChord());
    const auto* inserted = toChord(origin->element(0));
    EXPECT_EQ(inserted->ticks(), Fraction(1, 4));
    EXPECT_EQ(inserted->upNote()->pitch(), 67);
    EXPECT_FALSE(inserted->upNote()->tieFor());
    EXPECT_EQ(afterward->element(0), nextRest);
    EXPECT_EQ(score->inputState().segment(), origin);
    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(afterward->element(0), nextRest);
}

TEST_F(StaffNotationEditsTests, FullScoreRangeTransposesClosestAndRestoresBoundaryInOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* after = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && after);
    const auto start = b->tick();
    const auto end = after->tick();
    const auto* staff = score->staff(0);
    ASSERT_EQ(staff->concertKey(start), Key::C);
    auto* startSegment = b->first(SegmentType::ChordRest);
    auto* endSegment = after->first(SegmentType::ChordRest);
    ASSERT_TRUE(startSegment && endSegment);
    ASSERT_TRUE(startSegment->element(0) && endSegment->element(0));
    ASSERT_TRUE(startSegment->element(0)->isChord() && endSegment->element(0)->isChord());
    const auto* inside = toChord(startSegment->element(0))->upNote();
    const auto* outside = toChord(endSegment->element(0))->upNote();
    ASSERT_TRUE(inside && outside);
    const auto originalPitch = inside->pitch();
    const auto outsidePitch = outside->pitch();

    score->selection().setRange(startSegment, endSegment, 0, score->nstaves());
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(score->nstaves()));

    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(editor.keyMeasureCount(), 2);
    ASSERT_TRUE(editor.canTransposeSelectedKey());
    const auto context = editor.selectedKeyTransposeContext();
    EXPECT_TRUE(context.value(QStringLiteral("available")).toBool());
    EXPECT_TRUE(context.value(QStringLiteral("bounded")).toBool());
    EXPECT_EQ(context.value(QStringLiteral("measureCount")).toInt(), 2);
    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::FOURTH_VOICE, false);
    EXPECT_FALSE(editor.canTransposeSelectedKey());
    EXPECT_EQ(editor.selectedKeyTransposeContext().value(QStringLiteral("reason")).toString(), QStringLiteral("selection-filter"));
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("transpose-unavailable"));
    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::FOURTH_VOICE, true);

    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("stale"));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("applied"));
    EXPECT_EQ(inside->pitch(), originalPitch + 2);
    EXPECT_EQ(outside->pitch(), outsidePitch);
    EXPECT_EQ(staff->concertKey(start), Key::D);
    EXPECT_EQ(staff->concertKey(end), Key::C);
    EXPECT_EQ(score->selection().tickStart(), start);
    EXPECT_EQ(score->selection().tickEnd(), end);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(inside->pitch(), originalPitch);
    EXPECT_EQ(outside->pitch(), outsidePitch);
    EXPECT_EQ(staff->concertKey(start), Key::C);
}

TEST_F(StaffNotationEditsTests, AnchoredKeyTransposesOnlyUntilNextKeyAndPreservesSelection)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && c->nextMeasure());
    auto* staff = score->staff(0);
    const auto pitchAt = [](Measure* measure) -> Note* {
        auto* segment = measure->first(SegmentType::ChordRest);
        auto* item = segment ? segment->element(0) : nullptr;
        return item && item->isChord() ? toChord(item)->upNote() : nullptr;
    };
    auto* before = pitchAt(a);
    auto* inside = pitchAt(b);
    auto* after = pitchAt(c);
    ASSERT_TRUE(before && inside && after && staff);
    KeySigEvent boundary;
    boundary.setConcertKey(Key::G);
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture explicit key change"));
    auto* transaction = score->transactionManager()->currentTransaction();
    ASSERT_TRUE(transaction);
    EditKeySig::undoChangeKeySig(*transaction, score.get(), staff, c->tick(), boundary);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();
    const auto unchanged = before->pitch();
    const auto original = inside->pitch();
    const auto outside = after->pitch();
    const auto lastKey = staff->concertKey(c->tick());
    ASSERT_EQ(lastKey, Key::G);
    score->select(inside, SelectType::SINGLE, 0);
    ON_CALL(*selection, element()).WillByDefault(Return(inside));

    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_TRUE(editor.canTransposeSelectedKey());
    const auto context = editor.selectedKeyTransposeContext();
    EXPECT_TRUE(context.value(QStringLiteral("available")).toBool());
    EXPECT_FALSE(context.value(QStringLiteral("bounded")).toBool());
    EXPECT_EQ(context.value(QStringLiteral("measureCount")).toInt(), 1);
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    EXPECT_EQ(inside->pitch(), original + 2);
    EXPECT_EQ(before->pitch(), unchanged);
    EXPECT_EQ(after->pitch(), outside);
    EXPECT_EQ(staff->concertKey(c->tick()), lastKey);
    EXPECT_EQ(score->selection().element(), inside);
    undo->undo(nullptr);
    EXPECT_EQ(inside->pitch(), original);
    EXPECT_EQ(staff->concertKey(b->tick()), Key::C);
}

TEST_F(StaffNotationEditsTests, RangeKeySignatureWithoutTransposePreservesNotePitches)
{
    auto* start = score->firstMeasure();
    auto* last = start ? start->nextMeasure() : nullptr;
    auto* after = last ? last->nextMeasure() : nullptr;
    ASSERT_TRUE(start && last && after);
    const auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    const auto original = note->pitch();
    const auto before = score->staff(0)->keySigEvent(after->tick());
    EXPECT_EQ(changeBoundedConcertKey(*undo, *score, start->tick(), after->tick(), Key::G, false), KeyRangeResult::Applied);
    EXPECT_EQ(note->pitch(), original);
    EXPECT_EQ(score->staff(0)->concertKey(start->tick()), Key::G);
    EXPECT_EQ(score->staff(0)->keySigEvent(after->tick()), before);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(note->pitch(), original);
    EXPECT_EQ(score->staff(0)->concertKey(start->tick()), Key::C);
}

TEST_F(StaffNotationEditsTests, BoundedSignatureCanFollowADistantInstrumentChangeButNotIncludeIt)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d);
    auto* staff = score->staff(0);
    auto* part = staff->part();
    ASSERT_NE(part->instrument(), nullptr);
    part->setInstrument(*part->instrument(), b->tick());
    ASSERT_EQ(part->instruments().size(), 2u);

    const auto old = staff->keySigEvent(c->tick());
    const auto after = staff->keySigEvent(d->tick());
    const auto past = staff->keySigEvent(b->tick());
    EXPECT_EQ(changeBoundedConcertKey(*undo, *score, a->tick(), b->tick(), Key::D, false), KeyRangeResult::Unsupported);
    EXPECT_EQ(changeBoundedConcertKey(*undo, *score, b->tick(), c->tick(), Key::D, false), KeyRangeResult::Unsupported);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(staff->keySigEvent(b->tick()), past);
    ASSERT_EQ(changeBoundedConcertKey(*undo, *score, c->tick(), d->tick(), Key::D, false), KeyRangeResult::Applied);
    EXPECT_EQ(staff->concertKey(c->tick()), Key::D);
    EXPECT_EQ(staff->keySigEvent(d->tick()), after);
    EXPECT_EQ(staff->keySigEvent(d->tick()).key(), after.key());
    EXPECT_EQ(staff->keySigEvent(b->tick()), past);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(staff->keySigEvent(c->tick()), old);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(StaffNotationEditsTests, TransposeAfterDistantInstrumentChangePreservesOtherMeasures)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d);
    auto* staff = score->staff(0);
    auto* part = staff->part();
    ASSERT_NE(part->instrument(), nullptr);
    part->setInstrument(*part->instrument(), b->tick());
    ASSERT_EQ(part->instruments().size(), 2u);
    const auto pitchAt = [](Measure* measure) -> Note* {
        auto* segment = measure->first(SegmentType::ChordRest);
        auto* item = segment ? segment->element(0) : nullptr;
        return item && item->isChord() ? toChord(item)->upNote() : nullptr;
    };
    auto* before = pitchAt(b);
    auto* inside = pitchAt(c);
    auto* after = pitchAt(d);
    ASSERT_TRUE(before && inside && after);
    const int oldBefore = before->pitch(), oldInside = inside->pitch(), oldAfter = after->pitch();
    KeyRangeIssue issue = KeyRangeIssue::None;
    EXPECT_EQ(keyTransposeSpanResult(*score, a->tick(), b->tick(), &issue), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::InstrumentAtEnd);
    EXPECT_EQ(keyTransposeSpanResult(*score, a->tick(), b->tick(), &issue, {true, true}), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::InstrumentAtEnd); // No explicit boundary key.
    EXPECT_EQ(keyTransposeSpanResult(*score, b->tick(), c->tick(), &issue), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::InstrumentAtStart);
    EXPECT_EQ(keyTransposeSpanResult(*score, a->tick(), c->tick(), &issue), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::InstrumentInside);
    EXPECT_EQ(keyTransposeSpanResult(*score, c->tick(), d->tick(), &issue), KeyRangeResult::Applied);
    EXPECT_EQ(issue, KeyRangeIssue::None);
    ASSERT_TRUE(canTransposeKeySpan(*score, c->tick(), d->tick()));
    EXPECT_EQ(changeConcertKeySpan(*undo, *score, c->tick(), d->tick(), Key::D), KeyRangeResult::Applied);
    EXPECT_EQ(before->pitch(), oldBefore);
    EXPECT_EQ(inside->pitch(), oldInside + 2);
    EXPECT_EQ(after->pitch(), oldAfter);
    EXPECT_EQ(staff->concertKey(c->tick()), Key::D);
    EXPECT_EQ(staff->concertKey(d->tick()), Key::C);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(inside->pitch(), oldInside);
    EXPECT_EQ(staff->concertKey(c->tick()), Key::C);
}


TEST_F(StaffNotationEditsTests, TransposeStopsBeforeInstrumentChangeAndPreservesIndependentSilentStaff)
{
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/key-transpose-independent-rest.mscx"), true));
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), 3u);
    source.value = score.get();
    undo = std::make_shared<NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    ON_CALL(*notation, undoStack()).WillByDefault(Return(undo));
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));

    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d && !d->nextMeasure());
    const auto start = b->tick();
    const auto end = c->tick();
    auto* top = score->staff(0);
    auto* independent = score->staff(1);
    auto* bottom = score->staff(2);
    ASSERT_TRUE(top && independent && bottom && independent->part()->instrument());

    // Fixture-specific initial concert keys and explicit boundary events.
    // Key writes precede the drum instrument: the boundary already exists
    // and must not be rewritten by a subsequent transposition.
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture key events"));
    auto* tx = score->transactionManager()->currentTransaction();
    ASSERT_TRUE(tx);
    for (auto* staff : score->staves()) {
        KeySigEvent initial;
        initial.setConcertKey(staff == independent ? Key::F : Key::C);
        EditKeySig::undoChangeKeySig(*tx, score.get(), staff, a->tick(), initial);
        KeySigEvent boundary;
        boundary.setConcertKey(Key::G);
        EditKeySig::undoChangeKeySig(*tx, score.get(), staff, end, boundary);
    }
    undo->commitChanges();
    Instrument drums(*independent->part()->instrument());
    drums.setUseDrumset(true);
    independent->part()->setInstrument(drums, end);
    ASSERT_FALSE(independent->isDrumStaff(start));
    ASSERT_TRUE(independent->isDrumStaff(end));
    ASSERT_EQ(independent->currentKeyTick(end), end);
    ASSERT_EQ(independent->concertKey(start), Key::F);
    ASSERT_EQ(top->concertKey(start), Key::C);
    ASSERT_EQ(bottom->concertKey(start), Key::C);
    ASSERT_EQ(nextConcertKeyBoundary(*score, start), std::optional(end));

    auto* insideSegment = b->first(SegmentType::ChordRest);
    auto* endSegment = c->first(SegmentType::ChordRest);
    ASSERT_TRUE(insideSegment && endSegment);
    ASSERT_TRUE(insideSegment->element(0) && insideSegment->element(0)->isChord());
    ASSERT_TRUE(insideSegment->element(VOICES) && insideSegment->element(VOICES)->isRest());
    ASSERT_TRUE(insideSegment->element(2 * VOICES) && insideSegment->element(2 * VOICES)->isChord());
    ASSERT_TRUE(endSegment->element(VOICES) && endSegment->element(VOICES)->isChord());
    auto* topChord = toChord(insideSegment->element(0));
    auto* bottomChord = toChord(insideSegment->element(2 * VOICES));
    auto* independentRest = toRest(insideSegment->element(VOICES));
    ASSERT_TRUE(independentRest->isFullMeasureRest());
    auto* drumNote = toChord(endSegment->element(VOICES))->upNote();
    const auto* drumInstrument = independent->part()->instrument(end);
    using NoteSnapshot = std::tuple<const Note*, int, int, int>;
    const auto pitches = [](const Chord* chord) {
        std::vector<NoteSnapshot> result;
        for (const auto* n : chord->notes()) result.emplace_back(n, n->pitch(), n->tpc1(), n->tpc2());
        return result;
    };
    const auto topBefore = pitches(topChord);
    const auto bottomBefore = pitches(bottomChord);
    const auto outsidePitch = drumNote->pitch();
    const auto outsideTpc1 = drumNote->tpc1(), outsideTpc2 = drumNote->tpc2();
    using KeySnapshot = std::tuple<int, int, int, bool>;
    const auto keys = [](Staff& staff) {
        std::vector<KeySnapshot> result;
        for (const auto& entry : *staff.keyList()) {
            result.emplace_back(entry.first, int(entry.second.concertKey()), int(entry.second.key()), entry.second.forInstrumentChange());
        }
        return result;
    };
    const auto independentBefore = keys(*independent);
    const auto topKeysBefore = keys(*top);
    const auto bottomKeysBefore = keys(*bottom);
    const auto topBoundary = top->keySigEvent(end);
    const auto bottomBoundary = bottom->keySigEvent(end);
    const auto revision = undo->currentStateIndex();

    KeyRangeIssue issue = KeyRangeIssue::None;
    int preserved = -1;
    const KeyTransposeOptions options{true, true};
    // Old API and independent opt-in flags are still closed by default.
    EXPECT_EQ(keyTransposeSpanResult(*score, start, end, &issue), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::InstrumentAtEnd);
    EXPECT_EQ(keyTransposeSpanResult(*score, start, end, &issue, {false, true}), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::InstrumentAtEnd);
    EXPECT_EQ(keyTransposeSpanResult(*score, start, end, &issue, {true, false}), KeyRangeResult::TransposeUnavailable);
    EXPECT_EQ(issue, KeyRangeIssue::IndependentActiveKey);
    // A sounding independently keyed staff cannot be dropped. First pitched
    // staff is silent in m1, but must not give a different interval to m1's
    // glockenspiel. The same guard holds when m1+m2 are selected together.
    EXPECT_EQ(keyTransposeSpanResult(*score, a->tick(), start, &issue, options), KeyRangeResult::TransposeUnavailable);
    EXPECT_EQ(issue, KeyRangeIssue::IndependentActiveKey);
    EXPECT_EQ(keyTransposeSpanResult(*score, a->tick(), end, &issue, options), KeyRangeResult::TransposeUnavailable);
    EXPECT_EQ(issue, KeyRangeIssue::IndependentActiveKey);
    EXPECT_EQ(undo->currentStateIndex(), revision);

    ASSERT_EQ(keyTransposeSpanResult(*score, start, end, &issue, options, &preserved), KeyRangeResult::Applied);
    EXPECT_EQ(issue, KeyRangeIssue::None);
    EXPECT_EQ(preserved, 1);
    // Exercise both public editor scopes; use one transaction per edit.
    for (const bool bounded : {false, true}) {
        SCOPED_TRACE(bounded);
        auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
        ON_CALL(*selection, isRange()).WillByDefault(Return(bounded));
        ON_CALL(*selection, range()).WillByDefault(Return(range));
        ON_CALL(*range, startTick()).WillByDefault(Return(start));
        ON_CALL(*range, endTick()).WillByDefault(Return(end));
        ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
        ON_CALL(*range, endStaffIndex()).WillByDefault(Return(score->nstaves()));
        auto* anchor = topChord->upNote();
        if (bounded) {
            score->selection().setRange(insideSegment, endSegment, 0, score->nstaves());
            score->selection().updateSelectedElements();
        } else {
            score->select(anchor, SelectType::SINGLE, 0);
            ON_CALL(*selection, element()).WillByDefault(Return(anchor));
        }
        StaffNotationEdits editor(project, StaffSelectionScope::CompleteMeasureSpan);
        EXPECT_FALSE(editor.canTransposeSelectedKey());
        const auto context = editor.selectedKeyTransposeContextWithPolicy(true, true);
        ASSERT_TRUE(context.value(QStringLiteral("available")).toBool());
        EXPECT_EQ(context.value(QStringLiteral("bounded")).toBool(), bounded);
        EXPECT_EQ(context.value(QStringLiteral("measureCount")).toInt(), 1);
        EXPECT_EQ(context.value(QStringLiteral("preservedKeyStaffCount")).toInt(), 1);
        ASSERT_EQ(editor.changeSelectedConcertKeyWithPolicy(2, true, false, false, true, true), QStringLiteral("applied"));
        EXPECT_EQ(undo->currentStateIndex(), revision + 1);
        const auto assertTransposed = [](const std::vector<NoteSnapshot>& snapshot) {
            for (const auto& [note, pitch, tpc1, tpc2] : snapshot) {
                EXPECT_EQ(note->pitch(), pitch + 2);
                EXPECT_EQ(note->tpc1(), tpc1 + 2);
                EXPECT_EQ(note->tpc2(), tpc2 + 2);
            }
        };
        assertTransposed(topBefore);
        assertTransposed(bottomBefore);
        EXPECT_EQ(top->concertKey(start), Key::D);
        EXPECT_EQ(bottom->concertKey(start), Key::D);
        EXPECT_EQ(top->keySigEvent(end), topBoundary);
        EXPECT_EQ(top->keySigEvent(end).key(), topBoundary.key());
        EXPECT_EQ(bottom->keySigEvent(end), bottomBoundary);
        EXPECT_EQ(bottom->keySigEvent(end).key(), bottomBoundary.key());
        EXPECT_EQ(keys(*independent), independentBefore);
        EXPECT_EQ(insideSegment->element(VOICES), independentRest);
        EXPECT_EQ(independent->part()->instrument(end), drumInstrument);
        EXPECT_TRUE(independent->isDrumStaff(end));
        EXPECT_EQ(drumNote->pitch(), outsidePitch);
        EXPECT_EQ(drumNote->tpc1(), outsideTpc1);
        EXPECT_EQ(drumNote->tpc2(), outsideTpc2);
        if (bounded) {
            EXPECT_EQ(score->selection().tickStart(), start);
            EXPECT_EQ(score->selection().tickEnd(), end);
            EXPECT_EQ(score->selection().staffStart(), 0u);
            EXPECT_EQ(score->selection().staffEnd(), score->nstaves());
        } else {
            EXPECT_EQ(score->selection().element(), anchor);
        }
        undo->undo(nullptr);
        EXPECT_EQ(undo->currentStateIndex(), revision);
        EXPECT_EQ(pitches(topChord), topBefore);
        EXPECT_EQ(pitches(bottomChord), bottomBefore);
        EXPECT_EQ(keys(*top), topKeysBefore);
        EXPECT_EQ(keys(*bottom), bottomKeysBefore);
        EXPECT_EQ(keys(*independent), independentBefore);
        EXPECT_EQ(independent->part()->instrument(end), drumInstrument);
        EXPECT_EQ(drumNote->pitch(), outsidePitch);
    }
}

TEST_F(StaffNotationEditsTests, BoundedSignatureRefusesToRewriteFutureInstrumentKey)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d);
    auto* staff = score->staff(0);
    auto* part = staff->part();
    ASSERT_NE(part->instrument(), nullptr);
    part->setInstrument(*part->instrument(), d->tick());

    // A native restore at c would otherwise rewrite this derived event at d.
    const auto present = staff->keySigEvent(b->tick());
    KeySigEvent derived;
    derived.setConcertKey(Key::D);
    derived.setForInstrumentChange(true);
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture instrument key"));
    auto* tx = score->transactionManager()->currentTransaction();
    ASSERT_TRUE(tx);
    EditKeySig::undoChangeKeySig(*tx, score.get(), staff, d->tick(), derived);
    undo->commitChanges();
    const auto before = undo->currentStateIndex();
    const auto existing = staff->keySigEvent(d->tick());
    ASSERT_TRUE(existing.forInstrumentChange());
    KeyRangeIssue issue = KeyRangeIssue::None;
    EXPECT_EQ(keyTransposeSpanResult(*score, b->tick(), c->tick(), &issue), KeyRangeResult::Unsupported);
    EXPECT_EQ(issue, KeyRangeIssue::DerivedRestore);
    EXPECT_EQ(changeBoundedConcertKey(*undo, *score, b->tick(), c->tick(), Key::G, false), KeyRangeResult::Unsupported);
    EXPECT_EQ(undo->currentStateIndex(), before);
    EXPECT_EQ(staff->keySigEvent(b->tick()), present);
    EXPECT_EQ(staff->keySigEvent(d->tick()), existing);
    EXPECT_EQ(staff->keySigEvent(d->tick()).key(), existing.key());

    // An ordinary signature exactly at c avoids a restore write and stops the
    // earlier signature from propagating into the future instrument key.
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture explicit boundary"));
    tx = score->transactionManager()->currentTransaction();
    ASSERT_TRUE(tx);
    KeySigEvent explicitKey;
    explicitKey.setConcertKey(Key::C);
    EditKeySig::undoChangeKeySig(*tx, score.get(), staff, c->tick(), explicitKey);
    undo->commitChanges();
    ASSERT_EQ(staff->currentKeyTick(c->tick()), c->tick());
    const auto baseline = staff->keySigEvent(d->tick());
    const auto revision = undo->currentStateIndex();
    ASSERT_EQ(changeBoundedConcertKey(*undo, *score, b->tick(), c->tick(), Key::G, false), KeyRangeResult::Applied);
    EXPECT_EQ(staff->concertKey(b->tick()), Key::G);
    EXPECT_EQ(staff->concertKey(c->tick()), Key::C);
    EXPECT_EQ(staff->keySigEvent(d->tick()), baseline);
    EXPECT_EQ(staff->keySigEvent(d->tick()).key(), baseline.key());
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_EQ(staff->keySigEvent(b->tick()), present);
    EXPECT_EQ(staff->keySigEvent(d->tick()), baseline);
    EXPECT_EQ(undo->currentStateIndex(), revision);
}

TEST_F(StaffNotationEditsTests, NativeCodaRequiresUniqueMarkersAndKeepsMeasureAnchors)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d && !d->nextMeasure());
    const auto at = [](const Measure& measure, ElementType type) -> const EngravingItem* {
        for (const auto* element : measure.el()) {
            if (element && element->type() == type) {
                return element;
            }
        }
        return nullptr;
    };
    EXPECT_EQ(classifyNavigationMark(*c, QStringLiteral("jump"), QStringLiteral("ds-coda")),
              NavigationPlacement::InvalidReferences);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(insertNavigationMark(*a, *undo, QStringLiteral("marker"), QStringLiteral("segno")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*b, *undo, QStringLiteral("marker"), QStringLiteral("codasym")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*d, *undo, QStringLiteral("marker"), QStringLiteral("codab")), NavigationPlacement::Available);
    const auto* segno = at(*a, ElementType::MARKER);
    const auto* toCoda = at(*b, ElementType::MARKER);
    const auto* coda = at(*d, ElementType::MARKER);
    ASSERT_TRUE(segno && toCoda && coda);
    EXPECT_EQ(toMarker(segno)->label(), muse::String(u"segno"));
    EXPECT_EQ(toMarker(toCoda)->label(), muse::String(u"coda"));
    EXPECT_EQ(toMarker(coda)->label(), muse::String(u"codab"));
    EXPECT_TRUE(toMarker(toCoda)->isRightMarker());
    EXPECT_FALSE(toMarker(coda)->isRightMarker());
    EXPECT_EQ(classifyNavigationMark(*a, QStringLiteral("marker"), QStringLiteral("coda")),
              NavigationPlacement::DuplicateLabel);
    EXPECT_EQ(undo->currentStateIndex(), 3u);
    ASSERT_EQ(insertNavigationMark(*c, *undo, QStringLiteral("jump"), QStringLiteral("ds-coda")), NavigationPlacement::Available);
    const auto* jump = at(*c, ElementType::JUMP);
    ASSERT_TRUE(jump);
    EXPECT_EQ(toJump(jump)->jumpType(), JumpType::DS_AL_CODA);
    EXPECT_EQ(toJump(jump)->jumpTo(), toMarker(segno)->label());
    EXPECT_EQ(toJump(jump)->playUntil(), toMarker(toCoda)->label());
    EXPECT_EQ(toJump(jump)->continueAt(), toMarker(coda)->label());
    EXPECT_EQ(classifyNavigationMark(*d, QStringLiteral("jump"), QStringLiteral("dc")),
              NavigationPlacement::OtherJump);
    EXPECT_EQ(undo->currentStateIndex(), 4u);

    // Independent stock repeat-engine assertion, not a visual/GUI test.
    score->setExpandRepeats(true);
    std::vector<int> played;
    for (const auto* repeat : score->repeatList()) {
        for (const auto* m = score->tick2measure(Fraction::fromTicks(repeat->tick)); m; m = m->nextMeasure()) {
            played.push_back(m->measureNumber() + 1);
            if (m->endTick().ticks() >= repeat->endTick()) {
                break;
            }
        }
    }
    EXPECT_EQ(played, (std::vector<int>{1, 2, 3, 1, 2, 4}));

    undo->undo(nullptr);
    EXPECT_FALSE(at(*c, ElementType::JUMP));
    EXPECT_EQ(at(*a, ElementType::MARKER), segno);
    EXPECT_EQ(at(*b, ElementType::MARKER), toCoda);
    EXPECT_EQ(at(*d, ElementType::MARKER), coda);
}

TEST_F(StaffNotationEditsTests, DoubleCodaUsesVariationAsPlayUntilAndRegularCodaAsContinuation)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d && !d->nextMeasure());
    const QString marker = QStringLiteral("marker");
    const QString jump = QStringLiteral("jump");
    const QString preset = QStringLiteral("dss-dblcoda");
    EXPECT_EQ(classifyNavigationMark(*c, jump, preset), NavigationPlacement::InvalidReferences);
    ASSERT_EQ(insertNavigationMark(*a, *undo, marker, QStringLiteral("varsegno")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*d, *undo, marker, QStringLiteral("varcoda")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*b, *undo, marker, QStringLiteral("codab")), NavigationPlacement::Available);
    EXPECT_EQ(classifyNavigationMark(*c, jump, preset), NavigationPlacement::InvalidReferences);
    EXPECT_EQ(undo->currentStateIndex(), 3u);
    undo->undo(nullptr);
    undo->undo(nullptr);
    ASSERT_EQ(insertNavigationMark(*b, *undo, marker, QStringLiteral("varcoda")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*d, *undo, marker, QStringLiteral("codab")), NavigationPlacement::Available);
    EXPECT_EQ(classifyNavigationMark(*a, marker, QStringLiteral("varcoda")), NavigationPlacement::DuplicateLabel);
    EXPECT_EQ(classifyNavigationMark(*c, jump, QStringLiteral("dc-dblcoda")), NavigationPlacement::Available);
    EXPECT_EQ(classifyNavigationMark(*c, jump, QStringLiteral("ds-dblcoda")), NavigationPlacement::InvalidReferences);
    EXPECT_EQ(classifyNavigationMark(*c, jump, QStringLiteral("dss-fine")), NavigationPlacement::InvalidReferences);
    ASSERT_EQ(insertNavigationMark(*c, *undo, jump, preset), NavigationPlacement::Available);
    EXPECT_EQ(undo->currentStateIndex(), 4u);
    score->setExpandRepeats(true);
    std::vector<int> played;
    for (const auto* repeat : score->repeatList()) {
        for (const auto* m = score->tick2measure(Fraction::fromTicks(repeat->tick)); m; m = m->nextMeasure()) {
            played.push_back(m->measureNumber() + 1);
            if (m->endTick().ticks() >= repeat->endTick()) {
                break;
            }
        }
    }
    EXPECT_EQ(played, (std::vector<int>{1, 2, 3, 1, 2, 4}));
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), 3u);
    EXPECT_EQ(classifyNavigationMark(*c, jump, preset), NavigationPlacement::Available);
}

TEST_F(StaffNotationEditsTests, LegacyCodaMarkerVariantsUseTheNativeLabelAndRejectDuplicateDestinations)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b);
    const QString marker = QStringLiteral("marker");
    for (const auto& id : {QStringLiteral("dacoda"), QStringLiteral("dadblcoda")}) {
        ASSERT_EQ(insertNavigationMark(*a, *undo, marker, id), NavigationPlacement::Available);
        EXPECT_EQ(classifyNavigationMark(*b, marker, QStringLiteral("coda")), NavigationPlacement::DuplicateLabel);
        EXPECT_EQ(undo->currentStateIndex(), 1u);
        undo->undo(nullptr);
        EXPECT_EQ(classifyNavigationMark(*b, marker, QStringLiteral("coda")), NavigationPlacement::Available);
    }
}

TEST_F(StaffNotationEditsTests, CompleteMeasureSpanAcceptsOneBarButRejectsPartialOrStaleSelection)
{
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first);
    const auto start = first->tick();
    const auto end = first->endTick();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits oldScope(project, StaffSelectionScope::MeasureInterval);
    EXPECT_FALSE(oldScope.available());
    StaffNotationEdits wholeBar(project, StaffSelectionScope::CompleteMeasureSpan);
    ASSERT_TRUE(wholeBar.available());
    EXPECT_EQ(wholeBar.meterMeasureCount(), 1);
    EXPECT_EQ(wholeBar.selectedVoltaPlacement(), QStringLiteral("available"));

    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    StaffNotationEdits partial(project, StaffSelectionScope::CompleteMeasureSpan);
    EXPECT_FALSE(partial.available());
    EXPECT_FALSE(wholeBar.insertSelectedVolta({ 3 }, true, QStringLiteral("3.")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);

    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ASSERT_TRUE(wholeBar.insertSelectedVolta({ 3 }, true, QStringLiteral("3.")));
    bool foundEnding = false;
    for (const auto& entry : score->spannerMap().map()) {
        if (entry.second && entry.second->isVolta()) {
            const auto* ending = toVolta(entry.second);
            EXPECT_EQ(ending->tick(), start);
            EXPECT_EQ(ending->tick2(), end);
            EXPECT_EQ(ending->endings(), (std::vector<int>{ 3 }));
            foundEnding = true;
        }
    }
    EXPECT_TRUE(foundEnding);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(wholeBar.insertSelectedVolta({ 2 }, true, QStringLiteral("2.")));
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}


TEST_F(StaffNotationEditsTests, InsertVoltaUsesExactWholeMeasureRangeAndNativeUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    const auto start = a->tick();
    const auto end = after->tick();
    const bool repeatStart = a->repeatStart();
    const bool repeatEnd = b->repeatEnd();
    const int repeatCount = b->repeatCount();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(editor.selectedVoltaPlacement(), QStringLiteral("available"));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1, 1 }, true, QStringLiteral("1.")));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1.5 }, true, QStringLiteral("1.")));
    EXPECT_FALSE(editor.insertSelectedVolta({ 100 }, true, QStringLiteral("100.")));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1 }, true, QStringLiteral("<b>1.</b>")));
    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    EXPECT_EQ(editor.selectedVoltaPlacement(), QStringLiteral("stale"));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1 }, true, QStringLiteral("1.")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ON_CALL(*range, endTick()).WillByDefault(Return(end));

    ASSERT_TRUE(editor.insertSelectedVolta({ 1, 2 }, true, QStringLiteral("1., 2.")));
    const auto findVolta = [&]() -> const Volta* {
        for (const auto& entry : score->spannerMap().map()) {
            if (entry.second && entry.second->isVolta()) {
                return toVolta(entry.second);
            }
        }
        return nullptr;
    };
    const auto* ending = findVolta();
    ASSERT_TRUE(ending);
    EXPECT_EQ(ending->tick(), start);
    EXPECT_EQ(ending->tick2(), end);
    EXPECT_EQ(ending->endings(), (std::vector<int>{ 1, 2 }));
    EXPECT_EQ(ending->endHookType(), HookType::NONE);
    EXPECT_EQ(ending->text(), muse::String(u"1., 2."));
    EXPECT_EQ(a->repeatStart(), repeatStart);
    EXPECT_EQ(b->repeatEnd(), repeatEnd);
    EXPECT_EQ(b->repeatCount(), repeatCount);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    const StaffNotationEdits reopened(project, StaffSelectionScope::MeasureInterval);
    EXPECT_EQ(reopened.selectedVoltaPlacement(), QStringLiteral("overlap"));
    EXPECT_EQ(classifyVoltaPlacement(*after, *after), VoltaPlacement::Available);
    EXPECT_FALSE(insertVolta(*a, *b, *undo, { 3 }, EndingHook::Closed, muse::String(u"3.")));
    EXPECT_EQ(undo->currentStateIndex(), 1u);

    undo->undo(nullptr);
    EXPECT_FALSE(findVolta());
    ASSERT_TRUE(insertVolta(*a, *b, *undo, { 3 }, EndingHook::Closed, muse::String(u"3.")));
    ending = findVolta();
    ASSERT_TRUE(ending);
    EXPECT_EQ(ending->endHookType(), HookType::HOOK_90);
    EXPECT_EQ(ending->tick2(), end);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
}

TEST_F(StaffNotationEditsTests, SingleStaffClefRangeRestoresBothEdgesAndPreservesOtherStaff)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline01.mscx")));
    ASSERT_TRUE(score && score->nstaves() >= 2);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* after = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && after);
    const auto start = b->tick();
    const auto end = after->tick();
    auto* selectedStaff = score->staff(0);
    const auto* otherStaff = score->staff(1);
    const auto original = selectedStaff->clefType(start);
    const auto before = selectedStaff->clefType(a->tick());
    const auto following = selectedStaff->clefType(end);
    const auto other = otherStaff->clefType(start);
    ASSERT_EQ(original, ClefTypeList(ClefType::G));

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(editor.clefMeasureCount(), 2);

    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    EXPECT_EQ(editor.changeSelectedClef(QStringLiteral("F")), QStringLiteral("stale"));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    EXPECT_EQ(editor.changeSelectedClef(QStringLiteral("TAB")), QStringLiteral("unsupported"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(editor.changeSelectedClef(QStringLiteral("F")), QStringLiteral("applied"));
    EXPECT_EQ(selectedStaff->clefType(a->tick()), before);
    EXPECT_EQ(selectedStaff->clefType(start), ClefTypeList(ClefType::F));
    EXPECT_EQ(selectedStaff->clefType(c->tick()), ClefTypeList(ClefType::F));
    EXPECT_EQ(selectedStaff->clefType(end), following);
    EXPECT_EQ(otherStaff->clefType(start), other);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(selectedStaff->clefType(start), original);
    EXPECT_EQ(selectedStaff->clefType(end), following);

    undo->transaction(muse::TranslatableString("undoableAction", "Fixture boundary clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score.get(), selectedStaff, after, ClefType::C3);
    });
    ASSERT_EQ(selectedStaff->clefType(end), ClefTypeList(ClefType::C3));
    StaffNotationEdits explicitBoundary(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(explicitBoundary.changeSelectedClef(QStringLiteral("F")), QStringLiteral("applied"));
    EXPECT_EQ(selectedStaff->clefType(end), ClefTypeList(ClefType::C3));
    EXPECT_EQ(undo->currentStateIndex(), 2u);
    undo->undo(nullptr);
    EXPECT_EQ(selectedStaff->clefType(start), original);
    EXPECT_EQ(selectedStaff->clefType(end), ClefTypeList(ClefType::C3));
}

TEST_F(StaffNotationEditsTests, WholeMeasureRangeMeterRevalidatesAndUndoesOneNativeRewrite)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    const auto start = a->tick();
    const auto end = after->tick();
    const auto scoreEnd = score->endTick();
    const auto oldMeter = a->timesig();
    const auto following = after->timesig();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits generic(project);
    EXPECT_FALSE(generic.available()); // range capability is not added to old editors
    StaffNotationEdits edit(project, StaffSelectionScope::MeasureInterval);
    ASSERT_TRUE(edit.available());
    ASSERT_EQ(edit.meterMeasureCount(), 2);
    EXPECT_FALSE(edit.auditionSelectedOnset(false, 160));

    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    EXPECT_EQ(edit.meterMeasureCount(), 0);
    EXPECT_EQ(edit.changeSelectedMeter(2, 4), QStringLiteral("stale"));
    StaffNotationEdits partial(project, StaffSelectionScope::MeasureInterval);
    EXPECT_FALSE(partial.available());
    ON_CALL(*range, endTick()).WillByDefault(Return(end));

    EXPECT_EQ(edit.changeSelectedMeter(3, 4), QStringLiteral("incomplete"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(edit.changeSelectedMeter(2, 4), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_EQ(score->endTick(), scoreEnd);
    auto* changed = score->tick2measure(start);
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(changed);
        EXPECT_TRUE(changed->timesig().identical(Fraction(2, 4)));
        changed = changed->nextMeasure();
    }
    ASSERT_TRUE(changed);
    EXPECT_EQ(changed->tick(), end);
    EXPECT_EQ(changed->timesig(), following);

    undo->undo(nullptr);
    EXPECT_TRUE(score->tick2measure(start)->timesig().identical(oldMeter));
    EXPECT_EQ(score->tick2measure(end)->timesig(), following);
    EXPECT_EQ(score->endTick(), scoreEnd);
}

TEST_F(StaffNotationEditsTests, BoundedMeterSplitsAndTiesLinkedGuitarNotesAcrossNewBarline)
{
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/bounded-meter-linked-guitar.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    ASSERT_EQ(score->parts().size(), 1u);
    ASSERT_EQ(score->nstaves(), 2u);
    ASSERT_TRUE(score->staff(1)->isTabStaff(Fraction(0, 1)));
    ASSERT_NE(score->staff(0)->links(), nullptr);
    ASSERT_EQ(score->staff(0)->links(), score->staff(1)->links());

    auto excerpt = std::make_unique<Excerpt>(score.get());
    auto* partScore = score->createScore();
    ASSERT_TRUE(partScore);
    excerpt->setExcerptScore(partScore);
    excerpt->setParts({score->parts().front()});
    excerpt->setName(u"Guitar");
    Excerpt::createExcerpt(excerpt.get());
    score->excerpts().push_back(excerpt.release());
    score->setExcerptsChanged(true);
    ASSERT_EQ(partScore->nstaves(), 2u);

    const Fraction oldMeter(3, 4);
    const Fraction newMeter(3, 8);
    const Fraction start(3, 4);
    const Fraction end(9, 4);
    const Fraction splitNoteTick = start + Fraction(1, 4);
    const Fraction newBarline = start + newMeter;
    auto chordAt = [](Score* view, const Fraction& tick, track_idx_t track) -> Chord* {
        auto* segment = view->tick2segment(tick, false, SegmentType::ChordRest);
        auto* item = segment ? segment->element(track) : nullptr;
        return item && item->isChord() ? toChord(item) : nullptr;
    };
    auto verify = [&](bool split) {
        for (auto* view : {static_cast<Score*>(score.get()), partScore}) {
            ASSERT_EQ(view->endTick(), Fraction(3, 1));
            auto* measure = view->tick2measure(start);
            const auto meter = split ? newMeter : oldMeter;
            for (int i = 0; i < (split ? 4 : 2); ++i) {
                ASSERT_NE(measure, nullptr);
                EXPECT_EQ(measure->timesig(), meter);
                EXPECT_EQ(measure->ticks(), meter);
                measure = measure->nextMeasure();
            }
            ASSERT_NE(measure, nullptr);
            EXPECT_EQ(measure->tick(), end);
            EXPECT_EQ(measure->timesig(), oldMeter);
            EXPECT_EQ(view->firstMeasure()->timesig(), oldMeter);
            for (const track_idx_t track : {track_idx_t(0), track_idx_t(4)}) {
                auto* before = chordAt(view, Fraction(0, 1), track);
                auto* after = chordAt(view, end, track);
                auto* first = chordAt(view, splitNoteTick, track);
                ASSERT_TRUE(before && after && first);
                EXPECT_EQ(before->upNote()->pitch(), 64);
                EXPECT_EQ(after->upNote()->pitch(), 65);
                EXPECT_EQ(first->upNote()->pitch(), 67);
                auto* second = chordAt(view, newBarline, track);
                if (!split) {
                    EXPECT_EQ(first->ticks(), Fraction(1, 4));
                    EXPECT_EQ(first->upNote()->tieFor(), nullptr);
                    EXPECT_EQ(second, nullptr);
                    continue;
                }
                ASSERT_NE(second, nullptr);
                EXPECT_EQ(first->ticks(), Fraction(1, 8));
                EXPECT_EQ(second->ticks(), Fraction(1, 8));
                EXPECT_EQ(second->upNote()->pitch(), 67);
                auto* tie = first->upNote()->tieFor();
                ASSERT_NE(tie, nullptr);
                EXPECT_EQ(tie->endNote(), second->upNote());
                EXPECT_EQ(second->upNote()->tieBack(), tie);
            }
        }
    };
    ASSERT_NO_FATAL_FAILURE(verify(false));

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits edit(project, StaffSelectionScope::MeasureInterval);

    const auto index = undo->currentStateIndex();
    // The public pointer/range admission still rejects scores with excerpts.
    EXPECT_EQ(edit.meterMeasureCount(), 0);
    EXPECT_EQ(undo->currentStateIndex(), index);
    ASSERT_NO_FATAL_FAILURE(verify(false));

    auto* a = score->tick2measure(start);
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b);
    auto signature = Factory::makeTimeSig(score->dummy());
    signature->setSig(newMeter, TimeSigType::NORMAL);
    ASSERT_EQ(applyBoundedMeter(*undo, *a, *b, *signature), MeterEditResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), index + 1);
    ASSERT_NO_FATAL_FAILURE(verify(true));
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), index);
    ASSERT_NO_FATAL_FAILURE(verify(false));
    undo->redo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), index + 1);
    verify(true);
}

TEST_F(StaffNotationEditsTests, MeterAppearancePreservesBoundaryAndUndoesNativeGlyphChanges)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    const auto start = a->tick();
    const auto end = after->tick();
    const auto scoreEnd = score->endTick();
    auto* staff = score->staff(0);
    ASSERT_TRUE(staff->timeSig(start) && staff->timeSig(end));
    ASSERT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::NORMAL);
    ASSERT_TRUE(staff->timeSig(start)->sig().identical(Fraction(4, 4)));
    const auto originalFollowing = staff->timeSig(end)->timeSigType();

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits common(project, StaffSelectionScope::MeasureInterval);
    EXPECT_EQ(common.changeSelectedMeterWithAppearance(3, 4, QStringLiteral("common")), QStringLiteral("invalid-signature"));
    EXPECT_EQ(common.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("unknown")), QStringLiteral("invalid-signature"));
    EXPECT_EQ(common.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("cut")), QStringLiteral("invalid-signature"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(common.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("common")), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_TRUE(staff->timeSig(start) && staff->timeSig(end));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::FOUR_FOUR);
    EXPECT_EQ(staff->timeSig(end)->timeSigType(), originalFollowing);
    EXPECT_EQ(score->endTick(), scoreEnd);
    undo->undo(nullptr);
    ASSERT_TRUE(staff->timeSig(start));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::NORMAL);

    StaffNotationEdits cut(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(cut.changeSelectedMeterWithAppearance(2, 2, QStringLiteral("cut")), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_TRUE(staff->timeSig(start) && staff->timeSig(end));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::ALLA_BREVE);
    EXPECT_TRUE(staff->timeSig(start)->sig().identical(Fraction(2, 2)));
    EXPECT_EQ(staff->timeSig(end)->timeSigType(), originalFollowing);
    EXPECT_EQ(score->endTick(), scoreEnd);
    undo->undo(nullptr);
    ASSERT_TRUE(staff->timeSig(start));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::NORMAL);
    EXPECT_TRUE(staff->timeSig(start)->sig().identical(Fraction(4, 4)));
}

TEST_F(StaffNotationEditsTests, SingleSelectionCanApplySevenFourFromSelectedBarAndUndo)
{
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    auto* second = first ? first->nextMeasure() : nullptr;
    ASSERT_TRUE(second && second->nextMeasure());
    const auto* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto* cr = segment->element(0);
    ASSERT_TRUE(cr && (cr->isChord() || cr->isRest()));
    auto* element = cr->isChord() ? static_cast<EngravingItem*>(toChord(cr)->upNote()) : cr;
    ASSERT_TRUE(element);
    ON_CALL(*selection, element()).WillByDefault(Return(element));
    const auto start = second->tick();
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    const auto original = score->staff(0)->timeSig(start)->sig();
    StaffNotationEdits edits(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(edits.meterMeasureCount(), 1);
    EXPECT_EQ(edits.changeSelectedMeter(7, 4), QStringLiteral("incomplete"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(edits.changeMeterFromSelection(7, 4, "numeric", {}, {}, {}), QStringLiteral("applied"));
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    EXPECT_TRUE(score->staff(0)->timeSig(start)->sig().identical(Fraction(7, 4)));
    EXPECT_TRUE(score->staff(0)->timeSig(first->tick())->sig().identical(original));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_TRUE(score->staff(0)->timeSig(start)->sig().identical(original));
}

TEST_F(StaffNotationEditsTests, ForwardMeterReportsNativeTupletBoundaryWithoutMutation)
{
    auto* second = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(second && second->nextMeasure());
    const auto* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto* cr = segment->element(0);
    ASSERT_TRUE(cr && (cr->isChord() || cr->isRest()));
    auto* element = cr->isChord() ? static_cast<EngravingItem*>(toChord(cr)->upNote()) : cr;
    ASSERT_TRUE(element);
    ON_CALL(*selection, element()).WillByDefault(Return(element));
    const auto start = second->tick();
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    const auto original = score->staff(0)->timeSig(start)->sig();
    const auto end = score->endTick();
    auto* third = second->nextMeasure();
    const auto following = third->tick();
    const auto* rhythm = third->first(SegmentType::ChordRest);
    ASSERT_TRUE(rhythm && rhythm->element(0));
    auto* chord = toChordRest(rhythm->element(0));
    ASSERT_TRUE(chord->tuplet());
    StaffNotationEdits edits(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(edits.meterMeasureCount(), 1);
    EXPECT_EQ(edits.changeMeterFromSelection(7, 4, "numeric", {}, {}, {}), QStringLiteral("tuplet-boundary"));
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    EXPECT_TRUE(score->staff(0)->timeSig(start)->sig().identical(original));
    EXPECT_EQ(score->endTick(), end);
    EXPECT_EQ(score->tick2measure(following), third);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(StaffNotationEditsTests, CustomMeterPreservesEngravedTextAndBeamGroupsAndUndoesOnce)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(a->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(after->tick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    const auto start = a->tick();
    const auto boundary = after->tick();
    ASSERT_TRUE(score->staff(0)->timeSig(boundary));
    const auto following = *score->staff(0)->timeSig(boundary);
    const auto details = QVariantList{QVariantMap{{"position", 8}, {"action", 1}}};
    StaffNotationEdits edits(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(edits.meterMeasureCount(), 2);
    EXPECT_EQ(edits.changeMeterFromSelection(7, 4, "numeric", {}, {}, {}), QStringLiteral("invalid-target"));
    EXPECT_EQ(edits.changeSelectedMeterWithDetails(4, 4, "numeric", "2+2", "4",
              {QVariantMap{{"position", 32}, {"action", 1}}}), QStringLiteral("invalid-signature"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(edits.changeSelectedMeterWithDetails(4, 4, "numeric", "2+2", "4", details), QStringLiteral("applied"));
    const auto* installed = score->staff(0)->timeSig(start);
    ASSERT_TRUE(installed);
    EXPECT_EQ(installed->numeratorString().toQString(), QStringLiteral("2+2"));
    EXPECT_EQ(installed->denominatorString().toQString(), QStringLiteral("4"));
    ASSERT_EQ(installed->groups().nodes().size(), 1u);
    EXPECT_EQ(installed->groups().nodes().front().pos, 8);
    EXPECT_EQ(installed->groups().nodes().front().action, 1);
    EXPECT_TRUE(*score->staff(0)->timeSig(boundary) == following);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_TRUE(score->staff(0)->timeSig(start)->numeratorString().empty());
}

TEST_F(StaffNotationEditsTests, NativeRepeatPairsOnOneSelectedMeasureUseOneUndo)
{
    auto* first = score->firstMeasure();
    auto* middle = first ? first->nextMeasure() : nullptr;
    ASSERT_TRUE(middle && middle->nextMeasure());
    ASSERT_TRUE(middle->endBarLine() && first->endBarLine());
    const auto* segment = middle->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto* chordRest = segment->element(0);
    ASSERT_TRUE(chordRest && (chordRest->isChord() || chordRest->isRest()));
    auto* target = chordRest->isChord() ? static_cast<EngravingItem*>(toChord(chordRest)->upNote())
                                      : chordRest;
    ASSERT_TRUE(target);
    ON_CALL(*selection, element()).WillByDefault(Return(target));
    StaffNotationEdits editor(project);
    EXPECT_FALSE(editor.canSetSelectedRepeatBoundaries(false, false, true));
    ASSERT_TRUE(editor.canSetSelectedRepeatBoundaries(true, true, false));
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(editor.setSelectedRepeatBoundaries(true, true, false));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ON_CALL(*selection, element()).WillByDefault(Return(target));
    ASSERT_FALSE(middle->repeatStart());
    ASSERT_FALSE(middle->repeatEnd());
    ASSERT_TRUE(editor.setSelectedRepeatBoundaries(true, true, false));
    EXPECT_TRUE(middle->repeatStart());
    EXPECT_TRUE(middle->repeatEnd());
    EXPECT_FALSE(first->repeatEnd());
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    StaffNotationEdits reopened(project);
    EXPECT_TRUE(reopened.setSelectedRepeatBoundaries(true, true, false));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(middle->repeatStart());
    EXPECT_FALSE(middle->repeatEnd());
}

TEST_F(StaffNotationEditsTests, RepeatSpanAtStartSetsOnlyOuterBoundariesInOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && b->endBarLine());
    ASSERT_FALSE(a->repeatStart());
    ASSERT_FALSE(a->repeatEnd());
    ASSERT_FALSE(b->repeatStart());
    ASSERT_FALSE(b->repeatEnd());
    const bool originallyStartsAtC = c->repeatStart();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(a->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(b->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits edit(project, StaffSelectionScope::CompleteMeasureSpan);
    ASSERT_EQ(edit.selectedWholeMeasureNumbers().value(QStringLiteral("next")).toInt(), c->measureIndex() + 1);
    EXPECT_FALSE(edit.setSelectedRepeatSpanBoundaries(false, false, true));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(edit.setSelectedRepeatSpanBoundaries(true, true, false));
    EXPECT_TRUE(a->repeatStart());
    EXPECT_TRUE(b->repeatEnd());
    EXPECT_FALSE(a->repeatEnd());
    EXPECT_FALSE(b->repeatStart());
    EXPECT_EQ(c->repeatStart(), originallyStartsAtC);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(a->repeatStart());
    EXPECT_FALSE(b->repeatEnd());
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(StaffNotationEditsTests, JointRepeatBarlineSetsOnlyTwoAdjacentBoundaries)
{
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && first->endBarLine());
    auto* next = first->nextMeasure();
    ASSERT_FALSE(first->repeatEnd());
    ASSERT_FALSE(next->repeatStart());
    StaffNotationEdits editor(project);
    EXPECT_FALSE(editor.canSetSelectedRepeatBoundaries(true, false, false));
    EXPECT_FALSE(editor.setSelectedRepeatBoundariesWithCount(false, true, true, 1));
    EXPECT_FALSE(editor.setSelectedRepeatBoundariesWithCount(true, false, false, 4));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(editor.selectedRepeatPlayCount(), 0);
    ASSERT_TRUE(editor.setSelectedRepeatBoundariesWithCount(false, true, true, 4));
    EXPECT_EQ(first->repeatCount(), 4);
    StaffNotationEdits reopened(project);
    EXPECT_EQ(reopened.selectedRepeatPlayCount(), 4);
    EXPECT_TRUE(reopened.setSelectedRepeatBoundariesWithCount(false, true, true, 4));
    EXPECT_FALSE(first->repeatStart());
    EXPECT_TRUE(first->repeatEnd());
    EXPECT_TRUE(next->repeatStart());
    EXPECT_FALSE(next->repeatEnd());
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(first->repeatEnd());
    EXPECT_FALSE(next->repeatStart());
    EXPECT_EQ(first->repeatCount(), 2);
}

TEST_F(StaffNotationEditsTests, SelectedDynamicKeepsOriginalNoteSelectedAndUsesOneNativeUndo)
{
    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* chord = note->chord();
    const auto at = [&]() {
        return chord->segment()->findAnnotation(ElementType::DYNAMIC, chord->track(), chord->track());
    };
    ASSERT_FALSE(at());
    score->select(note);
    ASSERT_EQ(score->selection().element(), note);
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    EXPECT_CALL(*interaction, startEditText(::testing::_, ::testing::_)).Times(0);
    EXPECT_CALL(*interaction, select(::testing::_, ::testing::_, ::testing::_)).Times(0);
    StaffNotationEdits scoped(project);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("unrecognized")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_FALSE(at());
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("sfz")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_FALSE(at());
    EXPECT_EQ(score->selection().element(), note);
    ON_CALL(*selection, element()).WillByDefault(Return(note));

    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("sfz")));
    ASSERT_TRUE(at());
    EXPECT_EQ(score->selection().element(), note);
    EXPECT_EQ(toDynamic(at())->dynamicType(), DynamicType::SFZ);
    EXPECT_FALSE(toDynamic(at())->xmlText().empty());
    EXPECT_FALSE(toDynamic(at())->hasCustomText());
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("ff")));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_TRUE(at());
    EXPECT_EQ(toDynamic(at())->dynamicType(), DynamicType::SFZ);
    undo->undo(nullptr);
    EXPECT_FALSE(at());
}
TEST_F(StaffNotationEditsTests, EmptyMeasureBackgroundAppliesStaffMarkWithoutChangingRest)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && score->nstaves() >= 2);
    auto* segment = first->findSegment(SegmentType::ChordRest, first->tick());
    ASSERT_TRUE(segment);
    const auto track = track_idx_t(VOICES);
    auto* rest = segment->element(track);
    ASSERT_TRUE(rest && rest->isRest());
    const auto ticks = toRest(rest)->ticks();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(first->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(first->nextMeasure()->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits multipleMeasures(project, StaffSelectionScope::AnnotationAnchor);
    EXPECT_TRUE(multipleMeasures.available());
    ON_CALL(*range, endTick()).WillByDefault(Return(first->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    StaffNotationEdits multipleStaves(project, StaffSelectionScope::AnnotationAnchor);
    EXPECT_TRUE(multipleStaves.available());
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    StaffNotationEdits singleMeasure(project, StaffSelectionScope::AnnotationAnchor);
    ASSERT_TRUE(singleMeasure.canApplySelectedMark());
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    const auto revision = undo->currentStateIndex();
    ASSERT_TRUE(singleMeasure.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    EXPECT_TRUE(segment->findAnnotation(ElementType::EXPRESSION, track, track));
    EXPECT_FALSE(segment->findAnnotation(ElementType::EXPRESSION, 0, 0));
    EXPECT_EQ(segment->element(track), rest);
    EXPECT_EQ(toRest(rest)->ticks(), ticks);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_FALSE(segment->findAnnotation(ElementType::EXPRESSION, track, track));
    EXPECT_EQ(segment->element(track), rest);
    EXPECT_EQ(toRest(rest)->ticks(), ticks);
}

TEST_F(StaffNotationEditsTests, ExpressionsInMeasureRangeApplyOncePerStaffAndUndoTogether)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && score->nstaves() >= 2);
    auto* start = first->findSegment(SegmentType::ChordRest, first->tick());
    auto* second = first->nextMeasure();
    auto* later = second->findSegment(SegmentType::ChordRest, second->tick());
    ASSERT_TRUE(start && later);
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(first->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(second->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits scoped(project, StaffSelectionScope::AnnotationAnchor);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    const auto rev = undo->currentStateIndex();
    EXPECT_CALL(*interaction, select(::testing::_, SelectType::REPLACE, staff_idx_t(0)))
        .WillOnce([&](const std::vector<EngravingItem*>& marks, SelectType, staff_idx_t) {
            EXPECT_EQ(marks, (std::vector<EngravingItem*> {
                start->findAnnotation(ElementType::EXPRESSION, 0, 0),
                start->findAnnotation(ElementType::EXPRESSION, VOICES, VOICES)
            }));
            return muse::make_ok();
        });
    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    EXPECT_TRUE(start->findAnnotation(ElementType::EXPRESSION, 0, 0));
    EXPECT_TRUE(start->findAnnotation(ElementType::EXPRESSION, VOICES, VOICES));
    EXPECT_FALSE(later->findAnnotation(ElementType::EXPRESSION, 0, 2 * VOICES - 1));
    EXPECT_EQ(undo->currentStateIndex(), rev + 1);
    StaffNotationEdits repeat(project, StaffSelectionScope::AnnotationAnchor);
    EXPECT_TRUE(repeat.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    EXPECT_EQ(undo->currentStateIndex(), rev + 1);
    undo->undo(nullptr);
    EXPECT_FALSE(start->findAnnotation(ElementType::EXPRESSION, 0, 2 * VOICES - 1));
}


TEST_F(StaffNotationEditsTests, GroupArticulationSelectsOnlyNewMarksAndReportsElapsedTime)
{
    score.reset(ScoreRW::readScore(muse::String(u"all_elements_data/moonlight.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));

    constexpr size_t targetCount = 96;
    std::vector<EngravingItem*> notes;
    auto* sample = Factory::createArticulation(score->dummy());
    sample->setSymId(SymId::articStaccatoAbove);
    for (auto* segment = score->firstMeasure()->first(SegmentType::ChordRest); segment && notes.size() < targetCount;
         segment = segment->next1(SegmentType::ChordRest)) {
        auto* entry = segment->element(0);
        if (!entry || !entry->isChord()) continue;
        auto* chord = toChord(entry);
        if (!chord->hasArticulation(sample)) notes.push_back(chord->upNote());
    }
    ASSERT_EQ(notes.size(), targetCount);
    auto* seeded = toNote(notes.front())->chord();
    sample->setTrack(seeded->track());
    sample->setOwnershipParent(seeded);
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture existing articulation"));
    score->undoAddElement(sample);
    undo->commitChanges();
    ASSERT_EQ(seeded->hasArticulation(sample), sample);

    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(notes));
    // Keep the real chord-drop method with one real undo transaction, while
    // substituting only the surrounding notation-view palette wiring.
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_))
        .WillOnce([&](EngravingItem* paletteMark, Qt::KeyboardModifiers) {
            undo->prepareChanges(muse::TranslatableString("undoableAction", "Articulation batch fixture"));
            auto* tx = score->transactionManager()->currentTransaction();
            if (!tx) {
                undo->rollbackChanges();
                return false;
            }
            for (auto* note : notes) {
                auto* chord = toNote(note)->chord();
                EditData drop;
                drop.dropElement = paletteMark->clone();
                drop.track = chord->track();
                drop.pos = chord->pageBoundingRect().topLeft();
                chord->drop(*tx, drop);
            }
            undo->commitChanges();
            return true;
        });
    EXPECT_CALL(*interaction, select(::testing::_, SelectType::REPLACE, staff_idx_t(0)))
        .WillOnce([&](const std::vector<EngravingItem*>& marks, SelectType, staff_idx_t) {
            EXPECT_EQ(marks.size(), targetCount - 1);
            for (size_t i = 0; i < marks.size(); ++i) {
                EXPECT_NE(marks[i], sample);
                EXPECT_EQ(marks[i], toNote(notes[i + 1])->chord()->hasArticulation(sample));
            }
            return muse::make_ok();
        });

    const auto revision = undo->currentStateIndex();
    const auto mark = AnchoredMark::parse(QStringLiteral("articulation"), QStringLiteral("articStaccatoAbove"));
    ASSERT_TRUE(mark);
    const auto start = std::chrono::steady_clock::now();
    ASSERT_TRUE(applySelectedAnchoredMark(notation, *mark, true));
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
    RecordProperty("selection_targets", static_cast<int>(targetCount));
    RecordProperty("apply_and_select_us", std::to_string(elapsed.count()));
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_EQ(seeded->hasArticulation(sample), sample);
    for (size_t i = 1; i < notes.size(); ++i) EXPECT_FALSE(toNote(notes[i])->chord()->hasArticulation(sample));
}

TEST_F(StaffNotationEditsTests, MultiNoteChordSlotMarksApplyOnceAndSelectOnlyNewMarks)
{
    score.reset(ScoreRW::readScore(muse::String(u"all_elements_data/moonlight.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));

    std::vector<Chord*> chords;
    for (auto* bar = score->firstMeasure(); bar && chords.size() < 3; bar = bar->nextMeasure()) {
        for (auto* segment = bar->first(); segment && chords.size() < 3; segment = segment->next()) {
            auto* entry = segment->element(0);
            if (!entry || !entry->isChord()) continue;
            auto* chord = toChord(entry);
            if (!chord->arpeggio() && !chord->tremoloSingleChord() && !chord->tremoloTwoChord()) chords.push_back(chord);
        }
    }
    ASSERT_EQ(chords.size(), 3u);
    std::vector<EngravingItem*> selected{chords[0]->upNote(), chords[1]->upNote(), chords[1]->upNote(), chords[2]->upNote()};
    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(selected));
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    for (const auto& test : {std::pair{QStringLiteral("arpeggio"), QStringLiteral("up")},
                             std::pair{QStringLiteral("tremolo"), QStringLiteral("16")}}) {
        const auto mark = AnchoredMark::parse(test.first, test.second);
        ASSERT_TRUE(mark && mark->supportsRange());
        const auto slot = [&](Chord* chord) -> EngravingItem* {
            if (test.first == QStringLiteral("arpeggio")) return chord->arpeggio();
            return chord->tremoloSingleChord();
        };
        selected = {chords[0]->upNote()};
        const auto initial = undo->currentStateIndex();
        EXPECT_FALSE(applySelectedAnchoredMark(notation, *mark, true));
        EXPECT_EQ(undo->currentStateIndex(), initial);
        EXPECT_EQ(slot(chords[0]), nullptr);
        selected.push_back(chords[0]->upNote());
        EXPECT_CALL(*interaction, select(::testing::_, SelectType::REPLACE, staff_idx_t(0)))
            .WillOnce([&](const std::vector<EngravingItem*>& marks, SelectType, staff_idx_t) {
                EXPECT_EQ(marks, (std::vector<EngravingItem*>{slot(chords[0])}));
                return muse::make_ok();
            });
        ASSERT_TRUE(applySelectedAnchoredMark(notation, *mark, true));
        ASSERT_EQ(undo->currentStateIndex(), initial + 1);
        auto* existing = slot(chords[0]);
        ASSERT_NE(existing, nullptr);
        selected = {chords[0]->upNote(), chords[1]->upNote(), chords[1]->upNote(), chords[2]->upNote()};
        EXPECT_CALL(*interaction, select(::testing::_, SelectType::REPLACE, staff_idx_t(0)))
            .WillOnce([&](const std::vector<EngravingItem*>& marks, SelectType, staff_idx_t) {
                EXPECT_EQ(marks, (std::vector<EngravingItem*>{slot(chords[1]), slot(chords[2])}));
                return muse::make_ok();
            });
        const auto revision = undo->currentStateIndex();
        ASSERT_TRUE(applySelectedAnchoredMark(notation, *mark, true));
        EXPECT_EQ(undo->currentStateIndex(), revision + 1);
        for (auto* chord : chords) EXPECT_NE(slot(chord), nullptr);
        ASSERT_TRUE(applySelectedAnchoredMark(notation, *mark, true)); // Existing marks stay untouched.
        EXPECT_EQ(undo->currentStateIndex(), revision + 1);
        undo->undo(nullptr);
        EXPECT_EQ(undo->currentStateIndex(), revision);
        EXPECT_EQ(slot(chords[0]), existing);
        EXPECT_EQ(slot(chords[1]), nullptr);
        EXPECT_EQ(slot(chords[2]), nullptr);
        undo->undo(nullptr);
        EXPECT_EQ(undo->currentStateIndex(), initial);
        for (auto* chord : chords) EXPECT_EQ(slot(chord), nullptr);
    }
}

TEST_F(StaffNotationEditsTests, FermataCanAttachToWholeMeasureRest)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    auto* segment = first ? first->findSegment(SegmentType::ChordRest, first->tick()) : nullptr;
    ASSERT_TRUE(segment);
    auto* rest = segment->element(VOICES);
    ASSERT_TRUE(rest && rest->isRest());
    const auto ticks = toRest(rest)->ticks();
    ON_CALL(*selection, element()).WillByDefault(Return(rest));
    const std::vector<EngravingItem*> selected{rest};
    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(selected));
    StaffNotationEdits scoped(project, StaffSelectionScope::MarkRange);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    const auto rev = undo->currentStateIndex();
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("articulation"), QStringLiteral("articStaccatoAbove")));
    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("fermata"), QStringLiteral("fermataAbove")));
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, VOICES, VOICES));
    EXPECT_EQ(undo->currentStateIndex(), rev + 1);
    EXPECT_EQ(segment->element(VOICES), rest);
    EXPECT_EQ(toRest(rest)->ticks(), ticks);
    undo->undo(nullptr);
    EXPECT_FALSE(segment->findAnnotation(ElementType::FERMATA, VOICES, VOICES));
    EXPECT_EQ(segment->element(VOICES), rest);
}

TEST_F(StaffNotationEditsTests, InitialTempoFromEmptyStaffMeasureUpdatesScoreTempoAndUndoesOnce)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->tick().isZero() && score->nstaves() >= 2);
    auto* segment = first->findSegment(SegmentType::ChordRest, first->tick());
    ASSERT_TRUE(segment);
    auto* rest = segment->element(VOICES);
    ASSERT_TRUE(rest && rest->isRest());
    const auto oldTempo = score->tempo(first->tick());
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(first->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(first->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits scoped(project, StaffSelectionScope::AnnotationAnchor);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    const auto revision = undo->currentStateIndex();
    ASSERT_TRUE(scoped.insertSelectedTempo(QStringLiteral("quarter"), 144.0, QString(), QString()));
    auto* tempo = segment->findAnnotation(ElementType::TEMPO_TEXT, 0, score->nstaves() * VOICES - 1);
    ASSERT_TRUE(tempo);
    EXPECT_TRUE(tempo->systemFlag());
    EXPECT_NEAR(score->tempo(first->tick()).val, 2.4, 0.001);
    EXPECT_EQ(segment->element(VOICES), rest);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_NEAR(score->tempo(first->tick()).val, oldTempo.val, 0.001);
    EXPECT_EQ(segment->element(VOICES), rest);
}

TEST_F(StaffNotationEditsTests, FinalizedExpressionAndQuarterTempoApplyWithoutInteractivePalette)
{
    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* chord = note->chord();
    const auto at = [chord](ElementType type) {
        return chord->segment()->findAnnotation(type, chord->track(), chord->track());
    };
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    StaffNotationEdits scoped(project);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("<b>dolce</b>")));
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("quarterTempo"), QStringLiteral("2000")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);

    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    auto* expression = at(ElementType::EXPRESSION);
    ASSERT_TRUE(expression);
    EXPECT_EQ(static_cast<Expression*>(expression)->xmlText(), muse::String(u"cantabile"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at(ElementType::EXPRESSION));

    StaffNotationEdits tempoEdits(project);
    ASSERT_TRUE(tempoEdits.applySelectedMark(QStringLiteral("quarterTempo"), QStringLiteral("144")));
    auto* tempo = toTempoText(at(ElementType::TEMPO_TEXT));
    ASSERT_TRUE(tempo);
    EXPECT_EQ(tempo->xmlText(), muse::String(u"<sym>metNoteQuarterUp</sym> = 144"));
    EXPECT_NEAR(tempo->tempo().val, 2.4, 1e-8);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at(ElementType::TEMPO_TEXT));
}

TEST_F(StaffNotationEditsTests, TempoRestorationUsesNativeTypesAndRejectsMarkup)
{
    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* chord = note->chord();
    const auto at = [chord]() {
        return toTempoText(chord->segment()->findAnnotation(ElementType::TEMPO_TEXT, chord->track(), chord->track()));
    };
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    StaffNotationEdits scoped(project);
    EXPECT_FALSE(scoped.insertSelectedTempoRestoration(QStringLiteral("initial"), QStringLiteral("<b>tempo</b>")));
    EXPECT_FALSE(scoped.insertSelectedTempoRestoration(QStringLiteral("invalid"), QStringLiteral("tempo primo")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(scoped.insertSelectedTempoRestoration(QStringLiteral("previous"), QStringLiteral("a tempo")));
    ASSERT_TRUE(at());
    EXPECT_TRUE(at()->isATempo() && at()->followText());
    EXPECT_EQ(at()->xmlText(), muse::String(u"a tempo"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at());

    StaffNotationEdits initial(project);
    ASSERT_TRUE(initial.insertSelectedTempoRestoration(QStringLiteral("initial"), QStringLiteral("tempo primo")));
    ASSERT_TRUE(at());
    EXPECT_TRUE(at()->isTempoPrimo() && at()->followText());
    EXPECT_EQ(at()->xmlText(), muse::String(u"tempo primo"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at());
}

TEST_F(StaffNotationEditsTests, TypedTempoDescriptorsAndExactSelectedTempoEditPreserveUndo)
{
    const auto dotted = tempo::recipe(QStringLiteral("dotted-quarter"), 80.5, {}, {});
    ASSERT_TRUE(dotted);
    EXPECT_NEAR(dotted->playback, 2.0125, 1e-8);
    const auto relative = tempo::recipe(QStringLiteral("dotted-eighth"), 0.0, {}, QStringLiteral("quarter"));
    ASSERT_TRUE(relative);
    EXPECT_TRUE(relative->relative);
    EXPECT_NEAR(relative->playback, 4.0 / 3.0, 1e-8);
    const auto named = tempo::recipe({}, 52.5, QStringLiteral("Lento"), {});
    ASSERT_TRUE(named);
    EXPECT_EQ(named->printed, muse::String(u"Lento"));
    EXPECT_NEAR(named->playback, 0.875, 1e-8);
    EXPECT_FALSE(tempo::recipe(QStringLiteral("half"), 500.0, {}, {}));
    EXPECT_FALSE(tempo::recipe({}, 80, QStringLiteral("<b>Andante</b>"), {}));
    EXPECT_FALSE(tempo::recipe(QStringLiteral("quarter"), 80.0, {}, QStringLiteral("half")));

    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* tempoMark = Factory::createTempoText(score->dummy());
    tempoMark->setOwnershipParent(note->chord()->segment());
    tempoMark->setTrack(note->track());
    tempoMark->setXmlText(named->printed);
    tempoMark->setTempo(BeatsPerSecond(named->playback));
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture tempo"));
    score->undoAddElement(tempoMark);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();

    ON_CALL(*selection, element()).WillByDefault(Return(tempoMark));
    StaffNotationEdits editor(project);
    ASSERT_TRUE(editor.available());
    ASSERT_TRUE(editor.selectedTempoInfo().value("editable").toBool());
    EXPECT_NEAR(editor.selectedTempoInfo().value("bpm").toDouble(), 52.5, 1e-8);
    EXPECT_TRUE(editor.changeSelectedTempo(52.5));
    EXPECT_EQ(undo->currentStateIndex(), revision);
    ON_CALL(*selection, element()).WillByDefault(Return(note));
    EXPECT_FALSE(editor.changeSelectedTempo(90.0));
    ON_CALL(*selection, element()).WillByDefault(Return(tempoMark));
    ASSERT_TRUE(editor.changeSelectedTempo(90.0));
    EXPECT_EQ(tempoMark->xmlText(), muse::String(u"Lento"));
    EXPECT_NEAR(tempoMark->tempo().val, 1.5, 1e-8);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_NEAR(tempoMark->tempo().val, 0.875, 1e-8);
    EXPECT_EQ(tempoMark->xmlText(), muse::String(u"Lento"));

    // A printed absolute metronome value keeps its beat symbol and is updated
    // together with native playback in the same undoable command.
    tempoMark->setXmlText(dotted->printed);
    tempoMark->setTempo(BeatsPerSecond(dotted->playback));
    StaffNotationEdits printedEditor(project);
    ASSERT_TRUE(printedEditor.selectedTempoInfo().value("editable").toBool());
    ASSERT_TRUE(printedEditor.changeSelectedTempo(88.5));
    EXPECT_NEAR(tempoMark->tempoBpm(), 88.5, 1e-8);
    EXPECT_NEAR(tempoMark->tempo().val, 2.2125, 1e-8);
    undo->undo(nullptr);
    EXPECT_EQ(tempoMark->xmlText(), dotted->printed);
    EXPECT_NEAR(tempoMark->tempo().val, 2.0125, 1e-8);
}
TEST_F(StaffNotationEditsTests, KeySignatureUsesConcertKeyOnBothStavesAndOneUndo)
{
    score.reset(ScoreRW::readScore(muse::String(u"keysig_data/concert-pitch.mscx")));
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), 2u);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    const auto* first = score->firstMeasure();
    auto* entry = first->first(SegmentType::ChordRest)->element(0);
    ASSERT_TRUE(entry);
    ON_CALL(*selection, element()).WillByDefault(Return(entry));
    const auto tick = first->tick();
    auto* firstStaff = score->staff(0);
    auto* secondStaff = score->staff(1);
    const auto beforeFirst = firstStaff->keySigEvent(tick).concertKey();
    const auto beforeSecond = secondStaff->keySigEvent(tick).concertKey();
    StaffNotationEdits edit(project);
    ASSERT_TRUE(edit.available());
    EXPECT_FALSE(edit.setScoreKeySignature(8));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(edit.setScoreKeySignature(2));
    EXPECT_EQ(firstStaff->keySigEvent(tick).concertKey(), Key::D);
    EXPECT_EQ(secondStaff->keySigEvent(tick).concertKey(), Key::D);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(firstStaff->keySigEvent(tick).concertKey(), beforeFirst);
    EXPECT_EQ(secondStaff->keySigEvent(tick).concertKey(), beforeSecond);
}

TEST_F(StaffNotationEditsTests, ExistingVoltaEditsPassesAndHookWithOneUndo)
{
    score.reset(ScoreRW::readScore(muse::String(u"partialtie_data/volta_coda.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    Volta* ending = nullptr;
    for (const auto& pair : score->spannerMap().map()) {
        if (pair.second->isVolta() && toVolta(pair.second)->endings() == std::vector<int>{ 1 }) {
            ending = toVolta(pair.second);
            break;
        }
    }
    ASSERT_TRUE(ending);
    const auto text = ending->text();
    const auto oldHook = ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>();
    ASSERT_EQ(oldHook, HookType::HOOK_90);
    EXPECT_FALSE(editRepeatEnding(*ending, *undo, { 2, 1 }, EndingHook::Open));
    EXPECT_FALSE(editRepeatEnding(*ending, *undo, { 1, 1 }, EndingHook::Open));
    EXPECT_FALSE(editRepeatEnding(*ending, *undo, {}, EndingHook::Open));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(editRepeatEnding(*ending, *undo, { 1, 2 }, EndingHook::Open));
    EXPECT_EQ(ending->endings(), (std::vector<int>{ 1, 2 }));
    EXPECT_EQ(ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>(), HookType::NONE);
    EXPECT_EQ(ending->text(), text);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(ending->endings(), std::vector<int>{ 1 });
    EXPECT_EQ(ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>(), oldHook);
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    score->doLayout();
    ASSERT_FALSE(ending->segmentsEmpty());
    auto* segment = ending->frontSegment();
    ASSERT_TRUE(segment->isVoltaSegment());
    ON_CALL(*selection, element()).WillByDefault(Return(segment));
    ON_CALL(*interaction, isEditingElement()).WillByDefault(Return(true));
    ON_CALL(*interaction, isGripEditStarted()).WillByDefault(Return(true));
    {
        ON_CALL(*selection, isRange()).WillByDefault(Return(true));
        StaffNotationEdits range(project, true);
        EXPECT_FALSE(range.available());
        ON_CALL(*selection, isRange()).WillByDefault(Return(false));
    }
    {
        ON_CALL(*interaction, isDragStarted()).WillByDefault(Return(true));
        StaffNotationEdits dragging(project, true);
        EXPECT_FALSE(dragging.available());
        ON_CALL(*interaction, isDragStarted()).WillByDefault(Return(false));
    }
    StaffNotationEdits scoped(project, true);
    ASSERT_TRUE(scoped.available());
    const auto descriptor = scoped.repeatEndingState();
    EXPECT_EQ(descriptor.value(QStringLiteral("passes")).toList(), QVariantList{ 1 });
    EXPECT_EQ(descriptor.value(QStringLiteral("hook")).toString(), QStringLiteral("closed"));
    EXPECT_EQ(descriptor.value(QStringLiteral("label")).toString(), QStringLiteral("1."));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_FALSE(scoped.setMeasureTimeSignature(2, 4));
    EXPECT_FALSE(scoped.setRepeatEnding(2, true, QStringLiteral("<2>")));
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    EXPECT_TRUE(scoped.repeatEndingState().isEmpty());
    EXPECT_FALSE(scoped.setRepeatEnding(2, true, QStringLiteral("2.")));
    ON_CALL(*selection, element()).WillByDefault(Return(segment));
    ON_CALL(*interaction, isTextEditingStarted()).WillByDefault(Return(true));
    EXPECT_FALSE(scoped.setRepeatEnding(2, true, QStringLiteral("2.")));
    ON_CALL(*interaction, isTextEditingStarted()).WillByDefault(Return(false));
    ASSERT_TRUE(scoped.setRepeatEnding(2, true, QStringLiteral("2.")));
    EXPECT_EQ(ending->endings(), std::vector<int>{ 2 });
    EXPECT_EQ(ending->text(), muse::String(u"2."));
    EXPECT_EQ(ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>(), HookType::NONE);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(ending->text(), text);
    source.value = score.get();
}
TEST_F(StaffNotationEditsTests, DenseScoreExpressionReportsPreparationAndCommitSeparately)
{
    const auto file = qEnvironmentVariable("REPRISE_QA_DENSE_SCORE");
    if (file.isEmpty()) GTEST_SKIP() << "Set REPRISE_QA_DENSE_SCORE to the generated dense .mscz/.mscx";
    score.reset(ScoreRW::readScore(muse::String::fromQString(file), true));
    ASSERT_TRUE(score);
    ASSERT_GE(score->parts().size(), 7u);
    ASSERT_GE(score->npages(), 10u);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(score->nstaves()));
    auto elapsed = [](auto a, auto b) {
        return std::chrono::duration_cast<std::chrono::microseconds>(b - a).count();
    };
    using Clock = std::chrono::steady_clock;
    const auto endTick = score->endTick();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first);
    std::vector<std::pair<Fraction, Fraction>> ranges;
    for (int position : { 1, 3, 5, 7, 9 }) {
        auto* begin = score->tick2measure(endTick * Fraction(position, 10));
        ASSERT_TRUE(begin);
        auto* finish = begin;
        for (int n = 0; n < 32 && finish->nextMeasure(); ++n) finish = finish->nextMeasure();
        ranges.emplace_back(begin->tick(), finish->endTick());
    }

    std::vector<long long> prepare, apply;
    size_t selected = 0;
    ON_CALL(*interaction, select(::testing::_, SelectType::REPLACE, staff_idx_t(0)))
        .WillByDefault([&](const std::vector<EngravingItem*>& objects, SelectType, staff_idx_t) {
        selected = objects.size();
        for (auto* object : objects) EXPECT_TRUE(object && object->isExpression());
        return muse::make_ok();
    });
    for (const auto& [start, end] : ranges) {
        ON_CALL(*range, startTick()).WillByDefault(Return(start));
        ON_CALL(*range, endTick()).WillByDefault(Return(end));
        selected = 0;
        const auto revision = undo->currentStateIndex();
        const auto begin = Clock::now();
        StaffNotationEdits edit(project, StaffSelectionScope::AnnotationAnchor);
        auto ready = Clock::now();
        ASSERT_TRUE(edit.available());
        ASSERT_TRUE(edit.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("reprise perf cantabile")));
        auto finished = Clock::now();
        ASSERT_EQ(selected, score->nstaves());
        EXPECT_EQ(undo->currentStateIndex(), revision + 1);
        undo->undo(nullptr);
        EXPECT_EQ(undo->currentStateIndex(), revision);
        prepare.push_back(elapsed(begin, ready));
        apply.push_back(elapsed(ready, finished));
    }
    std::sort(prepare.begin(), prepare.end());
    std::sort(apply.begin(), apply.end());
    RecordProperty("dense_pages", std::to_string(score->npages()));
    RecordProperty("dense_parts", std::to_string(score->parts().size()));
    RecordProperty("dense_expression_prepare_median_us", std::to_string(prepare[prepare.size() / 2]));
    RecordProperty("dense_expression_apply_median_us", std::to_string(apply[apply.size() / 2]));
    RecordProperty("dense_expression_apply_max_us", std::to_string(apply.back()));
}

TEST_F(StaffNotationEditsTests, SelectedDurationTripletKeepsSpanAndReportsEditAndCommitTime)
{
    const auto file = qEnvironmentVariable("REPRISE_QA_DENSE_SCORE");
    score.reset(file.isEmpty() ? ScoreRW::readScore(muse::String(u"all_elements_data/moonlight.mscx"))
                               : ScoreRW::readScore(muse::String::fromQString(file), true));
    ASSERT_TRUE(score);
    source.value = score.get();

    struct Target {
        Fraction tick;
        track_idx_t track;
    };
    std::vector<Target> targets;
    // Spread the samples across the score, not just the first page.
    size_t measures = 0;
    for (auto* m = score->firstMeasure(); m; m = m->nextMeasure()) ++measures;
    const auto sampleSpacing = std::max<size_t>(1, measures / 16);
    size_t sinceSample = sampleSpacing;
    for (auto* measure = score->firstMeasure(); measure && targets.size() < 15; measure = measure->nextMeasure()) {
        if (++sinceSample < sampleSpacing) continue;
        for (auto* segment = measure->first(SegmentType::ChordRest); segment && segment->measure() == measure;
             segment = segment->next(SegmentType::ChordRest)) {
            const size_t count = targets.size();
            for (track_idx_t track = 0; track < score->ntracks(); ++track) {
                auto* entry = segment->cr(track);
                if (entry && entry->isChord() && !entry->tuplet() && !entry->isGrace()
                    && (entry->ticks() == Fraction(1, 8) || entry->ticks() == Fraction(1, 4)
                        || entry->ticks() == Fraction(1, 2) || entry->ticks() == Fraction(1, 1))) {
                    targets.push_back({entry->tick(), entry->track()});
                    sinceSample = 0;
                    break;
                }
            }
            if (targets.size() != count) break;
        }
    }
    ASSERT_GE(targets.size(), 8u);
    using Clock = std::chrono::steady_clock;
    auto elapsed = [](auto a, auto b) { return std::chrono::duration_cast<std::chrono::microseconds>(b - a).count(); };
    std::vector<long long> editTimes, commitTimes, totalTimes;
    std::vector<long long> relayoutTimes;
    long long maxInvalidatedTicks = 0;
    long long maxExtraBefore = 0;
    for (const auto& target : targets) {
        auto* entry = score->findCR(target.tick, target.track);
        ASSERT_TRUE(entry && entry->isChord());
        auto* original = toChord(entry);
        const auto pitch = original->upNote()->pitch();
        const auto nextTick = original->endTick();
        auto* next = score->findCR(nextTick, target.track);
        score->select(original->upNote(), SelectType::SINGLE);
        const auto revision = undo->currentStateIndex();

        const auto begin = Clock::now();
        undo->prepareChanges(muse::TranslatableString("undoableAction", "Add tuplet"));
        auto* tx = score->transactionManager()->currentTransaction();
        ASSERT_TRUE(tx);
        const auto tuplets = EditTuplet::addTuplets(*tx, score.get(), Fraction(3, 2),
                                                   TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET,
                                                   true, TupletSelectedDuration::TUPLET_LENGTH);
        const auto edited = Clock::now();
        const auto layoutStart = score->cmdState().startTick();
        const auto layoutEnd = score->cmdState().endTick();
        undo->commitChanges();
        const auto committed = Clock::now();
        editTimes.push_back(elapsed(begin, edited));
        commitTimes.push_back(elapsed(edited, committed));
        totalTimes.push_back(elapsed(begin, committed));
        ASSERT_GE(layoutStart, Fraction(0, 1));
        ASSERT_GE(layoutEnd, layoutStart);
        maxInvalidatedTicks = std::max(maxInvalidatedTicks, static_cast<long long>((layoutEnd - layoutStart).ticks()));
        maxExtraBefore = std::max(maxExtraBefore, static_cast<long long>((target.tick - layoutStart).ticks()));
        // Optional diagnostic: repeat the same layout in isolation after the
        // real command has completed. Never put this in the command's timing.
        if (qEnvironmentVariableIsSet("REPRISE_QA_RELAYOUT")) {
            const auto render = Clock::now();
            score->doLayoutRange(layoutStart, layoutEnd);
            relayoutTimes.push_back(elapsed(render, Clock::now()));
        }

        ASSERT_EQ(tuplets.size(), 1u);
        auto* tuplet = tuplets.front();
        EXPECT_EQ(tuplet->ratio(), Fraction(3, 2));
        EXPECT_EQ(tuplet->ticks(), original->ticks());
        EXPECT_EQ(tuplet->endTick(), nextTick);
        ASSERT_EQ(tuplet->elements().size(), 3u);
        const auto& group = tuplet->elements();
        ASSERT_TRUE(group.front()->isChord() && group[1]->isRest() && group[2]->isRest());
        EXPECT_EQ(toChord(group.front())->upNote()->pitch(), pitch);
        EXPECT_EQ(score->findCR(nextTick, target.track), next);
        EXPECT_EQ(undo->currentStateIndex(), revision + 1);
        undo->undo(nullptr);
        EXPECT_EQ(score->findCR(target.tick, target.track), original);
        EXPECT_EQ(undo->currentStateIndex(), revision);
    }
    auto report = [&](const char* medianKey, const char* maxKey, auto& times) {
        // Discard the first observation while the layout caches are warming up.
        std::sort(times.begin() + 1, times.end());
        RecordProperty(medianKey, std::to_string(times[1 + (times.size() - 1) / 2]));
        RecordProperty(maxKey, std::to_string(times.back()));
    };
    report("triplet_edit_median_us", "triplet_edit_max_us", editTimes);
    report("triplet_commit_median_us", "triplet_commit_max_us", commitTimes);
    report("triplet_total_median_us", "triplet_total_max_us", totalTimes);
    RecordProperty("triplet_max_invalidated_ticks", std::to_string(maxInvalidatedTicks));
    RecordProperty("triplet_max_lookback_ticks", std::to_string(maxExtraBefore));
    if (!relayoutTimes.empty()) {
        report("triplet_repeat_layout_median_us", "triplet_repeat_layout_max_us", relayoutTimes);
    }
    RecordProperty("triplet_samples", std::to_string(targets.size() - 1));
}


TEST_F(StaffNotationEditsTests, DenseScoreBridgeOperationsReportCommitAndUndo)
{
    const auto file = qEnvironmentVariable("REPRISE_QA_DENSE_SCORE");
    if (file.isEmpty()) GTEST_SKIP() << "Set REPRISE_QA_DENSE_SCORE to the final generated .mscz";
    score.reset(ScoreRW::readScore(muse::String::fromQString(QDir::fromNativeSeparators(file)), true));
    ASSERT_TRUE(score) << file.toStdString();
    ASSERT_GE(score->parts().size(), 7u);
    ASSERT_GE(score->npages(), 10u);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));

    std::vector<Fraction> starts;
    // The generator reserves measures 14 through 17 of each 24-bar cycle:
    // after the meter and instrument return, outside the existing endings.
    for (auto* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        if (measure->measureIndex() % 24 == 13 && measure->nextMeasure()
            && measure->nextMeasure()->nextMeasure() && measure->nextMeasure()->nextMeasure()->nextMeasure()) {
            starts.push_back(measure->tick());
        }
    }
    ASSERT_GE(starts.size(), 3u);
    std::vector<Fraction> samples;
    for (int fraction : {0, 1, 2, 3, 4}) {
        const auto start = starts[(starts.size() - 1) * fraction / 4];
        if (samples.empty() || samples.back() != start) samples.push_back(start);
    }

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));  // oboe, not the switched percussion staff
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    using Clock = std::chrono::steady_clock;
    const auto elapsed = [](auto a, auto b) {
        return std::chrono::duration_cast<std::chrono::microseconds>(b - a).count();
    };
    struct Timings {
        std::vector<long long> prepare, apply, undo;
        std::string rejected;
        size_t rejections = 0;
    };
    std::map<std::string, Timings> timings;

    const auto run = [&](const char* name, StaffSelectionScope scope, const auto& apply,
                         const auto& verify, const auto& restored) {
        auto& observations = timings[name];
        const auto revision = undo->currentStateIndex();
        const auto begin = Clock::now();
        StaffNotationEdits edit(project, scope);
        const auto ready = Clock::now();
        const auto result = apply(edit);
        const auto finished = Clock::now();
        if (result != QStringLiteral("applied")) {
            EXPECT_EQ(undo->currentStateIndex(), revision) << name << ": " << result.toStdString();
            restored();
            if (!observations.rejected.empty()) observations.rejected += ",";
            observations.rejected += result.toStdString();
            ++observations.rejections;
            return;
        }

        EXPECT_EQ(undo->currentStateIndex(), revision + 1) << name;
        verify();
        const auto undoStart = Clock::now();
        undo->undo(nullptr);
        const auto undoFinish = Clock::now();
        EXPECT_EQ(undo->currentStateIndex(), revision) << name;
        restored();
        observations.prepare.push_back(elapsed(begin, ready));
        observations.apply.push_back(elapsed(ready, finished));
        observations.undo.push_back(elapsed(undoStart, undoFinish));
    };
    const auto boolResult = [](bool ok) {
        return ok ? QStringLiteral("applied") : QStringLiteral("rejected");
    };

    for (const auto& start : samples) {
        auto* first = score->tick2measure(start);
        ASSERT_TRUE(first);
        auto* second = first->nextMeasure();
        auto* after = second ? second->nextMeasure() : nullptr;
        ASSERT_TRUE(after && after->nextMeasure() && after->nextMeasure()->nextMeasure());
        const auto secondTick = second->tick();
        const auto end = after->tick();
        const auto scoreEnd = score->endTick();
        ON_CALL(*range, startTick()).WillByDefault(Return(start));
        ON_CALL(*range, endTick()).WillByDefault(Return(end));

        auto* staff = score->staff(1);
        ASSERT_TRUE(staff);
        const auto clef = staff->clefType(start);
        const auto followingClef = staff->clefType(end);
        const auto adjacentClef = score->staff(2)->clefType(start);
        ASSERT_NE(clef, ClefTypeList(ClefType::F));
        run("clef", StaffSelectionScope::MeasureInterval,
            [](auto& edit) { return edit.changeSelectedClef(QStringLiteral("F")); },
            [&] {
                EXPECT_EQ(staff->clefType(start), ClefTypeList(ClefType::F));
                EXPECT_EQ(staff->clefType(end), followingClef);
                EXPECT_EQ(score->staff(2)->clefType(start), adjacentClef);
            },
            [&] { EXPECT_EQ(staff->clefType(start), clef); });

        const auto key = staff->keySigEvent(start).concertKey();
        const auto followingKey = staff->keySigEvent(end).concertKey();
        const Key targetKey = key == Key::D ? Key::G : Key::D;
        run("key", StaffSelectionScope::MeasureInterval,
            [&](auto& edit) { return edit.changeSelectedConcertKey(static_cast<int>(targetKey), false); },
            [&] {
                EXPECT_EQ(staff->keySigEvent(start).concertKey(), targetKey);
                EXPECT_EQ(staff->keySigEvent(end).concertKey(), followingKey);
            },
            [&] { EXPECT_EQ(staff->keySigEvent(start).concertKey(), key); });

        const auto oldMeter = score->tick2measure(start)->timesig();
        const auto followingMeter = score->tick2measure(end)->timesig();
        const auto restoreMeter = [&] {
            auto* restored = score->tick2measure(start);
            ASSERT_TRUE(restored);
            EXPECT_TRUE(restored->timesig().identical(oldMeter));
            EXPECT_EQ(score->endTick(), scoreEnd);
        };
        ASSERT_TRUE(oldMeter.identical(Fraction(4, 4)));
        run("meter_appearance", StaffSelectionScope::MeasureInterval,
            [](auto& edit) { return edit.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("common")); },
            [&] {
                const auto* sig = staff->timeSig(start);
                ASSERT_TRUE(sig);
                EXPECT_EQ(sig->timeSigType(), TimeSigType::FOUR_FOUR);
                EXPECT_EQ(score->tick2measure(end)->timesig(), followingMeter);
            }, restoreMeter);
        run("meter_rebar", StaffSelectionScope::MeasureInterval,
            [](auto& edit) { return edit.changeSelectedMeter(2, 4); },
            [&] {
                auto* changed = score->tick2measure(start);
                ASSERT_TRUE(changed);
                EXPECT_TRUE(changed->timesig().identical(Fraction(2, 4)));
                EXPECT_EQ(score->tick2measure(end)->timesig(), followingMeter);
                EXPECT_EQ(score->endTick(), scoreEnd);
            }, restoreMeter);

        const auto originalFlags = [&] {
            return std::make_pair(score->tick2measure(start)->repeatStart(), score->tick2measure(secondTick)->repeatEnd());
        };
        ASSERT_EQ(originalFlags(), std::make_pair(false, false));
        run("repeat_boundaries", StaffSelectionScope::CompleteMeasureSpan,
            [&](auto& edit) { return boolResult(edit.setSelectedRepeatSpanBoundaries(true, true, false)); },
            [&] { EXPECT_EQ(originalFlags(), std::make_pair(true, true)); },
            [&] { EXPECT_EQ(originalFlags(), std::make_pair(false, false)); });

        const auto exactVoltas = [&] {
            const auto& spans = score->spannerMap().map();
            return std::count_if(spans.begin(), spans.end(), [&](const auto& pair) {
                const auto* span = pair.second;
                return span && span->isVolta() && span->tick() == start && span->tick2() == end;
            });
        };
        ASSERT_EQ(exactVoltas(), 0);
        run("volta", StaffSelectionScope::MeasureInterval,
            [&](auto& edit) {
                const auto placement = edit.selectedVoltaPlacement();
                return placement == QStringLiteral("available")
                       ? boolResult(edit.insertSelectedVolta({1, 2}, true, QStringLiteral("1., 2."))) : placement;
            },
            [&] { EXPECT_EQ(exactVoltas(), 1); },
            [&] { EXPECT_EQ(exactVoltas(), 0); });

        const auto tempo = score->tempo(start);
        constexpr double bpm = 137.0;
        ASSERT_NE(tempo.val, bpm / 60.0);
        run("tempo", StaffSelectionScope::AnnotationAnchor,
            [&](auto& edit) { return boolResult(edit.insertSelectedTempo(QStringLiteral("quarter"), bpm, {}, {})); },
            [&] { EXPECT_NEAR(score->tempo(start).val, bpm / 60.0, 0.001); },
            [&] { EXPECT_NEAR(score->tempo(start).val, tempo.val, 0.001); });

        constexpr track_idx_t track = VOICES;
        const auto pitchAt = [&](const Fraction& tick) {
            const auto* m = score->tick2measure(tick);
            const auto* segment = m ? m->first(SegmentType::ChordRest) : nullptr;
            const auto* item = segment ? segment->element(track) : nullptr;
            return item && item->isChord() ? toChord(item)->upNote()->pitch() : -1;
        };
        const auto sourcePitch = pitchAt(start);
        const auto oldDestinationPitch = pitchAt(end);
        ASSERT_GE(sourcePitch, 0);
        ASSERT_GE(oldDestinationPitch, 0);
        ASSERT_NE(sourcePitch, oldDestinationPitch);
        auto* copyStart = score->tick2measure(start)->first(SegmentType::ChordRest);
        auto* copyEnd = score->tick2measure(end)->first(SegmentType::ChordRest);
        ASSERT_TRUE(copyStart && copyEnd);
        score->selection().setRange(copyStart, copyEnd, 1, 2);
        score->selection().updateSelectedElements();
        ON_CALL(*selection, mimeData()).WillByDefault([&] { return score->selection().mimeData(); });
        run("copy_following", StaffSelectionScope::MeasureInterval,
            [](auto& edit) { return edit.copySelectedRange(QStringLiteral("following"), 1); },
            [&] {
                EXPECT_EQ(pitchAt(start), sourcePitch);
                EXPECT_EQ(pitchAt(end), sourcePitch);
            },
            [&] { EXPECT_EQ(pitchAt(end), oldDestinationPitch); });
        score->deselectAll();
    }

    RecordProperty("dense_pages", std::to_string(score->npages()));
    RecordProperty("dense_parts", std::to_string(score->parts().size()));
    RecordProperty("dense_positions", std::to_string(samples.size()));
    const auto series = [&](const std::string& base, std::vector<long long> times) {
        if (times.empty()) return;
        if (times.size() >= 3) times.erase(times.begin());  // first successful sample is a warm-up
        std::sort(times.begin(), times.end());
        RecordProperty(base + "_median_us", std::to_string(times[times.size() / 2]));
        RecordProperty(base + "_max_us", std::to_string(times.back()));
    };
    for (const auto& [operation, observation] : timings) {
        const auto key = "dense_" + operation;
        RecordProperty(key + "_applied", std::to_string(observation.apply.size()));
        RecordProperty(key + "_rejected", std::to_string(observation.rejections));
        if (!observation.rejected.empty()) RecordProperty(key + "_rejected_reason", observation.rejected);
        series(key + "_prepare", observation.prepare);
        series(key + "_apply", observation.apply);
        series(key + "_undo", observation.undo);
    }
    // A total rejection is not a successful benchmark. Surface it instead
    // of presenting fallback or validation as mutation timings.
    for (const auto* operation : {"clef", "key", "meter_appearance", "repeat_boundaries", "volta", "tempo"}) {
        EXPECT_FALSE(timings.at(operation).apply.empty()) << operation << ": " << timings.at(operation).rejected;
    }
}


TEST_F(StaffNotationEditsTests, ClefReplacesSelectedStaffAtOneUndoBoundary)
{
    auto* staff = score->staff(0);
    const auto tick = score->firstMeasure()->tick();
    const auto before = staff->clef(tick);
    const auto replacement = before == ClefType::F ? ClefType::G : ClefType::F;
    const auto code = replacement == ClefType::F ? QStringLiteral("F") : QStringLiteral("G");
    StaffNotationEdits edit(project);
    ASSERT_TRUE(edit.available());
    ASSERT_TRUE(edit.apply(QStringLiteral("clef"), code));
    EXPECT_EQ(staff->clef(tick), replacement);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(edit.available());
    undo->undo(nullptr);
    EXPECT_EQ(staff->clef(tick), before);
}

TEST_F(StaffNotationEditsTests, CancelIncompatibleOrForeignSelectionDoesNotWrite)
{
    { StaffNotationEdits cancelled(project); ASSERT_TRUE(cancelled.available()); }
    StaffNotationEdits edit(project);
    EXPECT_FALSE(edit.apply(QStringLiteral("clef"), QStringLiteral("PERC")));
    EXPECT_FALSE(edit.apply(QStringLiteral("meter"), QStringLiteral("F")));
    EXPECT_FALSE(edit.apply(QStringLiteral("clef"), QStringLiteral("invalid")));
    ON_CALL(*project, currentNotation()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(edit.apply(QStringLiteral("clef"), QStringLiteral("F")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}
}
}

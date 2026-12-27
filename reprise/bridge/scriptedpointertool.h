// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include <vector>
#include <QElapsedTimer>
#include <QTimer>
#include <QStringList>
#include "rhythmicentry.h"
#include "boundedstaffcopy.h"

#include <QObject>
#include <QVariantMap>

#include "async/asyncable.h"
#include "extensions/iextensionsprovider.h"
#include "extensions/iextensionsession.h"
#include "notationanchors.h"
#include "hovercursorartwork.h"
#include "onsetaudition.h"
#include "pointertoolrouter.h"
#include "scopedinputobservation.h"
#include "scopedinputarticulation.h"
#include "selectedtabfretting.h"
#include "project/iprojectsession.h"

namespace mu::notation { struct NoteInputOverlayGeometry; }

namespace reprise {
// Convert the actual dispatched Qt modifier state; no synthesized input.
QString profileModifiers(Qt::KeyboardModifiers mods);
class SpanPreview;
class ScopedBundleSettings;
class StaffNotationEdits;
struct PassageEditorRequest {
    CopyArea source;
    CopyArea target;
    QString file;
    QString title;
    bool markings;
};

class GestureHost final : public QObject
{
    Q_OBJECT

public:
    GestureHost(mu::notation::IControlledView& view, const mu::notation::INotationConfiguration& config,
                const std::shared_ptr<mu::project::IProjectSession>& project = {});
    ~GestureHost() override;

    void open(const mu::notation::INotationPtr& notation);
    void setReleasePhase();
    void allowImmediateRangeContinuation(bool permit) { m_immediateRangeContinuation = permit; }
    void configureStorage(const QString& path, const QString& bundlePreferencePath = {});
    Q_INVOKABLE bool bundlePreferenceEnabled(const QString& setting) const;
    void clear();

    Q_INVOKABLE bool storeChordAnchor(qreal x, qreal y);
    Q_INVOKABLE bool hasChordAnchor() const;
    Q_INVOKABLE void clearChordAnchor();
    Q_INVOKABLE int copyMarkingsTo(qreal x, qreal y, bool articulations, bool dynamics);
    Q_INVOKABLE bool previewRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial);
    Q_INVOKABLE bool previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial, bool allowOverlap);
    Q_INVOKABLE bool commitNativeAlignedCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool previewMeasureAlignedRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool previewFilteredRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool commitRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool requestPassageCopyEditor(qreal x, qreal y, const QString& file, const QString& title, bool markings);
    std::optional<PassageEditorRequest> takePassageEditorRequest();
    Q_INVOKABLE int platformDragDistance() const;
    Q_INVOKABLE QString selectionHitType(qreal x, qreal y);
    Q_INVOKABLE bool hitMarkExactly(qreal x, qreal y, const QStringList& types);
    Q_INVOKABLE bool selectHitElement(qreal x, qreal y, const QString& expectedType);
    Q_INVOKABLE bool selectMeasureAt(qreal x, qreal y, bool allStaves);
    Q_INVOKABLE bool rememberMeasureSurfaceSelectionAt(qreal x, qreal y);
    Q_INVOKABLE bool selectMeasureSurfaceAt(qreal pressX, qreal pressY, qreal x, qreal y,
                                            bool roundPartialRange, bool stackWholeMeasure);
    Q_INVOKABLE bool startNoteInputAtNotehead(qreal x, qreal y);
    Q_INVOKABLE bool captureStart(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests);
    Q_INVOKABLE bool captureStaffMeasureRhythm(qreal x, qreal y);
    Q_INVOKABLE bool captureInputPosition(qreal x, qreal y);
    Q_INVOKABLE bool selectCapturedRhythm();
    Q_INVOKABLE bool hasLiveRangeSelection() const;
    // A one-use port for the captured score target, valid until the release callback finishes.
    Q_INVOKABLE QObject* capturedMeasureEdits(bool useRememberedInterval);
    Q_INVOKABLE bool hasSelectedRepeatEnding() const;
    Q_INVOKABLE bool rememberSelectedMeasureInterval();
    Q_INVOKABLE bool rememberSelectedMeasureIntervalAt(qreal x, qreal y);
    Q_INVOKABLE bool rememberCompleteMeasureSpanAt(qreal x, qreal y);
    Q_INVOKABLE bool selectRememberedMeasureInterval();
    Q_INVOKABLE bool selectRememberedMeasureIntervalWithStaffExtent();
    Q_INVOKABLE bool rememberScoreRangeAt(qreal x, qreal y);
    Q_INVOKABLE bool hasRememberedScoreRange() const;
    Q_INVOKABLE bool restoreRememberedScoreRange();
    Q_INVOKABLE bool beginElementRectangle(qreal x, qreal y, const QStringList& types);
    Q_INVOKABLE bool beginMarkMarquee(qreal x, qreal y, const QStringList& types, bool additiveClick);
    Q_INVOKABLE QString selectMarkMarquee(qreal x, qreal y, bool allowEntries, bool preferEntries, bool firstEntryPerStaff);
    Q_INVOKABLE bool selectMarkMarqueeClick(qreal x, qreal y, bool additive);
    Q_INVOKABLE bool selectUnmarkedRhythmAt(qreal x, qreal y, qreal radiusInViewPixels);
    Q_INVOKABLE bool applyMarqueeMark(const QString& kind, const QString& code, bool oncePerStaff);
    bool mayDeferMarqueeEditor() const { return m_marqueeSelectionSucceeded; }
    mu::notation::SelectedItemOverlayFilter selectedItemOverlayFilter() const;
    Q_INVOKABLE bool previewElementRectangle(qreal x, qreal y);
    Q_INVOKABLE bool selectElementRectangle(qreal x, qreal y);
    Q_INVOKABLE bool selectFilteredMeasureAt(qreal x, qreal y, const QStringList& types);
    Q_INVOKABLE bool projectRememberedScoreRange(const QStringList& types);
    Q_INVOKABLE void deleteFilteredSelection(const QStringList& types);
    void setDeleteKeyCommit(bool enabled) { m_deleteKeyCommit = enabled; }
    void prepareMeasureIntervalPress(bool adjacent);
    void prepareMeasureSurfacePress(bool adjacent, bool doublePress);
    void discardRememberedMeasureInterval();
    Q_INVOKABLE QVariantMap sampleTarget(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests);
    Q_INVOKABLE bool showSpanPreview(const QString& kind, qreal x, qreal y, bool useSampledTarget);
    Q_INVOKABLE QVariantMap storedSettings() const;
    Q_INVOKABLE bool applyMarkAt(qreal x, qreal y, const QString& kind, const QString& code);
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE bool commitSpan(const QString& kind);
    Q_INVOKABLE bool commitSpanToNextEntry(const QString& kind, bool includeRests);
    Q_INVOKABLE QVariantMap sampleOnset(qreal x, qreal y);
    Q_INVOKABLE bool auditionSampledOnset(bool selectedStaffOnly, int milliseconds);
    Q_INVOKABLE bool holdSampledOnset(bool selectedStaffOnly);
    Q_INVOKABLE void stopHeldAudition() { m_heldAudition.stop(); }
    Q_INVOKABLE bool playFromSampledOnset(bool selectedStaffOnly);
    Q_INVOKABLE bool enterNoteInputAtCapturedPosition(bool byDuration = false);
    Q_INVOKABLE QVariant displayedStepAt(qreal viewY) const;
    // Generic exact-note drag: preview is non-mutating; commit delegates to native vertical drag.
    Q_INVOKABLE bool beginVerticalNoteDrag(qreal x, qreal y);
    Q_INVOKABLE bool previewVerticalNoteDrag(qreal x, qreal y);
    Q_INVOKABLE bool commitVerticalNoteDrag(qreal x, qreal y, bool applyPreparedDuration = false);
    Q_INVOKABLE bool commitCapturedChordNoteRemoval(qreal x, qreal y);
    Q_INVOKABLE bool beginChordPitchReplacement(qreal x, qreal y, qreal maxStaffSpaces = 1.5);
    Q_INVOKABLE bool commitChordPitchReplacement(qreal x, qreal y, bool auditionChangedPitch = false);
    Q_INVOKABLE void cancelVerticalNoteDrag();

private:
    enum class Phase { Idle, Press, Move, Release };
    bool restoreRememberedMeasureInterval(bool preserveStaffExtent);
    bool rememberMeasureInterval(bool exactSpan);
    bool rememberMeasureIntervalAt(qreal x, qreal y, bool exactSpan);

    mu::notation::IControlledView& m_view;
    NotationAnchors m_anchors;
    NotationAnchors m_retainedAnchors;
    std::optional<NotationAnchors::ChordAnchor> m_retainedChord;
    struct RememberedMeasureInterval {
        std::weak_ptr<mu::notation::INotation> notation;
        mu::engraving::Fraction first;
        mu::engraving::Fraction last;
        mu::engraving::staff_idx_t firstStaff;
        mu::engraving::staff_idx_t endStaff;
        uint64_t revision;
        bool valid = true;

        bool contains(const mu::engraving::Fraction& measureTick, mu::engraving::staff_idx_t staff) const
        {
            return measureTick >= first && measureTick <= last && staff >= firstStaff && staff < endStaff;
        }
    };
    struct RememberedMeasureSurface {
        std::weak_ptr<mu::notation::INotation> notation;
        mu::engraving::Fraction measure;
        mu::engraving::staff_idx_t staff;
        uint64_t revision;
        std::optional<RememberedMeasureInterval> extent;
        bool partial = false;
    };
    std::optional<RememberedMeasureSurface> m_rememberedMeasureSurface;
    bool m_carriedMeasureSurface = false;
    std::optional<RememberedMeasureInterval> m_rememberedMeasures;
    std::optional<RememberedMeasureInterval> m_previousPressMeasures;
    bool m_carriedMeasureInterval = false;
    bool m_exactMeasureSpanAttempted = false;
    bool m_previousExactMeasureSpanAttempt = false;
    struct ScoreSegmentAddress {
        mu::engraving::Fraction barTick;
        mu::engraving::Fraction tick;
        mu::engraving::SegmentType type;
    };
    struct RememberedScoreRange {
        std::weak_ptr<mu::notation::INotation> notation;
        ScoreSegmentAddress start;
        std::optional<ScoreSegmentAddress> end;
        mu::engraving::staff_idx_t firstStaff = muse::nidx;
        mu::engraving::staff_idx_t endStaff = muse::nidx;
        uint64_t revision = 0;
        std::optional<std::vector<mu::engraving::EngravingItem*>> projection;
    };
    std::optional<RememberedScoreRange> m_rememberedRange;
    bool m_carriedScoreRange = false;
    bool m_immediateRangeContinuation = false;
    std::optional<muse::PointF> m_rectangleStart;
    std::optional<muse::PointF> m_rectangleEnd;
    QStringList m_rectangleTypes;
    QStringList m_outlineTypes;
    bool m_marqueeSelectionSucceeded = false;
    bool m_deleteKeyCommit = false;
    bool selectRectangleElements(const muse::PointF& end);
    struct VerticalNoteDrag {
        NotationAnchors::RhythmAnchor anchor;
        muse::PointF origin;
        qreal step = 0;
        int lastPreviewStep = 0;
    };
    std::optional<VerticalNoteDrag> m_verticalNoteDrag;
    std::optional<NotationAnchors::RhythmAnchor> m_pitchReplacement;
    std::optional<NotationAnchors::RhythmAnchor> m_start;
    bool previewRangeCopy(qreal x, qreal y, CopyAlignment alignment);
    std::optional<CopyArea> rangeCopyTarget(const CopyArea& source, qreal x, qreal y, CopyAlignment alignment) const;
    CopyAlignment m_copyAlignment = CopyAlignment::WholeMeasures;
    std::optional<CopyArea> m_copySource;
    std::optional<CopyArea> m_copyTarget;
    std::optional<uint64_t> m_copyRevision;
    bool m_nativeAlignedCopy = false;
    bool m_copyAllowsOverlap = false;
    std::optional<PassageEditorRequest> m_passageEditorRequest;
    std::optional<NotationAnchors::RhythmAnchor> m_target;
    std::optional<NotationAnchors::OnsetAnchor> m_onsetOrigin;
    std::optional<NotationAnchors::OnsetAnchor> m_sampledOnset;
    HeldOnsetAudition m_heldAudition;
    bool m_crossSystem = false;
    std::unique_ptr<SpanPreview> m_preview;
    std::unique_ptr<ScopedBundleSettings> m_storage;
    QString m_bundlePreferencePath;
    std::weak_ptr<mu::notation::INotation> m_notation;
    std::weak_ptr<mu::project::IProjectSession> m_project;
    std::unique_ptr<StaffNotationEdits> m_measureEdits;
    bool m_measureEditsIssued = false;
    Phase m_phase = Phase::Idle;
};

enum class ScriptInputSource { Pointer, KeyboardRhythm, PhysicalMidiRhythm };

class ScriptedPointerTool final : public PointerTool, public muse::async::Asyncable
{
public:
    ScriptedPointerTool(mu::notation::IControlledView& view, const mu::notation::INotationConfiguration& config,
                        std::shared_ptr<mu::project::IProjectSession> project,
                        std::shared_ptr<muse::extensions::IExtensionsProvider> extensions,
                        muse::extensions::ExtensionUri uri, muse::io::path_t script, QString toolOption,
                        std::string storageScope, ScriptInputSource inputSource);
    void enableProfileGestures(std::function<bool()> live);

    bool begin(const QMouseEvent& event) override;
    bool completedClickAllowsDoublePress() const override { return m_completedFilteredClick; }
    mu::notation::SelectedItemOverlayFilter selectedItemOverlayFilter() const override;
    void move(const QMouseEvent& event) override;
    void finish(const QMouseEvent& event) override;
    void cancel() override;
    void hover(const QHoverEvent& event) override;
    void clearHover() override;
    bool key(const QKeyEvent& event) override;
    bool profileNoteKey(const QKeyEvent& event, bool allowCursorTarget);
    bool ownsScopedInputDialog() const { return bool(m_inputArticulationChooserLifetime) || m_rhythmicDialogActive; }
    bool profileEntryCommand(const QKeyEvent& event, bool selectionMode = false, bool pointerRelease = false);
    bool profileNoteInputPointer(const QEvent& event, bool allowStart);
    bool profileNoteInputPreviewHeadOnly();
    bool profileNoteInputPreviewFollowsPointer();
    bool profileNoteInputDurationIndicatorHidden();
    bool profileNoteInputPreviewOption(const QString& key, const QString& value);
    QJSValue profileNoteInputPreviewChoice();
    bool profileNoteInputPreviewAt(const muse::PointF& pos);
    bool profileNoteInputToolbarCommand(const QString& command);
    bool profileAuditionKey(const QKeyEvent& event);
    bool isProfileAuditionTracking() const { return m_profilePointerTimer.isActive(); }
    bool rhythmicKey(const QKeyEvent& event);
    bool allowsPointerInNoteInput() const;
    bool useCursorOnlyPointerInNoteInput();
    std::vector<muse::RectF> renderInputOverlay(const mu::notation::NoteInputOverlayGeometry& geometry);
    void resetInputState() override;

private:
    bool call(const QString& function, const QMouseEvent& event, QJSValue* result = nullptr);
    bool deferProfileSelectionAction(const QString& code, bool dispatch = true);
    void deferOwnAction(const QString& code);
    void deferPassageEditor(const PassageEditorRequest& request);
    mu::engraving::leasedinput::Target fixedMidiTarget() const;
    void stopFixedMidi();
    void pollFixedMidi();

    bool ensureSession();
    bool profileKey(const QKeyEvent& event, bool noteEntryAudition = false);
    bool admitsProfilePlaybackKey(const QKeyEvent& event);
    bool profileSelectionActivation(const QKeyEvent& event);
    void sampleProfilePointer();
    bool profileNativeInputKey(const QKeyEvent& event, const mu::notation::INotationPtr& notation, const QString& sequence);
    bool deferInputArticulationChooser(const mu::notation::INotationPtr& notation, int id, const QString& file, const QString& title);
    mu::notation::IControlledView& m_view;
    GestureHost m_host;
    std::shared_ptr<mu::project::IProjectSession> m_project;
    std::shared_ptr<muse::extensions::IExtensionsProvider> m_extensions;
    muse::extensions::ExtensionUri m_uri;
    muse::io::path_t m_script;
    QString m_toolOption;
    ScriptInputSource m_inputSource;

    std::function<bool()> m_pointerLease;
    QVariantMap m_profileSettings;
    std::vector<int> m_profilePlaybackKeys;
    std::vector<int> m_profileSelectionActivationKeys;
    QStringList m_profileSelectionEntrySequences;
    std::vector<int> m_fixedMidiCancelKeys;
    QString m_hoverSettingsPath;
    struct HoverCursorPolicy {
        QStringList types;
        bool onlyUnmarked = false;
        std::optional<HoverCursorArtwork> artwork;
        std::optional<QCursor> cursor;
        qreal cursorDpr = 0;
    };
    std::optional<HoverCursorPolicy> m_hoverPolicy;
    qint64 m_hoverCursorPixmapKey = 0;
    std::unique_ptr<muse::extensions::IExtensionSession> m_session;
    QJSValue m_callbacks;
    QJSValue m_hostApi;
    QJSValue m_profileArticulationApi;
    ScopedInputArticulationPort m_profileArticulation;
    SelectedTabFretting m_selectedTabFretting;
    std::shared_ptr<const mu::notation::TupletOptions> m_pointerTupletOptions;
    std::shared_ptr<mu::notation::GraceEntryOptions> m_graceEntryOptions;
    std::shared_ptr<int> m_inputArticulationChooserLifetime;
    std::shared_ptr<bool> m_rhythmicOfferLifetime;
    bool m_rhythmicDialogActive = false;
    ScopedInputEpoch m_inputLifetime; // Hard lease edges; never rebased by a score write.
    ScopedInputEpoch m_inputEpoch;    // Native source notifications.
    ScopedInputObservation m_inputObservation { m_inputEpoch };
    std::shared_ptr<bool> m_actionTicket;
    QTimer m_profilePointerTimer;
    bool m_profilePointerTimerConnected = false;
    QTimer m_fixedMidiTimer;
    QElapsedTimer m_fixedMidiClock;
    mu::engraving::leasedinput::Target m_fixedMidiExpected;
    uint64_t m_fixedMidiGeneration = 0;
    uint64_t m_fixedMidiPanic = 0;
    uint64_t m_fixedMidiSeen = 0;
    bool m_fixedMidiPending = false;
    bool m_fixedMidiTimerConnected = false;
    std::optional<QPointF> m_lastPlainPress;
    Qt::KeyboardModifiers m_lastPressModifiers = Qt::NoModifier;
    QElapsedTimer m_plainPressClock;
    bool m_doublePress = false;
    bool m_completedFilteredClick = false;
    bool m_filteredClickContinuation = false;
    bool m_entryPressConsumed = false;
    bool m_entryDragTracking = false;
    bool m_entryDragMoved = false;
    bool m_entryDragRetime = false;
    bool m_entryRemoveChordNote = false;
    bool m_entryReplacePitch = false;
    bool m_entryAuditionChangedPitch = false;
    QPointF m_entryDragOrigin;
    bool m_loadFailed = false;
    bool m_moveFailed = false;
};
}

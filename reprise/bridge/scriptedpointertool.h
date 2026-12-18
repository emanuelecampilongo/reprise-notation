// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include <vector>
#include <QElapsedTimer>
#include <QTimer>
#include "rhythmicentry.h"
#include "boundedstaffcopy.h"

#include <QObject>
#include <QVariantMap>

#include "async/asyncable.h"
#include "extensions/iextensionsprovider.h"
#include "extensions/iextensionsession.h"
#include "notationanchors.h"
#include "pointertoolrouter.h"
#include "scopedinputobservation.h"
#include "scopedinputarticulation.h"
#include "selectedtabfretting.h"
#include "project/iprojectsession.h"

namespace mu::notation { struct NoteInputOverlayGeometry; }

namespace reprise {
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
    void configureStorage(const QString& path);
    void clear();

    Q_INVOKABLE bool storeChordAnchor(qreal x, qreal y);
    Q_INVOKABLE bool hasChordAnchor() const;
    Q_INVOKABLE void clearChordAnchor();
    Q_INVOKABLE int copyMarkingsTo(qreal x, qreal y, bool articulations, bool dynamics);
    Q_INVOKABLE bool previewRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool previewFilteredRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool commitRangeCopyAt(qreal x, qreal y);
    Q_INVOKABLE bool requestPassageCopyEditor(qreal x, qreal y, const QString& file, const QString& title, bool markings);
    std::optional<PassageEditorRequest> takePassageEditorRequest();
    Q_INVOKABLE int platformDragDistance() const;
    Q_INVOKABLE bool captureStart(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests);
    Q_INVOKABLE bool captureStaffMeasureRhythm(qreal x, qreal y);
    Q_INVOKABLE bool captureInputPosition(qreal x, qreal y);
    Q_INVOKABLE bool selectCapturedRhythm();
    // A one-use port for the captured score target, valid until the release callback finishes.
    Q_INVOKABLE QObject* capturedMeasureEdits(bool useRememberedInterval);
    Q_INVOKABLE bool hasSelectedRepeatEnding() const;
    Q_INVOKABLE bool rememberSelectedMeasureInterval();
    Q_INVOKABLE bool selectRememberedMeasureInterval();
    void prepareMeasureIntervalPress(bool adjacent);
    void discardRememberedMeasureInterval();
    Q_INVOKABLE QVariantMap sampleTarget(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests);
    Q_INVOKABLE bool showSpanPreview(const QString& kind, qreal x, qreal y, bool useSampledTarget);
    Q_INVOKABLE QVariantMap storedSettings() const;
    Q_INVOKABLE bool applyMarkAt(qreal x, qreal y, const QString& kind, const QString& code);
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE bool commitSpan(const QString& kind);
    Q_INVOKABLE QVariantMap sampleOnset(qreal x, qreal y);
    Q_INVOKABLE bool auditionSampledOnset(bool selectedStaffOnly, int milliseconds);
    Q_INVOKABLE bool playFromSampledOnset(bool selectedStaffOnly);
    Q_INVOKABLE bool enterNoteInputAtCapturedPosition(bool byDuration = false);
    Q_INVOKABLE QVariant displayedStepAt(qreal viewY) const;

private:
    enum class Phase { Idle, Press, Move, Release };

    mu::notation::IControlledView& m_view;
    NotationAnchors m_anchors;
    NotationAnchors m_retainedAnchors;
    std::optional<NotationAnchors::ChordAnchor> m_retainedChord;
    struct RememberedMeasureInterval {
        std::weak_ptr<mu::notation::INotation> notation;
        mu::engraving::Fraction first;
        mu::engraving::Fraction last;
        size_t revision;
    };
    std::optional<RememberedMeasureInterval> m_rememberedMeasures;
    std::optional<RememberedMeasureInterval> m_previousPressMeasures;
    bool m_carriedMeasureInterval = false;
    std::optional<NotationAnchors::RhythmAnchor> m_start;
    std::optional<CopyArea> rangeCopyTarget(const CopyArea& source, qreal x, qreal y) const;
    std::optional<CopyArea> m_copySource;
    std::optional<CopyArea> m_copyTarget;
    std::optional<PassageEditorRequest> m_passageEditorRequest;
    std::optional<NotationAnchors::RhythmAnchor> m_target;
    std::optional<NotationAnchors::OnsetAnchor> m_onsetOrigin;
    std::optional<NotationAnchors::OnsetAnchor> m_sampledOnset;
    bool m_crossSystem = false;
    std::unique_ptr<SpanPreview> m_preview;
    std::unique_ptr<ScopedBundleSettings> m_storage;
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
    void move(const QMouseEvent& event) override;
    void finish(const QMouseEvent& event) override;
    void cancel() override;
    bool key(const QKeyEvent& event) override;
    bool profileNoteKey(const QKeyEvent& event, bool allowCursorTarget);
    bool ownsScopedInputDialog() const { return bool(m_inputArticulationChooserLifetime) || m_rhythmicDialogActive; }
    bool profileEntryCommand(const QKeyEvent& event);
    bool rhythmicKey(const QKeyEvent& event);
    bool allowsPointerInNoteInput() const;
    bool useCursorOnlyPointerInNoteInput();
    std::vector<muse::RectF> renderInputOverlay(const mu::notation::NoteInputOverlayGeometry& geometry);
    void resetInputState() override;

private:
    bool call(const QString& function, const QMouseEvent& event, QJSValue* result = nullptr);
    void deferOwnAction(const QString& code);
    void deferPassageEditor(const PassageEditorRequest& request);
    mu::engraving::leasedinput::Target fixedMidiTarget() const;
    void stopFixedMidi();
    void pollFixedMidi();

    bool ensureSession();
    bool profileKey(const QKeyEvent& event);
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
    QTimer m_fixedMidiTimer;
    QElapsedTimer m_fixedMidiClock;
    mu::engraving::leasedinput::Target m_fixedMidiExpected;
    uint64_t m_fixedMidiGeneration = 0;
    uint64_t m_fixedMidiPanic = 0;
    uint64_t m_fixedMidiSeen = 0;
    bool m_fixedMidiPending = false;
    bool m_fixedMidiTimerConnected = false;
    std::optional<QPointF> m_lastPlainPress;
    QElapsedTimer m_plainPressClock;
    bool m_doublePress = false;
    bool m_loadFailed = false;
    bool m_moveFailed = false;
};
}

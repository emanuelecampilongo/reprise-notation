// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>

#include "modularity/ioc.h"
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVariantList>

#include "project/iprojectsession.h"

namespace mu::playback { class IPlaybackController; }


namespace reprise {
struct KeyChangeAppearance;
class StockPaletteIcons;
// A scoped, short-lived capability. The editor never sees an engraving
// pointer, a raw transaction, or a setter for another staff or measure.
enum class StaffSelectionScope { Element, RepeatEnding, MeasureInterval, MarkRange, CompleteMeasureSpan, AnnotationAnchor };

class StaffNotationEdits : public QObject
{
    Q_OBJECT

public:
    explicit StaffNotationEdits(const std::shared_ptr<mu::project::IProjectSession>& project, bool selectedEnding = false,
                               std::shared_ptr<mu::playback::IPlaybackController> playback = {});
    StaffNotationEdits(const std::shared_ptr<mu::project::IProjectSession>& project, StaffSelectionScope scope);
    ~StaffNotationEdits() override;

    bool available() const;
    void setStockPaletteContext(const muse::modularity::ContextPtr& context);
    // Presentation only; no palette cell or notation pointer is exposed.
    Q_INVOKABLE QVariantMap stockPaletteIcon(const QString& palette, const QString& item, const QVariantMap& appearance) const;
    Q_INVOKABLE bool setScoreKeySignature(int fifths);
    Q_INVOKABLE int clefMeasureCount() const;
    Q_INVOKABLE QVariantMap clefContext() const;
    Q_INVOKABLE QString changeSelectedClef(const QString& code);
    Q_INVOKABLE int keyMeasureCount() const;
    Q_INVOKABLE bool canTransposeSelectedKey() const;
    Q_INVOKABLE QVariantMap selectedKeyTransposeContext() const;
    Q_INVOKABLE QVariantMap selectedKeyTransposeContextWithPolicy(bool allowExplicitBoundaryInstrumentChange,
                                                                 bool preserveIndependentSilentKeys) const;
    Q_INVOKABLE QString changeSelectedConcertKey(int fifths, bool transposeNotes);
    Q_INVOKABLE QString changeSelectedConcertKeyWithAppearance(int fifths, bool transposeNotes, bool naturals, bool doubleBarline);
    Q_INVOKABLE QString changeSelectedConcertKeyWithPolicy(int fifths, bool transposeNotes, bool naturals, bool doubleBarline,
                                                          bool allowExplicitBoundaryInstrumentChange, bool preserveIndependentSilentKeys);
    Q_INVOKABLE QString changeSelectedAtonalKey(bool naturals, bool doubleBarline);
    Q_INVOKABLE bool canApplySelectedMark() const;
    Q_INVOKABLE bool hasMarkRange() const;
    Q_INVOKABLE bool auditionSelectedOnset(bool selectedStaffOnly, int milliseconds);
    Q_INVOKABLE QVariantMap tempoBpmLimits(const QString& beat) const;
    Q_INVOKABLE bool insertSelectedTempo(const QString& beat, double bpm, const QString& caption, const QString& rightBeat);
    Q_INVOKABLE bool insertSelectedTempoRestoration(const QString& restore, const QString& caption);
    Q_INVOKABLE QVariantMap selectedTempoInfo() const;
    Q_INVOKABLE bool changeSelectedTempo(double bpm);
    Q_INVOKABLE bool applySelectedMark(const QString& kind, const QString& code);
    Q_INVOKABLE bool canSetSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter) const;
    Q_INVOKABLE bool setSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter);
    bool setSelectedRepeatSpanBoundaries(bool startBefore, bool endAfter, bool startAfter);
    Q_INVOKABLE QVariantMap selectedWholeMeasureNumbers() const;
    Q_INVOKABLE int selectedRepeatPlayCount() const;
    Q_INVOKABLE bool setSelectedRepeatBoundariesWithCount(bool startBefore, bool endAfter, bool startAfter, int playCount);
    Q_INVOKABLE QVariantMap repeatEndingState() const;
    Q_INVOKABLE QString selectedVoltaPlacement() const;
    Q_INVOKABLE bool canCreatePairedEndings() const;
    Q_INVOKABLE bool createPairedEndings();
    Q_INVOKABLE QString navigationMarkAvailability(const QString& kind, const QString& preset) const;
    Q_INVOKABLE QString insertSelectedNavigationMark(const QString& kind, const QString& preset);
    Q_INVOKABLE bool insertSelectedVolta(const QVariantList& passes, bool open, const QString& label);
    Q_INVOKABLE bool setRepeatEnding(int pass, bool open, const QString& label);
    Q_INVOKABLE QVariantMap selectedRangeCopyLimits() const;
    Q_INVOKABLE QString copySelectedRange(const QString& direction, int count);
    Q_INVOKABLE QVariantMap previewSelectedDurationReflow(int numerator, int denominator, int dots) const;
    Q_INVOKABLE QString applySelectedDurationReflow(int numerator, int denominator, int dots);
    Q_INVOKABLE int meterMeasureCount() const;
    Q_INVOKABLE QString changeSelectedMeter(int numerator, int denominator);
    // Native engraving appearance: "numeric", "common", or "cut".
    Q_INVOKABLE QString changeSelectedMeterWithAppearance(int numerator, int denominator, const QString& appearance);
    Q_INVOKABLE QVariantMap requestTimeSignature();
    Q_INVOKABLE QString changeSelectedMeterWithDetails(int numerator, int denominator, const QString& appearance,
                                                     const QString& top, const QString& bottom, const QVariantList& groups);
    Q_INVOKABLE QString changeMeterFromSelection(int numerator, int denominator, const QString& appearance,
                                                 const QString& top, const QString& bottom, const QVariantList& groups);
    Q_INVOKABLE bool setMeasureTimeSignature(int numerator, int denominator);
    Q_INVOKABLE bool apply(const QString& kind, const QString& value);

private:
    QString changeMeter(int numerator, int denominator, const QString& appearance,
                        const QString& top, const QString& bottom, const QVariantList& groups, bool bounded);
    std::unique_ptr<StockPaletteIcons> m_stockPaletteIcons;
    muse::modularity::ContextPtr m_paletteContext;
    bool setScoreKeySignatureWithAppearance(int fifths, KeyChangeAppearance appearance, bool atonal = false);

    class State;
    std::unique_ptr<State> m_state;
    std::shared_ptr<mu::playback::IPlaybackController> m_playback;
};
}

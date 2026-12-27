# Reprise API and host binding index

[Developer guide contents](README.md)

Source: [Reprise source](../../../reprise). These are source signatures, not a compatibility promise. Only NotationGesturesApi in reprisebridgemodule.cpp is imported via require("MuseApi.NotationGestures"). Other headings collect injected objects and host bindings, not globally accessible APIs.

For copyable calls and context, start with [Callable Reprise examples](callable-examples.md).

## [passagecopyeditor.h](../../bridge/passagecopyeditor.h)

    Q_INVOKABLE bool markingsOnly() const
    Q_INVOKABLE QVariantMap copyLimits() const
    Q_INVOKABLE QString copyFiltered(bool articulations, bool dynamics)
    Q_INVOKABLE QString copyMultiple(bool down, int count)

## [reprisebridgemodule.cpp](../../bridge/reprisebridgemodule.cpp)

    Q_INVOKABLE bool toggle(const QString& script)
    Q_INVOKABLE bool toggle(const QString& script, const QString& toolOption)
    Q_INVOKABLE bool toggleRhythmicTool(const QString& script, const QString& source, const QString& toolOption)
    Q_INVOKABLE bool toggleRhythmicToolWithCursor(const QString& script, const QString& source, const QString& toolOption, const QString& cursorPresentation)
    Q_INVOKABLE bool arm(const QString& script, const QString& toolOption)
    Q_INVOKABLE bool releaseOwnTool()
    Q_INVOKABLE bool disarm(const QString& script)
    Q_INVOKABLE bool openSelectedStaffEditor(const QString& file, const QString& title)
    Q_INVOKABLE bool showInlineTool(const QString& file, const QString& title, const QString& script, const QString& option, bool stockPaletteIcons = false)
    Q_INVOKABLE bool openSelectedAnnotationEditor(const QString& file, const QString& title)
    Q_INVOKABLE bool openSelectedMarkEditor(const QString& file, const QString& title)
    Q_INVOKABLE bool openSelectedMeasureEditor(const QString& file, const QString& title)
    Q_INVOKABLE bool setSelectedMeasureSpanRepeatBoundaries(const QString& script, bool startBefore, bool endAfter, bool startAfter)
    Q_INVOKABLE bool insertSelectedPairedRepeatEndings(const QString& script)
    Q_INVOKABLE bool openSelectedWholeMeasureEditor(const QString& file, const QString& title)
    Q_INVOKABLE bool openSelectedRepeatEndingEditor(const QString& file, const QString& title)
    Q_INVOKABLE QVariantMap scopedToolPreferences(const QString& script)
    Q_INVOKABLE bool hasCompatibleMidiInput()
    Q_INVOKABLE bool openConfiguredPreferences()
    Q_INVOKABLE bool openEditor(const QString& file, const QString& title)

## [scopedbundlesettings.h](../../bridge/scopedbundlesettings.h)

    Q_INVOKABLE QVariantMap read() const
    Q_INVOKABLE bool compareAndSet(const QString& revision, const QVariantMap& value)
    Q_INVOKABLE QString compareAndSetRevision(const QString& revision, const QVariantMap& value)

## [scopededitoroffer.h](../../bridge/scopededitoroffer.h)

    Q_INVOKABLE bool approve(const QString& choice)
    Q_INVOKABLE QVariantMap take(const QString& ticket)
    Q_INVOKABLE QString createRepriseDesktopShortcut() const
    Q_INVOKABLE QString portableShortcut(int key, int modifiers) const
    Q_INVOKABLE QVariantMap effectiveShortcutConflicts(const QString& sequence) const

## [scriptedpointertool.h](../../bridge/scriptedpointertool.h)

    Q_INVOKABLE bool bundlePreferenceEnabled(const QString& setting) const
    Q_INVOKABLE bool storeChordAnchor(qreal x, qreal y)
    Q_INVOKABLE bool hasChordAnchor() const
    Q_INVOKABLE void clearChordAnchor()
    Q_INVOKABLE int copyMarkingsTo(qreal x, qreal y, bool articulations, bool dynamics)
    Q_INVOKABLE bool previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial)
    Q_INVOKABLE bool previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial, bool allowOverlap)
    Q_INVOKABLE bool commitNativeAlignedCopyAt(qreal x, qreal y)
    Q_INVOKABLE bool previewRangeCopyAt(qreal x, qreal y)
    Q_INVOKABLE bool previewMeasureAlignedRangeCopyAt(qreal x, qreal y)
    Q_INVOKABLE bool previewFilteredRangeCopyAt(qreal x, qreal y)
    Q_INVOKABLE bool commitRangeCopyAt(qreal x, qreal y)
    Q_INVOKABLE bool requestPassageCopyEditor(qreal x, qreal y, const QString& file, const QString& title, bool markings)
    Q_INVOKABLE int platformDragDistance() const
    Q_INVOKABLE QString selectionHitType(qreal x, qreal y)
    Q_INVOKABLE bool hitMarkExactly(qreal x, qreal y, const QStringList& types)
    Q_INVOKABLE bool selectHitElement(qreal x, qreal y, const QString& expectedType)
    Q_INVOKABLE bool selectMeasureAt(qreal x, qreal y, bool allStaves)
    Q_INVOKABLE bool rememberMeasureSurfaceSelectionAt(qreal x, qreal y)
    Q_INVOKABLE bool selectMeasureSurfaceAt(qreal pressX, qreal pressY, qreal x, qreal y, bool roundPartialRange, bool stackWholeMeasure)
    Q_INVOKABLE bool startNoteInputAtNotehead(qreal x, qreal y)
    Q_INVOKABLE bool captureStart(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests)
    Q_INVOKABLE bool captureStaffMeasureRhythm(qreal x, qreal y)
    Q_INVOKABLE bool captureInputPosition(qreal x, qreal y)
    Q_INVOKABLE bool selectCapturedRhythm()
    Q_INVOKABLE bool hasLiveRangeSelection() const
    Q_INVOKABLE QObject* capturedMeasureEdits(bool useRememberedInterval)
    Q_INVOKABLE bool hasSelectedRepeatEnding() const
    Q_INVOKABLE bool rememberSelectedMeasureInterval()
    Q_INVOKABLE bool rememberSelectedMeasureIntervalAt(qreal x, qreal y)
    Q_INVOKABLE bool rememberCompleteMeasureSpanAt(qreal x, qreal y)
    Q_INVOKABLE bool selectRememberedMeasureInterval()
    Q_INVOKABLE bool selectRememberedMeasureIntervalWithStaffExtent()
    Q_INVOKABLE bool rememberScoreRangeAt(qreal x, qreal y)
    Q_INVOKABLE bool hasRememberedScoreRange() const
    Q_INVOKABLE bool restoreRememberedScoreRange()
    Q_INVOKABLE bool beginElementRectangle(qreal x, qreal y, const QStringList& types)
    Q_INVOKABLE bool beginMarkMarquee(qreal x, qreal y, const QStringList& types, bool additiveClick)
    Q_INVOKABLE QString selectMarkMarquee(qreal x, qreal y, bool allowEntries, bool preferEntries, bool firstEntryPerStaff)
    Q_INVOKABLE bool selectMarkMarqueeClick(qreal x, qreal y, bool additive)
    Q_INVOKABLE bool selectUnmarkedRhythmAt(qreal x, qreal y, qreal radiusInViewPixels)
    Q_INVOKABLE bool applyMarqueeMark(const QString& kind, const QString& code, bool oncePerStaff)
    Q_INVOKABLE bool previewElementRectangle(qreal x, qreal y)
    Q_INVOKABLE bool selectElementRectangle(qreal x, qreal y)
    Q_INVOKABLE bool selectFilteredMeasureAt(qreal x, qreal y, const QStringList& types)
    Q_INVOKABLE bool projectRememberedScoreRange(const QStringList& types)
    Q_INVOKABLE void deleteFilteredSelection(const QStringList& types)
    Q_INVOKABLE QVariantMap sampleTarget(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests)
    Q_INVOKABLE bool showSpanPreview(const QString& kind, qreal x, qreal y, bool useSampledTarget)
    Q_INVOKABLE QVariantMap storedSettings() const
    Q_INVOKABLE bool applyMarkAt(qreal x, qreal y, const QString& kind, const QString& code)
    Q_INVOKABLE void clearPreview()
    Q_INVOKABLE bool commitSpan(const QString& kind)
    Q_INVOKABLE bool commitSpanToNextEntry(const QString& kind, bool includeRests)
    Q_INVOKABLE QVariantMap sampleOnset(qreal x, qreal y)
    Q_INVOKABLE bool auditionSampledOnset(bool selectedStaffOnly, int milliseconds)
    Q_INVOKABLE bool holdSampledOnset(bool selectedStaffOnly)
    Q_INVOKABLE void stopHeldAudition()
    Q_INVOKABLE bool playFromSampledOnset(bool selectedStaffOnly)
    Q_INVOKABLE bool enterNoteInputAtCapturedPosition(bool byDuration = false)
    Q_INVOKABLE bool beginVerticalNoteDrag(qreal x, qreal y)
    Q_INVOKABLE bool previewVerticalNoteDrag(qreal x, qreal y)
    Q_INVOKABLE bool commitVerticalNoteDrag(qreal x, qreal y, bool applyPreparedDuration = false)
    Q_INVOKABLE bool commitCapturedChordNoteRemoval(qreal x, qreal y)
    Q_INVOKABLE bool beginChordPitchReplacement(qreal x, qreal y, qreal maxStaffSpaces = 1.5)
    Q_INVOKABLE bool commitChordPitchReplacement(qreal x, qreal y)
    Q_INVOKABLE void cancelVerticalNoteDrag()
    Q_INVOKABLE QVariant displayedStepAt(qreal viewY) const

[GestureHost contracts and examples](method-reference.md#gesturehost-selection-marquees-and-follow-up-actions)

## [staffnotationedits.h](../../bridge/staffnotationedits.h)

    Q_INVOKABLE QVariantMap stockPaletteIcon(const QString& palette, const QString& item, const QVariantMap& appearance) const
    Q_INVOKABLE bool setScoreKeySignature(int fifths)
    Q_INVOKABLE int clefMeasureCount() const
    Q_INVOKABLE QVariantMap clefContext() const
    Q_INVOKABLE QString changeSelectedClef(const QString& code)
    Q_INVOKABLE int keyMeasureCount() const
    Q_INVOKABLE bool canTransposeSelectedKey() const
    Q_INVOKABLE QVariantMap selectedKeyTransposeContext() const
    Q_INVOKABLE QVariantMap selectedKeyTransposeContextWithPolicy(bool allowExplicitBoundaryInstrumentChange, bool preserveIndependentSilentKeys) const
    Q_INVOKABLE QString changeSelectedConcertKey(int fifths, bool transposeNotes)
    Q_INVOKABLE QString changeSelectedConcertKeyWithAppearance(int fifths, bool transposeNotes, bool naturals, bool doubleBarline)
    Q_INVOKABLE QString changeSelectedConcertKeyWithPolicy(int fifths, bool transposeNotes, bool naturals, bool doubleBarline, bool allowExplicitBoundaryInstrumentChange, bool preserveIndependentSilentKeys)
    Q_INVOKABLE QString changeSelectedAtonalKey(bool naturals, bool doubleBarline)
    Q_INVOKABLE bool canApplySelectedMark() const
    Q_INVOKABLE bool hasMarkRange() const
    Q_INVOKABLE bool auditionSelectedOnset(bool selectedStaffOnly, int milliseconds)
    Q_INVOKABLE QVariantMap tempoBpmLimits(const QString& beat) const
    Q_INVOKABLE bool insertSelectedTempo(const QString& beat, double bpm, const QString& caption, const QString& rightBeat)
    Q_INVOKABLE bool insertSelectedTempoRestoration(const QString& restore, const QString& caption)
    Q_INVOKABLE QVariantMap selectedTempoInfo() const
    Q_INVOKABLE bool changeSelectedTempo(double bpm)
    Q_INVOKABLE bool applySelectedMark(const QString& kind, const QString& code)
    Q_INVOKABLE bool canSetSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter) const
    Q_INVOKABLE bool setSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter)
    Q_INVOKABLE QVariantMap selectedWholeMeasureNumbers() const
    Q_INVOKABLE int selectedRepeatPlayCount() const
    Q_INVOKABLE bool setSelectedRepeatBoundariesWithCount(bool startBefore, bool endAfter, bool startAfter, int playCount)
    Q_INVOKABLE QVariantMap repeatEndingState() const
    Q_INVOKABLE QString selectedVoltaPlacement() const
    Q_INVOKABLE bool canCreatePairedEndings() const
    Q_INVOKABLE bool createPairedEndings()
    Q_INVOKABLE QString navigationMarkAvailability(const QString& kind, const QString& preset) const
    Q_INVOKABLE QString insertSelectedNavigationMark(const QString& kind, const QString& preset)
    Q_INVOKABLE bool insertSelectedVolta(const QVariantList& passes, bool open, const QString& label)
    Q_INVOKABLE bool setRepeatEnding(int pass, bool open, const QString& label)
    Q_INVOKABLE QVariantMap selectedRangeCopyLimits() const
    Q_INVOKABLE QString copySelectedRange(const QString& direction, int count)
    Q_INVOKABLE QVariantMap previewSelectedDurationReflow(int numerator, int denominator, int dots) const
    Q_INVOKABLE QString applySelectedDurationReflow(int numerator, int denominator, int dots)
    Q_INVOKABLE int meterMeasureCount() const
    Q_INVOKABLE QString changeSelectedMeter(int numerator, int denominator)
    Q_INVOKABLE QString changeSelectedMeterWithAppearance(int numerator, int denominator, const QString& appearance)
    Q_INVOKABLE QVariantMap requestTimeSignature()
    Q_INVOKABLE QString changeSelectedMeterWithDetails(int numerator, int denominator, const QString& appearance, const QString& top, const QString& bottom, const QVariantList& groups)
    Q_INVOKABLE QString changeMeterFromSelection(int numerator, int denominator, const QString& appearance, const QString& top, const QString& bottom, const QVariantList& groups)
    Q_INVOKABLE bool setMeasureTimeSignature(int numerator, int denominator)
    Q_INVOKABLE bool apply(const QString& kind, const QString& value)

## [stockpaletteicons.h](../../bridge/stockpaletteicons.h)

    Q_INVOKABLE QVariantMap icon(const QString& palette, const QString& item, const QVariantMap& appearance) const

## [scopedinputarticulation.h](../../bridge/scopedinputarticulation.h)

Injected callback port: settings() returns scoped values or an empty map. active() reads the live input lease. acquire() and release() require writable dispatch (not a shortcut dry run). The lease affects subsequent native notation input, not already inserted notes; it ends on input termination, method change, or native symbol removal. openChooser() requires a positive request id and authorized local form. The chooser's choose() records one validated articulation code, not a score edit.

    Q_INVOKABLE QVariantMap settings(const QString& module) const
    Q_INVOKABLE bool active() const
    Q_INVOKABLE bool acquire(const QString& symbol)
    Q_INVOKABLE bool release()
    Q_INVOKABLE bool openChooser(int id, const QString& file, const QString& title)
    Q_INVOKABLE bool choose(const QString& code)
## Host-only contracts (not imported)

- [Native note input](../../../src/notation/inotationnoteinput.h): prepareDuration and setTabInputString.
- [Notation view input hook](../../../src/notationscene/qml/MuseScore/NotationScene/inotationviewinputhook.h): noteInputPointerPolicy and noteInputOverlay.
- [Profile request validation](../../bridge/scriptedpointertool.cpp): scoped callbacks and typed results, not public direct invocations.

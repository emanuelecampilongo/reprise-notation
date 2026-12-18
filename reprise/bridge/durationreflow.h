// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QVariantMap>
#include <QString>
#include "notation/inotation.h"
#include "rhythmicentry.h"
namespace mu::engraving { class ChordRest; }
namespace reprise {
QVariantMap durationReflowPreview(mu::engraving::ChordRest* entry, int numerator, int denominator, int dots);
QString applyDurationReflow(const mu::notation::INotationPtr& notation, mu::engraving::ChordRest* entry,
                            int numerator, int denominator, int dots);

enum class RhythmicInsertSpill { NextEmptyMeasure, ThroughOccupiedMeasures, TruncateAtMeasureEnd };

// Internal lease-only splice. Preview and commit use the same explicitly
// chosen route. Non-destructive routes require a verified terminal whole
// measure rest; truncation never touches another bar or voice.
QVariantMap previewRhythmicInsertBefore(const mu::engraving::leasedinput::Target& expected,
    const mu::engraving::leasedinput::ResolveTarget& resolveCurrent, int denominator, int dots,
    const std::vector<mu::engraving::leasedinput::Pitch>& pitches,
    RhythmicInsertSpill spill = RhythmicInsertSpill::NextEmptyMeasure);
mu::engraving::leasedinput::EntryResult applyRhythmicInsertBefore(
    const mu::engraving::leasedinput::Target& expected, const mu::engraving::leasedinput::ResolveTarget& resolveCurrent,
    int denominator, int dots, const std::vector<mu::engraving::leasedinput::Pitch>& pitches,
    RhythmicInsertSpill spill = RhythmicInsertSpill::NextEmptyMeasure);
}

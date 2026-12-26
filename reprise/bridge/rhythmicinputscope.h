// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>

#include <QString>

#include "engraving/dom/noteval.h"
#include "engraving/dom/input.h"
#include "rhythmicentry.h"

namespace mu::engraving {
class Chord;
class ChordRest;
class Note;
class Score;
class Segment;
}

namespace reprise {

// Diatonic degrees relative to the displayed middle C, at this staff and
// score segment. Honors concert-pitch display, key and in-bar accidentals,
// and returns the engine's spelled NoteVal rather than a bare MIDI number.
std::optional<mu::engraving::NoteVal> resolveDisplayedDiatonicStep(const mu::engraving::Score& score,
                                                                 const mu::engraving::Segment& segment,
                                                                 mu::engraving::track_idx_t track, int offset);

// Uses the native chord-to-rest edit on a verified plain entry. Keeps the
// existing duration and onset without moving the note-input cursor.
mu::engraving::leasedinput::EntryResult replacePlainChordWithRest(mu::engraving::Chord& chord,
                                                                 mu::notation::INotationUndoStack& undo);

// Mouse-hit targets may differ from the previously selected entry.
enum class ExplicitEntryTarget { CurrentSelection, VerifiedPointer };

// Apply the host's ordinary duration edit, with its native gap handling.
mu::engraving::leasedinput::EntryResult retimeSelectedEntryWithNativeGap(
    mu::engraving::ChordRest& entry, mu::notation::INotationUndoStack& undo, const mu::engraving::TDuration& duration);
mu::engraving::leasedinput::EntryResult retimePointerNoteWithNativeGap(
    mu::engraving::Note& note, mu::notation::INotationUndoStack& undo, const mu::engraving::TDuration& duration);
mu::engraving::leasedinput::EntryResult retimeExplicitEntry(mu::engraving::ChordRest& entry,
                                                            mu::notation::INotationUndoStack& undo,
                                                            const mu::engraving::TDuration& duration,
                                                            std::optional<bool> expansion = {},
                                                            ExplicitEntryTarget source = ExplicitEntryTarget::CurrentSelection);

// Instantiate only inside a single trusted, synchronous key callback once the
// view verifies it owns active note input. Never wrap the score or resolver.
class RhythmicInputScope final
{
public:
    using ResolveTarget = mu::engraving::leasedinput::ResolveTarget;
    using EntryResult = mu::engraving::leasedinput::EntryResult;
    using CursorMove = mu::engraving::leasedinput::CursorMove;
    enum class MeasureDirection { Previous, Next, Current };
    enum class StaffDirection { Up, Down };
    enum class EntryDirection { Previous, Next };
    enum class CursorRestReplacement { EntireChord, SingletonChord };
    enum class CursorChordPitchEdit { Add, Remove };
    enum class EntryKind { SingleNote, Chord, Rest };
    enum class Accidental { DoubleFlat, Flat, Natural, Sharp, DoubleSharp, RaiseHalfStep, LowerHalfStep };
    enum class StemDirection { Automatic, Up, Down };
    struct Appearance {
        // Empty means that this operation is unavailable on the exact cursor entry.
        std::optional<bool> visible;
        std::optional<bool> stemUp;
        bool canCycleNoteSpelling = false;
        std::optional<bool> noteTiedForward;
        bool canResetRestOffset = false;
    };
    struct AppearanceRequest {
        std::optional<bool> visible;
        std::optional<StemDirection> stem;
        bool resetRestOffset = false;
    };
    struct AccidentalRequest {
        Accidental value;
        std::optional<int> displayedStep; // No fallback on a supplied but missing/ambiguous line.
        bool omitRedundantNatural = false;
    };
    struct Request {
        EntryKind kind;
        int numerator;
        int denominator;
        int dots;
        std::vector<mu::engraving::leasedinput::Pitch> notes;
        CursorMove cursorMove;
        std::optional<mu::engraving::Fraction> startTuplet = {};
        bool fillTupletRest = false;
    };

    explicit RhythmicInputScope(ResolveTarget resolve,
                               mu::engraving::NoteEntryMethod method = mu::engraving::NoteEntryMethod::BY_NOTE_NAME);
    RhythmicInputScope(const RhythmicInputScope&) = delete;
    RhythmicInputScope& operator=(const RhythmicInputScope&) = delete;

    QString cursorToken() const { return m_token; }
    EntryResult requestEntry(const QString& token, const Request& request);
    EntryResult moveMeasure(const QString& token, MeasureDirection direction);
    EntryResult moveStaff(const QString& token, StaffDirection direction);
    EntryResult moveEntry(const QString& token, EntryDirection direction);
    // At the end-of-score insertion boundary, the lease can only navigate.
    bool navigationOnly() const { return m_navigationOnly; }
    Appearance cursorAppearance() const;
    EntryResult setCursorAppearance(const QString& token, const AppearanceRequest& request);
    EntryResult cycleCursorNoteSpelling(const QString& token, bool both);
    EntryResult cycleAlignedCursorNoteSpelling(const QString& token, int displayedStep);
    EntryResult setNextCursorNoteTie(const QString& token, bool tied);
    EntryResult applyAccidental(const QString& token, const AccidentalRequest& request);
    EntryResult replaceCursorChordWithRest(const QString& token, CursorRestReplacement kind);
    EntryResult editCursorChordPitch(const QString& token, CursorChordPitchEdit operation, int displayedStep);
    EntryResult shortenEntry(const QString& token, int numerator, int denominator, int dots);
    EntryResult lengthenEntryOverRests(const QString& token, int numerator, int denominator, int dots);

private:
    EntryResult retimeEntry(const QString& token, int numerator, int denominator, int dots, bool mayConsumeRests);
    ResolveTarget m_resolve;
    mu::engraving::NoteEntryMethod m_method;
    mu::engraving::leasedinput::Target m_expected;
    QString m_token;
    bool m_navigationOnly = false;
};

bool isOwnedRhythmicContinuation(const mu::engraving::leasedinput::Target& before,
                                  const mu::engraving::leasedinput::Target& after,
                                  const RhythmicInputScope::Request& request,
                                  RhythmicInputScope::EntryResult outcome);
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "engraving/dom/accidental.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/score.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/utils.h"
#include "engraving/editing/noteinput.h"
#include "notation/types/noteinputtypes.h"

namespace mu::notation {
class PendingGraceEntry
{
public:
    using Score = engraving::Score;
    using Position = engraving::Position;
    using NoteType = engraving::NoteType;
    using AccidentalType = engraving::AccidentalType;
    using Chord = engraving::Chord;

    struct Anchor {
        const Score* score = nullptr;
        engraving::Fraction tick;
        engraving::track_idx_t track = muse::nidx;
        uint64_t cursorRevision = 0;
        bool operator==(const Anchor&) const = default;
    };

    struct Entry {
        Anchor anchor;
        engraving::NoteVal value;
        engraving::TDuration duration;
        NoteType type = NoteType::INVALID;
        AccidentalType force = AccidentalType::NONE;
    };

    enum class Stage { Rejected, Queued, Attach };

    bool setOptions(const std::shared_ptr<const GraceEntryOptions>& options)
    {
        if (!options || (options->noteType != NoteType::APPOGGIATURA && options->noteType != NoteType::ACCIACCATURA)) return false;
        const auto current = m_options.lock();
        if (current && current != options) return false;
        if (!current) clearQueued();
        m_options = options;
        return true;
    }

    bool engaged() const { return !m_options.expired(); }

    bool owns(const std::shared_ptr<const GraceEntryOptions>& options) const
    {
        return options && m_options.lock() == options;
    }

    bool enabled()
    {
        const auto options = liveOptions();
        return options && options->enabled;
    }

    void reset()
    {
        m_options.reset();
        clearQueued();
    }

    static std::optional<Position> keyboardPosition(const Score& score, const engraving::NoteInputParams& params)
    {
        using namespace engraving;
        const auto& cursor = score.inputState();
        if (!cursor.isValid() || !cursor.segment() || cursor.track() >= score.ntracks() || cursor.beyondScore()) return {};
        Position position;
        position.segment = cursor.segment();
        position.staffIdx = cursor.track() / VOICES;
        const auto* staff = score.staff(position.staffIdx);
        if (!staff) return {};
        // The native entry command has already chosen the octave based on the
        // score and input mode (resolveNoteInputParams). Do not choose it anew.
        position.line = relStep(params.step, staff->clef(position.segment->tick()));
        return position;
    }

    static std::optional<Position> pointerPosition(const Score& score, const muse::PointF& pos)
    {
        using namespace engraving;
        Position position;
        if (!score.getPosition(&position, pos, score.inputState().voice()) || !position.segment
            || position.beyondScore || position.staffIdx >= score.nstaves()) return {};
        const auto* staff = score.staff(position.staffIdx);
        const auto* type = staff ? staff->staffType(position.segment->tick()) : nullptr;
        if (!type || type->lineDistance().val() <= 0.) return {};
        // Match ordinary pointer note entry's staff-type offset correction.
        position.line -= type->stepOffset() + 2 * type->yoffset().val() / type->lineDistance().val();
        return position;
    }

    std::optional<Entry> prepare(const Score& score, const Position& position)
    {
        using namespace engraving;
        const auto options = liveOptions();
        if (!options || !options->enabled || score.readOnly()) return {};
        const auto target = anchorAt(score, position);
        if (!target) return {};
        const auto& cursor = score.inputState();
        const auto duration = cursor.duration();
        if (!duration.isValid() || duration.isZero() || duration.isMeasure() || cursor.rest()) return {};
        const auto* staff = score.staff(position.staffIdx);
        if (!staff || !staff->isPitchedStaff(target->tick) || staff->links() || staff->isTabStaff(target->tick)
            || staff->staffType(target->tick)->group() != StaffGroup::STANDARD) return {};
        const auto accidental = cursor.accidentalType();
        bool error = false;
        auto value = NoteInput::noteValForPosition(&score, position, accidental, error);
        if (error || value.pitch < 0 || value.pitch > 127) return {};
        AccidentalType force = AccidentalType::NONE;
        if (accidental != AccidentalType::NONE) {
            const auto implicit = NoteInput::noteValForPosition(&score, position, AccidentalType::NONE, error);
            if (!error && implicit.pitch == value.pitch) force = accidental;
        }
        return Entry{*target, value, duration, options->noteType, force};
    }

    Stage stage(const Score& score, const Entry& entry)
    {
        if (!enabled() || entry.anchor.score != &score || score.inputState().cursorRevision() != entry.anchor.cursorRevision)
            return Stage::Rejected;
        if (m_anchor && *m_anchor != entry.anchor) clearQueued();
        if (eligiblePrincipal(score, entry.anchor)) {
            // A previously empty slot acquired a chord by some other path.
            // Do not silently attach an old queued run to that edit.
            clearQueued();
            return Stage::Attach;
        }
        const auto* current = chordRestAt(score, entry.anchor);
        if (current && (!current->isRest() || current->isMMRest() || current->links())) return Stage::Rejected;
        if (m_entries.size() == maxQueued) return Stage::Rejected;
        m_anchor = entry.anchor;
        m_entries.push_back(entry);
        return Stage::Queued;
    }

    // Before the native score mutation, capture which slot, if any, owns a run.
    // Passing no/another position consumes no score operation, but retires a
    // pending sequence whose cursor has gone stale.
    std::optional<Anchor> pendingFor(const Score& score, const std::optional<Position>& position)
    {
        if (!liveOptions() || !m_anchor) return {};
        const auto candidate = position ? anchorAt(score, *position) : std::nullopt;
        if (candidate == m_anchor && !eligiblePrincipal(score, *candidate)) return candidate;
        clearQueued();
        return {};
    }

    // The caller must be in the same native transaction that created the
    // principal. Resolve by score, track and exact tick, not by selection.
    size_t attachQueued(const Score& score, const Anchor& before)
    {
        if (!liveOptions() || !m_anchor || *m_anchor != before) return 0;
        auto* chord = eligiblePrincipal(score, before);
        if (!chord) return 0;
        auto entries = std::move(m_entries);
        clearQueued();
        for (const auto& entry : entries) append(*chord, entry);
        return entries.size();
    }

    bool attachSingle(const Score& score, const Entry& entry)
    {
        if (!enabled() || score.inputState().cursorRevision() != entry.anchor.cursorRevision) return false;
        auto* chord = eligiblePrincipal(score, entry.anchor);
        if (!chord) return false;
        append(*chord, entry);
        return true;
    }

private:
    static constexpr size_t maxQueued = 64;

    std::shared_ptr<const GraceEntryOptions> liveOptions()
    {
        auto options = m_options.lock();
        if (!options) clearQueued();
        return options;
    }

    void clearQueued()
    {
        m_anchor.reset();
        m_entries.clear();
    }

    static std::optional<Anchor> anchorAt(const Score& score, const Position& position)
    {
        using namespace engraving;
        const auto& cursor = score.inputState();
        if (!position.segment || position.segment->score() != &score || position.beyondScore
            || !position.segment->isChordRestType() || position.staffIdx >= score.nstaves()
            || !cursor.noteEntryMode() || !cursor.usingNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME)
            || !cursor.cursorRevision()) return {};
        const auto track = position.staffIdx * VOICES + cursor.voice();
        if (track >= score.ntracks()) return {};
        const auto* measure = position.segment->measure();
        if (!measure || measure->isMMRest() || measure->isMeasureRepeatGroup(position.staffIdx)) return {};
        return Anchor{&score, position.segment->tick(), track, cursor.cursorRevision()};
    }

    static engraving::ChordRest* chordRestAt(const Score& score, const Anchor& anchor)
    {
        if (anchor.score != &score || anchor.track >= score.ntracks()) return nullptr;
        auto* measure = score.tick2measure(anchor.tick);
        if (!measure || measure->isMMRest()) return nullptr;
        auto* segment = measure->tick2segment(anchor.tick);
        return segment ? segment->cr(anchor.track) : nullptr;
    }

    static Chord* eligiblePrincipal(const Score& score, const Anchor& anchor)
    {
        using namespace engraving;
        auto* entry = chordRestAt(score, anchor);
        if (!entry || !entry->isChord() || entry->links() || entry->staffMove()) return nullptr;
        auto* chord = toChord(entry);
        return chord->noteType() == NoteType::NORMAL && chord->staff() && !chord->staff()->links()
            && chord->staff()->isPitchedStaff(anchor.tick) && !chord->staff()->isTabStaff(anchor.tick)
            && !chord->tremoloTwoChord() ? chord : nullptr;
    }

    static void append(Chord& principal, const Entry& entry)
    {
        using namespace engraving;
        auto* score = principal.score();
        auto* chord = Factory::createChord(&principal);
        chord->setTrack(principal.track());
        chord->setDurationType(entry.duration);
        chord->setTicks(entry.duration.fraction());
        chord->setNoteType(entry.type);
        chord->setGraceIndex(principal.graceNotes().size());
        auto* note = Factory::createNote(chord);
        note->setTrack(principal.track());
        note->setNval(entry.value, entry.anchor.tick);
        if (entry.force != AccidentalType::NONE) {
            auto* accidental = Factory::createAccidental(note);
            accidental->setTrack(principal.track());
            accidental->setAccidentalType(entry.force);
            accidental->setRole(AccidentalRole::USER);
            note->add(accidental);
        }
        chord->add(note);
        chord->setShowStemSlash(entry.type == NoteType::ACCIACCATURA);
        score->undoAddElement(chord, /*addToLinkedStaves*/ false);
    }

    std::weak_ptr<const GraceEntryOptions> m_options;
    std::optional<Anchor> m_anchor;
    std::vector<Entry> m_entries;
};
}

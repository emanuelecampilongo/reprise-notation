// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <optional>
#include <QJSValue>
#include "rhythmicinputscope.h"

namespace reprise {
struct ScopedMeasureMove {
    QString token;
    RhythmicInputScope::MeasureDirection direction;
};

inline std::optional<ScopedMeasureMove> parseScopedMeasureMove(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto direction = value.property(QStringLiteral("direction"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("measure-move") || !direction.isString()) return {};
    const auto move = direction.toString();
    using Direction = RhythmicInputScope::MeasureDirection;
    if (move == QStringLiteral("previous")) return ScopedMeasureMove { token.toString(), Direction::Previous };
    if (move == QStringLiteral("current")) return ScopedMeasureMove { token.toString(), Direction::Current };
    if (move == QStringLiteral("next")) return ScopedMeasureMove { token.toString(), Direction::Next };
    return {};
}
struct ScopedEntryMove {
    QString token;
    RhythmicInputScope::EntryDirection direction;
};

inline std::optional<ScopedEntryMove> parseScopedEntryMove(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto direction = value.property(QStringLiteral("direction"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("entry-move") || !direction.isString()) return {};
    using Direction = RhythmicInputScope::EntryDirection;
    if (direction.toString() == QStringLiteral("previous")) return ScopedEntryMove { token.toString(), Direction::Previous };
    if (direction.toString() == QStringLiteral("next")) return ScopedEntryMove { token.toString(), Direction::Next };
    return {};
}

struct ScopedStaffMove {
    QString token;
    RhythmicInputScope::StaffDirection direction;
};

inline std::optional<ScopedStaffMove> parseScopedStaffMove(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto direction = value.property(QStringLiteral("direction"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("staff-move") || !direction.isString()) return {};
    using Direction = RhythmicInputScope::StaffDirection;
    const auto move = direction.toString();
    if (move == QStringLiteral("up")) return ScopedStaffMove { token.toString(), Direction::Up };
    if (move == QStringLiteral("down")) return ScopedStaffMove { token.toString(), Direction::Down };
    return {};
}

struct ScopedAppearanceChange {
    QString token;
    RhythmicInputScope::AppearanceRequest edit;
};

inline std::optional<ScopedAppearanceChange> parseScopedAppearanceChange(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto visible = value.property(QStringLiteral("visible"));
    const auto stem = value.property(QStringLiteral("stem"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("set-entry-appearance")) return {};
    const auto reset = value.property(QStringLiteral("resetRestOffset"));
    if (!reset.isUndefined()) {
        if (!reset.isBool() || !reset.toBool() || !visible.isUndefined() || !stem.isUndefined()) return {};
        return ScopedAppearanceChange { token.toString(), { std::nullopt, std::nullopt, true } };
    }
    if (visible.isBool() && stem.isUndefined()) {
        return ScopedAppearanceChange { token.toString(), { visible.toBool(), std::nullopt } };
    }
    if (!visible.isUndefined() || !stem.isString()) return {};
    using Direction = RhythmicInputScope::StemDirection;
    const auto id = stem.toString();
    if (id == QStringLiteral("up")) return ScopedAppearanceChange { token.toString(), { std::nullopt, Direction::Up } };
    if (id == QStringLiteral("down")) return ScopedAppearanceChange { token.toString(), { std::nullopt, Direction::Down } };
    if (id == QStringLiteral("auto")) return ScopedAppearanceChange { token.toString(), { std::nullopt, Direction::Automatic } };
    return {};
}

struct ScopedCursorNoteChange {
    QString token;
    enum class Kind { CycleSpelling, CycleAlignedSpelling, SetNextTie } kind;
    bool enabled;
    int displayedStep = 0;
};

inline std::optional<ScopedCursorNoteChange> parseScopedCursorNoteChange(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto both = value.property(QStringLiteral("both"));
    const auto tied = value.property(QStringLiteral("tied"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()) return {};
    const auto id = kind.toString();
    using Kind = ScopedCursorNoteChange::Kind;
    if (id == QStringLiteral("cycle-note-spelling") && both.isBool() && tied.isUndefined()) {
        return ScopedCursorNoteChange { token.toString(), Kind::CycleSpelling, both.toBool() };
    }
    if (id == QStringLiteral("cycle-aligned-note-spelling") && both.isUndefined() && tied.isUndefined()) {
        const auto step = value.property(QStringLiteral("displayedStep"));
        if (!step.isNumber()) return {};
        const auto n = step.toNumber();
        if (!std::isfinite(n) || std::floor(n) != n || n < -127 || n > 127) return {};
        return ScopedCursorNoteChange { token.toString(), Kind::CycleAlignedSpelling, false, static_cast<int>(n) };
    }
    if (id == QStringLiteral("set-note-tie-next") && tied.isBool() && both.isUndefined()) {
        return ScopedCursorNoteChange { token.toString(), Kind::SetNextTie, tied.toBool() };
    }
    return {};
}

struct ScopedCursorRestReplacement {
    QString token;
    RhythmicInputScope::CursorRestReplacement mode;
};

inline std::optional<ScopedCursorRestReplacement> parseScopedCursorRestReplacement(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto mode = value.property(QStringLiteral("mode"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("replace-cursor-chord-with-rest") || !mode.isString()) return {};
    using Replacement = RhythmicInputScope::CursorRestReplacement;
    const auto id = mode.toString();
    if (id == QStringLiteral("entire-chord")) return ScopedCursorRestReplacement{token.toString(), Replacement::EntireChord};
    if (id == QStringLiteral("singleton-chord")) return ScopedCursorRestReplacement{token.toString(), Replacement::SingletonChord};
    return {};
}

struct ScopedCursorChordPitchEdit {
    QString token;
    RhythmicInputScope::CursorChordPitchEdit operation;
    int displayedStep;
};

inline std::optional<ScopedCursorChordPitchEdit> parseScopedCursorChordPitchEdit(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto mode = value.property(QStringLiteral("mode"));
    const auto step = value.property(QStringLiteral("displayedStep"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("edit-cursor-chord-pitch") || !mode.isString() || !step.isNumber()) return {};
    const auto n = step.toNumber();
    if (!std::isfinite(n) || std::floor(n) != n || n < -127 || n > 127) return {};
    using Edit = RhythmicInputScope::CursorChordPitchEdit;
    const auto id = mode.toString();
    if (id == QStringLiteral("add")) return ScopedCursorChordPitchEdit{token.toString(), Edit::Add, static_cast<int>(n)};
    if (id == QStringLiteral("remove")) return ScopedCursorChordPitchEdit{token.toString(), Edit::Remove, static_cast<int>(n)};
    return {};
}

struct ScopedAccidentalChange {
    QString token;
    RhythmicInputScope::AccidentalRequest edit;
};

inline std::optional<ScopedAccidentalChange> parseScopedAccidentalChange(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto spelling = value.property(QStringLiteral("accidental"));
    const auto redundant = value.property(QStringLiteral("omitRedundantNatural"));
    const auto target = value.property(QStringLiteral("displayedStep"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || kind.toString() != QStringLiteral("set-accidental") || !spelling.isString()
        || (!redundant.isUndefined() && !redundant.isBool())) return {};
    using A = RhythmicInputScope::Accidental;
    const auto name = spelling.toString();
    A type;
    if (name == QStringLiteral("double-flat")) type = A::DoubleFlat;
    else if (name == QStringLiteral("flat")) type = A::Flat;
    else if (name == QStringLiteral("natural")) type = A::Natural;
    else if (name == QStringLiteral("sharp")) type = A::Sharp;
    else if (name == QStringLiteral("double-sharp")) type = A::DoubleSharp;
    else if (name == QStringLiteral("raise-half-step")) type = A::RaiseHalfStep;
    else if (name == QStringLiteral("lower-half-step")) type = A::LowerHalfStep;
    else return {};
    if (type != A::Natural && redundant.toBool()) return {};
    std::optional<int> step;
    if (!target.isUndefined()) {
        const auto n = target.isNumber() ? target.toNumber() : NAN;
        if (!std::isfinite(n) || std::floor(n) != n || n < -127 || n > 127) return {};
        step = static_cast<int>(n);
    }
    return ScopedAccidentalChange { token.toString(), { type, step, redundant.toBool() } };
}

struct ScopedEntryRetiming {
    QString token;
    int numerator;
    int denominator;
    int dots;
    bool consumesRests;
};

inline std::optional<ScopedEntryRetiming> parseScopedEntryRetiming(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto length = value.property(QStringLiteral("duration"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString()
        || (kind.toString() != QStringLiteral("shorten-entry")
            && kind.toString() != QStringLiteral("lengthen-entry-over-rests")) || !length.isObject() || length.isArray()
        || length.isError() || length.isCallable()) return {};
    const auto integer = [](const QJSValue& field, int from, int to) -> std::optional<int> {
        const double n = field.isNumber() ? field.toNumber() : NAN;
        return std::isfinite(n) && n >= from && n <= to && std::floor(n) == n
               ? std::optional<int>(static_cast<int>(n)) : std::nullopt;
    };
    const auto n = integer(length.property(QStringLiteral("numerator")), 1, 2);
    const auto d = integer(length.property(QStringLiteral("denominator")), 1, 128);
    const auto dots = integer(length.property(QStringLiteral("dots")), 0, 3);
    if (!n || !d || !dots || (*d & (*d - 1)) || (*n == 2 && *d != 1)) return {};
    return ScopedEntryRetiming { token.toString(), *n, *d, *dots, kind.toString() == QStringLiteral("lengthen-entry-over-rests") };
}

struct ScopedRhythmicRequest {
    QString token;
    RhythmicInputScope::Request entry;
};

inline std::optional<ScopedRhythmicRequest> parseScopedRhythmicRequest(const QJSValue& value)
{
    using Scope = RhythmicInputScope;
    const auto integer = [](const QJSValue& field, int minimum, int maximum) -> std::optional<int> {
        const double n = field.isNumber() ? field.toNumber() : NAN;
        return std::isfinite(n) && n >= minimum && n <= maximum && std::floor(n) == n
               ? std::optional<int>(static_cast<int>(n)) : std::nullopt;
    };
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto token = value.property(QStringLiteral("token"));
    const auto kind = value.property(QStringLiteral("kind"));
    const auto advance = value.property(QStringLiteral("advance"));
    if (!token.isString() || token.toString().size() != 36 || !kind.isString() || !advance.isString()) return {};
    Scope::EntryKind entryKind;
    const auto kindName = kind.toString();
    if (kindName == QStringLiteral("single-note")) entryKind = Scope::EntryKind::SingleNote;
    else if (kindName == QStringLiteral("chord")) entryKind = Scope::EntryKind::Chord;
    else if (kindName == QStringLiteral("rest")) entryKind = Scope::EntryKind::Rest;
    else return {};

    Scope::CursorMove cursor;
    const auto advanceName = advance.toString();
    if (advanceName == QStringLiteral("stay")) cursor = Scope::CursorMove::Stay;
    else if (advanceName == QStringLiteral("end")) cursor = Scope::CursorMove::ToEnd;
    else return {};

    const auto duration = value.property(QStringLiteral("duration"));
    const auto notes = value.property(QStringLiteral("notes"));
    if (!duration.isObject() || duration.isArray() || duration.isError() || !notes.isArray()) return {};
    const auto n = integer(duration.property(QStringLiteral("numerator")), 1, 2);
    const auto d = integer(duration.property(QStringLiteral("denominator")), 1, 128);
    const auto dots = integer(duration.property(QStringLiteral("dots")), 0, 3);
    const auto count = integer(notes.property(QStringLiteral("length")), 0, 128);
    if (!n || !d || !dots || !count) return {};
    std::vector<mu::engraving::leasedinput::Pitch> pitches;
    for (int i = 0; i < *count; ++i) {
        const auto note = notes.property(static_cast<quint32>(i));
        if (!note.isObject() || note.isArray() || note.isError()) return {};
        const auto rawPitch = note.property(QStringLiteral("pitch"));
        const auto rawStep = note.property(QStringLiteral("displayedStep"));
        const auto velocity = integer(note.property(QStringLiteral("velocity")), 0, 127);
        if (!velocity || rawPitch.isUndefined() == rawStep.isUndefined()) return {};
        if (rawStep.isUndefined()) {
            const auto pitch = integer(rawPitch, 0, 127);
            if (!pitch) return {};
            pitches.push_back({ *pitch, *velocity });
        } else {
            const auto step = integer(rawStep, -128, 128);
            if (!step) return {};
            pitches.push_back({ -1, *velocity, *step });
        }
    }
    std::optional<mu::engraving::Fraction> startTuplet;
    bool fillTupletRest = false;
    const auto tuplet = value.property(QStringLiteral("tuplet"));
    if (!tuplet.isUndefined()) {
        if (!tuplet.isObject() || tuplet.isArray() || tuplet.isError()) return {};
        const auto mode = tuplet.property(QStringLiteral("mode")).toString();
        if (mode == QStringLiteral("start")) {
            const auto numerator = integer(tuplet.property(QStringLiteral("numerator")), 2, 16);
            const auto denominator = integer(tuplet.property(QStringLiteral("denominator")), 1, 16);
            if (!numerator || !denominator || *numerator == *denominator) return {};
            startTuplet = mu::engraving::Fraction(*numerator, *denominator);
        } else if (mode == QStringLiteral("fill")) {
            if (!tuplet.property(QStringLiteral("numerator")).isUndefined()
                || !tuplet.property(QStringLiteral("denominator")).isUndefined()) return {};
            fillTupletRest = true;
        } else return {};
    }
    return ScopedRhythmicRequest { token.toString(), { entryKind, *n, *d, *dots, std::move(pitches), cursor, startTuplet, fillTupletRest } };
}

struct ScopedRhythmicInsertOffer {
    ScopedRhythmicRequest request;
    QString file;
    QString title;
};

inline std::optional<ScopedRhythmicInsertOffer> parseScopedRhythmicInsertOffer(const QJSValue& value)
{
    if (!value.isObject() || value.isArray() || value.isError() || value.isCallable()) return {};
    const auto kind = value.property(QStringLiteral("kind"));
    if (!kind.isString() || kind.toString() != QStringLiteral("offer-rhythmic-insertion")) return {};
    const auto file = value.property(QStringLiteral("file"));
    const auto title = value.property(QStringLiteral("title"));
    auto request = parseScopedRhythmicRequest(value.property(QStringLiteral("entry")));
    if (!file.isString() || file.toString().isEmpty() || file.toString().size() > 80 || !title.isString()
        || title.toString().trimmed().isEmpty() || title.toString().size() > 160 || !request
        || request->entry.numerator != 1 || request->entry.denominator > 64 || request->entry.dots > 1
        || (request->entry.denominator & (request->entry.denominator - 1))
        || request->entry.cursorMove != RhythmicInputScope::CursorMove::ToEnd
        || request->entry.startTuplet || request->entry.fillTupletRest) return {};
    const auto count = request->entry.notes.size();
    using Kind = RhythmicInputScope::EntryKind;
    if ((request->entry.kind == Kind::SingleNote && count != 1) || (request->entry.kind == Kind::Rest && count != 0)
        || (request->entry.kind == Kind::Chord && count < 2)) return {};
    return ScopedRhythmicInsertOffer { std::move(*request), file.toString(), title.toString() };
}
}

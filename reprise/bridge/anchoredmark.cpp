// SPDX-License-Identifier: GPL-3.0-only
#include "anchoredmark.h"
#include "typedtempo.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <unordered_set>

#include <QPointF>

#include "engraving/dom/articulation.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chordline.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/types/constants.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fermata.h"
#include "engraving/dom/note.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/playtechannotation.h"
#include "engraving/dom/score.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/systemtext.h"
#include "engraving/style/style.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "translation.h"
#include "engraving/types/symnames.h"
#include "engraving/types/typesconv.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace reprise {
namespace {
bool isPlainIdentifier(const QString& text)
{
    return !text.isEmpty() && text.size() <= 96
           && std::all_of(text.cbegin(), text.cend(), [](QChar c) {
        const auto n = c.unicode();
        return (n >= 'a' && n <= 'z') || (n >= 'A' && n <= 'Z') || (n >= '0' && n <= '9');
    });
}

bool isPlainCaption(const QString& text)
{
    return !text.isEmpty() && text.size() <= 80 && text == text.trimmed()
           && std::all_of(text.cbegin(), text.cend(), [](QChar c) {
        return c.isPrint() && c != QLatin1Char('<') && c != QLatin1Char('>') && c != QLatin1Char('&');
    });
}

std::unique_ptr<EngravingItem> makeMark(Score& score, const AnchoredMark& mark)
{
    using Kind = AnchoredMark::Kind;
    switch (mark.kind()) {
    case Kind::Articulation: {
        auto element = std::unique_ptr<Articulation>(Factory::createArticulation(score.dummy()));
        element->setSymId(mark.symbol());
        return element;
    }
    case Kind::ArticulationText: {
        auto element = std::unique_ptr<Articulation>(Factory::createArticulation(score.dummy()));
        element->setTextType(mark.articulationText());
        return element;
    }
    case Kind::Ornament: {
        auto element = std::unique_ptr<Ornament>(Factory::createOrnament(score.dummy()));
        element->setSymId(mark.symbol());
        return element;
    }
    case Kind::Fermata: {
        auto element = std::unique_ptr<Fermata>(Factory::createFermata(score.dummy()));
        element->setSymIdAndTimeStretch(mark.symbol());
        return element;
    }
    case Kind::Dynamic: {
        auto element = std::unique_ptr<Dynamic>(Factory::createDynamic(score.dummy()));
        element->setDynamicType(mark.dynamic());
        element->setXmlText(Dynamic::dynamicText(mark.dynamic()));
        return element;
    }
    case Kind::ExpressionText: {
        auto element = std::unique_ptr<Expression>(Factory::createExpression(score.dummy()));
        element->setXmlText(muse::String::fromQString(mark.text()));
        return element;
    }
    case Kind::Fingering: {
        auto element = std::unique_ptr<Fingering>(Factory::createFingering(score.dummy(), mark.fingeringStyle()));
        element->setXmlText(muse::String::fromQString(mark.text()));
        return element;
    }
    case Kind::Arpeggio: {
        auto element = std::unique_ptr<Arpeggio>(Factory::createArpeggio(score.dummy()));
        element->setArpeggioType(mark.text() == QStringLiteral("up") ? ArpeggioType::UP
                                 : mark.text() == QStringLiteral("down") ? ArpeggioType::DOWN
                                 : mark.text() == QStringLiteral("upStraight") ? ArpeggioType::UP_STRAIGHT
                                 : mark.text() == QStringLiteral("downStraight") ? ArpeggioType::DOWN_STRAIGHT : ArpeggioType::NORMAL);
        return element;
    }
    case Kind::ChordLine: {
        auto element = std::unique_ptr<ChordLine>(Factory::createChordLine(score.dummy()));
        element->setChordLineType(mark.text() == QStringLiteral("fall") ? ChordLineType::FALL
                                  : mark.text() == QStringLiteral("doit") ? ChordLineType::DOIT
                                  : mark.text() == QStringLiteral("plop") ? ChordLineType::PLOP : ChordLineType::SCOOP);
        element->setStraight(mark.chordLineForm() != AnchoredMark::ChordLineForm::Curved);
        element->setWavy(mark.chordLineForm() == AnchoredMark::ChordLineForm::Wavy);
        return element;
    }
    case Kind::Tremolo: {
        auto element = std::unique_ptr<TremoloSingleChord>(Factory::createTremoloSingleChord(score.dummy()));
        element->setTremoloType(mark.tremolo());
        return element;
    }
    case Kind::PlayingTechnique: {
        auto element = std::unique_ptr<PlayTechAnnotation>(
            Factory::createPlayTechAnnotation(score.dummy(), mark.technique(), TextStyleType::STAFF));
        element->setXmlText(muse::String::fromQString(mark.text()));
        return element;
    }
    case Kind::Swing: {
        auto element = std::unique_ptr<SystemText>(Factory::createSystemText(score.dummy(), TextStyleType::TEMPO));
        element->setXmlText(muse::String::fromQString(mark.text()));
        element->setSwing(true);
        using Subdivision = AnchoredMark::SwingSubdivision;
        switch (mark.swingSubdivision()) {
        case Subdivision::Straight:
            element->setSwingParameters(0, score.style().styleI(Sid::swingRatio));
            break;
        case Subdivision::Eighth:
            // Match the native Swing palette element's default eighth-note feel.
            element->setSwingParameters(Constants::DIVISION / 2, 60);
            break;
        case Subdivision::Sixteenth:
            element->setSwingParameters(Constants::DIVISION / 4, 60);
            break;
        }
        return element;
    }
    case Kind::QuarterTempo: {
        auto element = std::unique_ptr<TempoText>(Factory::createTempoText(score.dummy()));
        const auto text = QStringLiteral("<sym>metNoteQuarterUp</sym> = %1").arg(mark.quarterBpm());
        element->setXmlText(muse::String::fromQString(text));
        element->setTempo(BeatsPerSecond(mark.quarterBpm() / 60.0));
        return element;
    }
    }
    return {};
}
}

std::optional<AnchoredMark> AnchoredMark::parse(const QString& kind, const QString& code)
{
    AnchoredMark mark;
    if (kind == QStringLiteral("expressionText")) {
        if (!isPlainCaption(code)) {
            return {};
        }
        mark.m_kind = Kind::ExpressionText;
        mark.m_text = code;
        return mark;
    }
    if (kind == QStringLiteral("playingTechnique") || kind == QStringLiteral("swing")) {
        // The script ABI carries one code string: a typed ID followed by a
        // literal caption. It is not a command, expression, or score XML.
        const auto split = code.indexOf(QLatin1Char('|'));
        if (split <= 0 || split > 32 || code.indexOf(QLatin1Char('|'), split + 1) >= 0) return {};
        const auto id = code.left(split);
        const auto caption = code.mid(split + 1);
        if (!isPlainCaption(caption)) return {};
        if (kind == QStringLiteral("playingTechnique")) {
            const auto identifier = id.toStdString();
            // The symbols for handbells carry separate palette semantics; do
            // not expose them as ordinary playing-technique annotations.
            for (int i = int(PlayingTechniqueType::Natural); i <= int(PlayingTechniqueType::JazzTone); ++i) {
                const auto type = static_cast<PlayingTechniqueType>(i);
                if (TConv::toXml(type).ascii() == identifier) {
                    mark.m_kind = Kind::PlayingTechnique;
                    mark.m_technique = type;
                    mark.m_text = caption;
                    return mark;
                }
            }
            return {};
        }
        if (id == QStringLiteral("straight")) mark.m_swingSubdivision = SwingSubdivision::Straight;
        else if (id == QStringLiteral("eighth")) mark.m_swingSubdivision = SwingSubdivision::Eighth;
        else if (id == QStringLiteral("sixteenth")) mark.m_swingSubdivision = SwingSubdivision::Sixteenth;
        else return {};
        mark.m_kind = Kind::Swing;
        mark.m_text = caption;
        return mark;
    }
    if (kind == QStringLiteral("quarterTempo")) {
        if (code.isEmpty() || code.size() > 3 || std::any_of(code.cbegin(), code.cend(), [](QChar c) {
            return c < QLatin1Char('0') || c > QLatin1Char('9');
        })) {
            return {};
        }
        bool ok = false;
        const int bpm = code.toInt(&ok);
        if (!ok || bpm / 60.0 < Constants::MIN_TEMPO.val || bpm / 60.0 > Constants::MAX_TEMPO.val) {
            return {};
        }
        mark.m_kind = Kind::QuarterTempo;
        mark.m_quarterBpm = bpm;
        return mark;
    }
    if (!isPlainIdentifier(code)) {
        return {};
    }
    if (kind == QStringLiteral("fingering")) {
        if (code.size() != 1 || code[0] < QLatin1Char('1') || code[0] > QLatin1Char('5')) return {};
        mark.m_kind = Kind::Fingering;
        mark.m_text = code;
        return mark;
    }
    if (kind == QStringLiteral("guitarRightFingering")
        || kind == QStringLiteral("guitarLeftFingering") || kind == QStringLiteral("stringNumber")) {
        const bool right = kind == QStringLiteral("guitarRightFingering");
        const bool left = kind == QStringLiteral("guitarLeftFingering");
        const auto alphabet = right ? QStringLiteral("pimac") : left ? QStringLiteral("012345T") : QStringLiteral("0123456789");
        if (code.size() != 1 || !alphabet.contains(code)) return {};
        mark.m_kind = Kind::Fingering;
        mark.m_fingeringStyle = right ? TextStyleType::RH_GUITAR_FINGERING
                                : left ? TextStyleType::LH_GUITAR_FINGERING : TextStyleType::STRING_NUMBER;
        mark.m_text = code;
        return mark;
    }
    if (kind == QStringLiteral("tremolo")) {
        if (code == QStringLiteral("8")) mark.m_tremolo = TremoloType::R8;
        else if (code == QStringLiteral("16")) mark.m_tremolo = TremoloType::R16;
        else if (code == QStringLiteral("32")) mark.m_tremolo = TremoloType::R32;
        else if (code == QStringLiteral("64")) mark.m_tremolo = TremoloType::R64;
        else if (code == QStringLiteral("128")) mark.m_tremolo = TremoloType::R128;
        else if (code == QStringLiteral("256")) mark.m_tremolo = TremoloType::R256;
        else if (code == QStringLiteral("buzzRoll")) mark.m_tremolo = TremoloType::BUZZ_ROLL;
        else return {};
        mark.m_kind = Kind::Tremolo;
        return mark;
    }
    if (kind == QStringLiteral("arpeggio")) {
        if (code != QStringLiteral("normal") && code != QStringLiteral("up") && code != QStringLiteral("down")
            && code != QStringLiteral("upStraight") && code != QStringLiteral("downStraight")) return {};
        mark.m_kind = Kind::Arpeggio;
        mark.m_text = code;
        return mark;
    }
    if (kind == QStringLiteral("chordLine")) {
        auto base = code;
        if (base.endsWith(QLatin1String("Straight"))) {
            mark.m_chordLineForm = ChordLineForm::Straight;
            base.chop(8);
        } else if (base.endsWith(QLatin1String("Wavy"))) {
            mark.m_chordLineForm = ChordLineForm::Wavy;
            base.chop(4);
        }
        if (base != QStringLiteral("fall") && base != QStringLiteral("doit")
            && base != QStringLiteral("plop") && base != QStringLiteral("scoop")) return {};
        mark.m_kind = Kind::ChordLine;
        mark.m_text = base;
        return mark;
    }
    if (kind == QStringLiteral("dynamic")) {
        mark.m_kind = Kind::Dynamic;
        const auto identifier = code.toStdString();
        // Compare framework identifiers without parsing score XML or asserting
        // in TConv::fromXml on an unknown extension value.
        for (int i = int(DynamicType::OTHER) + 1; i < int(DynamicType::LAST); ++i) {
            const auto value = static_cast<DynamicType>(i);
            if (TConv::toXml(value).ascii() == identifier) {
                mark.m_dynamic = value;
                return mark;
            }
        }
        return {};
    }
    if (kind == QStringLiteral("articulationText")) {
        mark.m_kind = Kind::ArticulationText;
        if (code == QLatin1String("TD")) mark.m_articulationText = ArticulationTextType::TD;
        else if (code == QLatin1String("BD")) mark.m_articulationText = ArticulationTextType::BD;
        else if (code == QLatin1String("RT")) mark.m_articulationText = ArticulationTextType::RT;
        else if (code == QLatin1String("PL")) mark.m_articulationText = ArticulationTextType::PL;
        else if (code == QLatin1String("SB")) mark.m_articulationText = ArticulationTextType::SB;
        else if (code == QLatin1String("VIB")) mark.m_articulationText = ArticulationTextType::VIB;
        else return {};
        return mark;
    }
    if (kind == QStringLiteral("articulation") && code.startsWith(QLatin1String("handbells"))) {
        mark.m_symbol = SymNames::symIdByName(muse::String::fromQString(code));
        switch (mark.m_symbol) {
        case SymId::handbellsMartellato:
        case SymId::handbellsMartellatoLift:
        case SymId::handbellsMalletBellSuspended:
        case SymId::handbellsMalletBellOnTable:
        case SymId::handbellsMalletLft:
        case SymId::handbellsPluckLift:
        case SymId::handbellsGyro:
        case SymId::handbellsHandMartellato:
        case SymId::handbellsMutedMartellato:
            mark.m_kind = Kind::Articulation;
            return mark;
        default: return {};
        }
    }
    if (kind == QStringLiteral("articulation")
        && (code.startsWith(QLatin1String("artic")) || code == QStringLiteral("stringsHarmonic"))) {
        mark.m_kind = Kind::Articulation;
    } else if (kind == QStringLiteral("ornament") && code.startsWith(QLatin1String("ornament"))) {
        mark.m_kind = Kind::Ornament;
    } else if (kind == QStringLiteral("fermata") && code.startsWith(QLatin1String("fermata"))) {
        mark.m_kind = Kind::Fermata;
    } else {
        return {};
    }
    mark.m_symbol = SymNames::symIdByName(muse::String::fromQString(code));
    return mark.m_symbol == SymId::noSym ? std::nullopt : std::optional<AnchoredMark>(mark);
}

namespace {
void selectInsertedMarks(const INotationInteractionPtr& interaction, const std::vector<EngravingItem*>& marks)
{
    if (interaction && !marks.empty()) {
        interaction->select(marks, SelectType::REPLACE, marks.front()->staffIdx());
    }
}

std::vector<EngravingItem*> marksAtTargets(const std::vector<ChordRest*>& anchors, ElementType type)
{
    std::vector<EngravingItem*> marks;
    std::unordered_set<EngravingItem*> seen;
    const auto collect = [&](const auto& items) {
        for (auto* item : items) {
            if (item && item->type() == type && seen.insert(item).second) marks.push_back(item);
        }
    };
    std::unordered_set<const Segment*> visitedSegments;
    for (auto* anchor : anchors) {
        if (anchor->isChord()) {
            auto* chord = toChord(anchor);
            collect(chord->articulations());
            // Fixed chord slots and note attachments are not segment annotations.
            if (type == ElementType::ARPEGGIO) collect(std::array<EngravingItem*, 1>{chord->arpeggio()});
            if (type == ElementType::TREMOLO_SINGLECHORD) collect(std::array<EngravingItem*, 1>{chord->tremoloSingleChord()});
            if (type == ElementType::FINGERING) for (auto* note : chord->notes()) collect(note->el());
        }
        if (type == ElementType::CHORDLINE || type == ElementType::FERMATA) collect(anchor->el());
        const auto* segment = anchor->segment();
        if (segment && visitedSegments.insert(segment).second) collect(segment->annotations());
    }
    return marks;
}

// Native note drops can hit the same Chord repeatedly for a discrete
// selection of several noteheads. A same-type tremolo drop toggles the
// existing tremolo off, so apply chord-slot marks exactly once per chord.
bool applyChordSlotMarks(const INotationPtr& notation, Score& score, const EngravingItem& mark,
                         const std::vector<ChordRest*>& anchors)
{
    struct Pending { Chord* chord; std::unique_ptr<EngravingItem> item; };
    std::vector<Pending> pending;
    const auto slot = [&](Chord* chord) -> EngravingItem* {
        if (mark.isArpeggio()) return chord->arpeggio();
        return chord->tremoloSingleChord();
    };
    for (auto* anchor : anchors) {
        if (!anchor->isChord()) continue;
        auto* chord = toChord(anchor);
        // Existing two-chord tremolos are a different notation operation.
        if (mark.type() == ElementType::TREMOLO_SINGLECHORD && chord->tremoloTwoChord()) continue;
        if (const auto* present = slot(chord)) {
            const bool same = mark.isArpeggio()
                              ? toArpeggio(present)->arpeggioType() == toArpeggio(&mark)->arpeggioType()
                              : present->subtype() == mark.subtype();
            if (same) continue;
        }
        auto item = std::unique_ptr<EngravingItem>(mark.clone());
        EditData drop;
        drop.dropElement = item.get();
        drop.track = chord->track();
        auto* note = chord->upNote();
        if (note && note->acceptDrop(drop)) pending.push_back({chord, std::move(item)});
    }
    if (pending.empty()) return true;
    const auto undo = notation->undoStack();
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Add chord marks"));
    auto* tx = score.transactionManager()->currentTransaction();
    if (!tx) {
        undo->rollbackChanges();
        return false;
    }
    std::vector<EngravingItem*> inserted;
    inserted.reserve(pending.size());
    for (auto& write : pending) {
        EditData drop;
        auto* item = write.item.release();
        item->styleChanged();
        drop.dropElement = item;
        drop.track = write.chord->track();
        write.chord->drop(*tx, drop);
        // Chord::drop can return null even when it adds a single tremolo.
        if (slot(write.chord) != item) {
            undo->rollbackChanges();
            return false;
        }
        inserted.push_back(item);
    }
    undo->commitChanges();
    selectInsertedMarks(notation->interaction(), inserted);
    return true;
}

bool applyGroupPaletteMark(const INotationPtr& notation, EngravingItem* mark)
{
    const auto interaction = notation->interaction();
    const auto selection = interaction ? interaction->selection() : nullptr;
    const auto undo = notation->undoStack();
    auto* score = notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!score || score->readOnly() || !selection || !undo || undo->isLocked() || score->undoStack()->hasActiveTransaction()) return false;
    std::vector<ChordRest*> anchors;
    std::unordered_set<ChordRest*> seen;
    for (auto* item : selection->elements()) {
        if (!item) continue;
        auto* anchor = item->isNote() ? static_cast<ChordRest*>(toNote(item)->chord())
                       : item->isChordRest() ? toChordRest(item) : nullptr;
        if (anchor && anchor->score() == score && seen.insert(anchor).second) anchors.push_back(anchor);
    }
    if (mark->isArpeggio() || mark->type() == ElementType::TREMOLO_SINGLECHORD) return applyChordSlotMarks(notation, *score, *mark, anchors);
    const auto previous = marksAtTargets(anchors, mark->type());
    const std::unordered_set<EngravingItem*> existing(previous.begin(), previous.end());
    const auto revision = undo->currentStateIndex();
    if (!interaction->applyPaletteElement(mark) || undo->currentStateIndex() == revision) return false;
    auto inserted = marksAtTargets(anchors, mark->type());
    std::erase_if(inserted, [&](auto* item) { return existing.contains(item); });
    selectInsertedMarks(interaction, inserted);
    return true;
}

template <class MakeItem>
bool applyFinalizedAnnotationBatch(const INotationPtr& notation, std::vector<ChordRest*> anchors, bool global, const MakeItem& make)
{
    if (!notation || anchors.empty()) return false;
    auto* score = notation->elements()->msScore();
    const auto undo = notation->undoStack();
    if (!score || !undo || undo->isLocked() || score->readOnly() || score->undoStack()->hasActiveTransaction()) return false;
    if (global) anchors.resize(1);
    struct Pending { ChordRest* anchor; std::unique_ptr<EngravingItem> item; };
    std::vector<Pending> pending;
    for (auto* anchor : anchors) {
        if (!anchor || !anchor->segment() || anchor->score() != score) return false;
        auto item = make(*score);
        if (!item) return false;
        if (item->isDynamic()) {
            item->styleChanged();
            item->setInitialTrackAndVoiceAssignment(anchor->track(), false);
        }
        bool duplicate = false;
        for (auto* present : anchor->segment()->annotations()) {
            if (present->type() != item->type() || (!global && present->staffIdx() != anchor->staffIdx())) continue;
            const auto* oldText = static_cast<const TextBase*>(present);
            const auto* newText = static_cast<const TextBase*>(item.get());
            if (oldText->xmlText() == newText->xmlText()) {
                duplicate = true;
                break;
            }
            if (item->isTempoText()) return false;
        }
        if (duplicate) continue;
        EditData drop;
        drop.dropElement = item.get();
        drop.track = anchor->track();
        drop.pos = anchor->pageBoundingRect().topLeft();
        if (!anchor->ChordRest::acceptDrop(drop)) return false;
        pending.push_back({anchor, std::move(item)});
    }
    if (pending.empty()) return true; // Already applied, do not increment Undo.
    const auto revision = undo->currentStateIndex();
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Add annotations"));
    auto* tx = score->transactionManager()->currentTransaction();
    if (!tx) {
        undo->rollbackChanges();
        return false;
    }
    std::vector<EngravingItem*> inserted;
    inserted.reserve(pending.size());
    for (auto& write : pending) {
        EditData drop;
        drop.dropElement = write.item.release();
        drop.track = write.anchor->track();
        drop.pos = write.anchor->pageBoundingRect().topLeft();
        auto* mark = write.anchor->ChordRest::drop(*tx, drop);
        if (!mark) {
            undo->rollbackChanges();
            return false;
        }
        inserted.push_back(mark);
    }
    undo->commitChanges();
    if (undo->currentStateIndex() == revision) return false;
    selectInsertedMarks(notation->interaction(), inserted);
    return true;
}

template <class MakeItem>
bool applySelectedPaletteMark(const INotationPtr& notation, bool acceptsRest, const MakeItem& make,
                              bool finalizedAnnotation = false)
{
    if (!notation) {
        return false;
    }
    const auto interaction = notation->interaction();
    const auto selection = interaction ? interaction->selection() : nullptr;
    auto* score = notation->elements()->msScore();
    auto* target = selection && !selection->isRange() ? selection->element() : nullptr;
    const auto undo = notation->undoStack();
    if (!score || score->readOnly() || !target || target->score() != score || !undo || undo->isLocked()
        || score->undoStack()->hasActiveTransaction() || interaction->isTextEditingStarted()
        || interaction->isEditingElement() || interaction->isGripEditStarted() || interaction->isDragStarted()
        || (!target->isNote() && !(target->isRest() && !target->isMMRest() && acceptsRest))) {
        return false;
    }
    auto element = make(*score);
    if (!element) {
        return false;
    }
    const auto revision = undo->currentStateIndex();
    if (!finalizedAnnotation) {
        return interaction->applyPaletteElement(element.get()) && undo->currentStateIndex() != revision;
    }

    // The chosen annotation is already final. Use the native chord/rest drop
    // without selecting the new mark or starting its popup or text editor.
    auto* anchor = target->isNote() ? static_cast<ChordRest*>(toNote(target)->chord()) : toRest(target);
    if (!anchor || !anchor->segment()) {
        return false;
    }
    if (element->isDynamic()) {
        // Match native palette application, including MuseScore's configured
        // dynamic voice scope, before the drop records the element for undo.
        element->styleChanged();
        element->setInitialTrackAndVoiceAssignment(anchor->track(), false);
    }
    EditData drop;
    drop.dropElement = element.get();
    drop.track = anchor->track();
    drop.pos = anchor->pageBoundingRect().topLeft();
    if (!anchor->ChordRest::acceptDrop(drop)) {
        return false;
    }
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Add annotation"));
    auto* tx = score->transactionManager()->currentTransaction();
    if (!tx) {
        undo->rollbackChanges();
        return false;
    }
    // ChordRest::drop takes ownership of all supported finalized annotations.
    drop.dropElement = element.release();
    if (!anchor->ChordRest::drop(*tx, drop)) {
        undo->rollbackChanges();
        return false;
    }
    undo->commitChanges();
    return undo->currentStateIndex() != revision;
}

}

bool applySelectedAnchoredMark(const INotationPtr& notation, const AnchoredMark& mark, bool allowRange, const std::vector<ChordRest*>& anchors)
{
    if (!anchors.empty()) {
        const auto kind = mark.kind();
        if (!mark.acceptsRest() || kind == AnchoredMark::Kind::Fermata) return false;
        const bool global = kind == AnchoredMark::Kind::QuarterTempo || kind == AnchoredMark::Kind::Swing;
        return applyFinalizedAnnotationBatch(notation, anchors, global, [&mark](Score& score) { return makeMark(score, mark); });
    }
    if (allowRange) {
        const auto interaction = notation ? notation->interaction() : nullptr;
        const auto selection = interaction ? interaction->selection() : nullptr;
        auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
        const auto undo = notation ? notation->undoStack() : nullptr;
        if (!mark.supportsRange() || !selection || (!selection->isRange() && selection->elements().size() < 2) || !score || score->readOnly()
            || !undo || undo->isLocked() || score->undoStack()->hasActiveTransaction()) return false;
        const auto element = makeMark(*score, mark);
        return element && applyGroupPaletteMark(notation, element.get());
    }
    return applySelectedPaletteMark(notation, mark.acceptsRest(), [&mark](Score& score) { return makeMark(score, mark); },
                                    mark.selectionOnly() || mark.kind() == AnchoredMark::Kind::Dynamic || mark.kind() == AnchoredMark::Kind::Fermata);
}

bool applyMarqueeAnchoredMark(const INotationPtr& notation, const AnchoredMark& mark, bool oncePerStaff)
{
    const auto interaction = notation ? notation->interaction() : nullptr;
    const auto selection = interaction ? interaction->selection() : nullptr;
    auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!score || !selection || selection->isRange() || selection->elements().empty() || selection->elements().size() > 512) return false;
    std::vector<EngravingItem*> targets;
    std::vector<ChordRest*> anchors;
    auto candidate = makeMark(*score, mark);
    if (!candidate) return false;
    for (auto* item : selection->elements()) {
        if (!item || item->score() != score) return false;
        ChordRest* entry = item->isNote() ? static_cast<ChordRest*>(toNote(item)->chord())
                           : item->isRest() && !item->isMMRest() ? toRest(item) : nullptr;
        if (!entry || !entry->segment()) return false;
        if (item->isRest() && !mark.acceptsRest()) continue;
        if (std::find(anchors.begin(), anchors.end(), entry) != anchors.end()) continue;
        if (!oncePerStaff && candidate->isArticulation() && entry->isChord()
            && toChord(entry)->hasArticulation(toArticulation(candidate.get()))) continue;
        anchors.push_back(entry);
        targets.push_back(item);
    }
    if (targets.empty()) return true; // Idempotent, including previously applied articulations.
    if (oncePerStaff) {
        std::sort(anchors.begin(), anchors.end(), [](const auto* a, const auto* b) {
            return a->tick() == b->tick() ? a->track() < b->track() : a->tick() < b->tick();
        });
        std::vector<staff_idx_t> seen;
        std::erase_if(anchors, [&](const auto* entry) {
            if (std::find(seen.begin(), seen.end(), entry->staffIdx()) != seen.end()) return true;
            seen.push_back(entry->staffIdx());
            return false;
        });
        return applySelectedAnchoredMark(notation, mark, false, anchors);
    }
    if (!mark.supportsRange() && targets.size() != 1) return false;
    if (!interaction->select(targets, SelectType::REPLACE, targets.front()->staffIdx()).success()) return false;
    return mark.supportsRange() ? applyGroupPaletteMark(notation, candidate.get())
                                : applySelectedAnchoredMark(notation, mark);
}

bool applySelectedTempoMark(const INotationPtr& notation, const tempo::Recipe& recipe, const std::vector<ChordRest*>& anchors)
{
    const auto make = [&recipe](Score& score) {
        auto element = std::unique_ptr<TempoText>(Factory::createTempoText(score.dummy()));
        element->setFollowText(recipe.followText);
        element->setXmlText(recipe.printed);
        element->setTempoTextType(recipe.type);
        if (recipe.type != TempoTextType::NORMAL) {
            return element;
        }
        if (recipe.relative) {
            element->setRelative(recipe.playback);
        } else {
            element->setTempo(BeatsPerSecond(recipe.playback));
        }
        return element;
    };
    return anchors.empty() ? applySelectedPaletteMark(notation, true, make, true)
                           : applyFinalizedAnnotationBatch(notation, anchors, true, make);
}

bool applyAnchoredMark(IControlledView& view, const INotationPtr& notation,
                       const QPointF& point, double radiusPx, const AnchoredMark& mark)
{
    if (mark.selectionOnly()
        || !notation || notation->interaction() != view.notationInteraction()
        || !std::isfinite(point.x()) || !std::isfinite(point.y())
        || !std::isfinite(radiusPx) || radiusPx <= 0.0 || radiusPx > 64.0) {
        return false;
    }

    auto* score = notation->elements()->msScore();
    const auto interaction = notation->interaction();
    const auto undo = notation->undoStack();
    const double scale = view.currentScaling();
    if (!score || score->readOnly() || !interaction || !undo || undo->isLocked()
        || score->undoStack()->hasActiveTransaction() || !std::isfinite(scale) || scale <= 0.0
        || interaction->isTextEditingStarted() || interaction->isEditingElement()
        || interaction->isGripEditStarted() || interaction->isDragStarted()) {
        return false;
    }

    const auto position = view.toLogical(point);
    const double hitWidth = radiusPx / scale;
    if (!std::isfinite(hitWidth) || !std::isfinite(position.x()) || !std::isfinite(position.y())) {
        return false;
    }
    auto* destination = interaction->hitElement(position, static_cast<float>(std::min(hitWidth, 256.0)));
    if (mark.acceptsRest() && (!destination || destination->isMeasure())) {
        staff_idx_t staff = muse::nidx;
        Segment* segment = nullptr;
        if (score->pos2measure(position, &staff, nullptr, &segment, nullptr) && segment && staff < score->nstaves()) {
            for (track_idx_t track = staff * VOICES; track < (staff + 1) * VOICES; ++track) {
                if (auto* entry = segment->element(track); entry && entry->isChordRest()) {
                    destination = entry;
                    break;
                }
            }
        }
    }
    if (destination && destination->isChord()) {
        destination = toChord(destination)->upNote();
    }
    if (!destination || destination->score() != score
        || (!destination->isNote() && !(mark.acceptsRest() && destination->isRest()))) {
        return false;
    }

    auto element = makeMark(*score, mark);
    if (!element) {
        return false;
    }
    const auto revision = undo->currentStateIndex();
    interaction->select({ destination }, SelectType::REPLACE, destination->staffIdx());
    return interaction->applyPaletteElement(element.get()) && undo->currentStateIndex() != revision;
}
}

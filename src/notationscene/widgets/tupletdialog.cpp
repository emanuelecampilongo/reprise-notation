/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "tupletdialog.h"

#include <QPushButton>

#include "notation/inotation.h"
#include "notation/inotationstyle.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationundostack.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "notationcommands.h"

#include "ui/view/widgetstatestore.h"

using namespace mu::notation;
using namespace mu::engraving;
using namespace muse::ui;
using namespace muse;
using namespace muse::rcommand;

//---------------------------------------------------------
//   TupletDialog
//---------------------------------------------------------

TupletDialog::TupletDialog(QWidget* parent)
    : muse::ui::WidgetDialog(parent)
{
    setObjectName("TupletDialog");
    setupUi(this);
    setWindowFlags(this->windowFlags() & ~Qt::WindowContextHelpButtonHint);
}

void TupletDialog::componentComplete()
{
    connect(buttonBox, &QDialogButtonBox::clicked, this, &TupletDialog::bboxClicked);

    defaultToStyleSettings();

    const TupletSelectedDuration selectedDurationAsPreference = configuration()->tupletCommandsSelectedDurationAs();
    subdivision->setChecked(selectedDurationAsPreference == TupletSelectedDuration::SUBDIVISION);
    tupletLength->setChecked(selectedDurationAsPreference == TupletSelectedDuration::TUPLET_LENGTH);

    if (m_fitSelectedEntry) {
        // This mode edits an explicit selected entry, not the live input caret.
        if (const auto* entry = singleSelectedEntry()) {
            m_targetNotation = notation();
            m_targetId = entry->eid();
            // Newly entered notes and rests may not have an ID until they are saved.
            if (!m_targetId.isValid()) {
                m_targetId = entry->assignNewEID();
            }
            m_targetTick = entry->tick();
            m_targetLength = entry->ticks();
            m_targetTrack = entry->track();
        }
        subdivision->setEnabled(false);
        tupletLength->setChecked(true);
        connect(actualNotes, &QSpinBox::valueChanged, this, &TupletDialog::updateEntryEligibility);
        connect(normalNotes, &QSpinBox::valueChanged, this, &TupletDialog::updateEntryEligibility);
        updateEntryEligibility();
    }

    numberGroupBox->setAccessibleName(formatGroupBox->title() + " " + numberGroupBox->title());
    bracketGroupBox->setAccessibleName(formatGroupBox->title() + " " + bracketGroupBox->title());
    subdivision->setAccessibleName(useSelectedDurationAsLabel->text() + " " + subdivision->text());
    tupletLength->setAccessibleName(useSelectedDurationAsLabel->text() + " " + tupletLength->text());

    //! NOTE: It is necessary for the correct start of navigation in the dialog
    setFocus();
}

//---------------------------------------------------------
//   defaultToStyleSettings
//---------------------------------------------------------

void TupletDialog::defaultToStyleSettings()
{
    mu::engraving::TupletNumberType nt = mu::engraving::TupletNumberType(style()->styleValue(mu::engraving::Sid::tupletNumberType).toInt());
    number->setChecked(nt == mu::engraving::TupletNumberType::SHOW_NUMBER);
    relation->setChecked(nt == mu::engraving::TupletNumberType::SHOW_RELATION);
    noNumber->setChecked(nt == mu::engraving::TupletNumberType::NO_TEXT);

    mu::engraving::TupletBracketType bt = mu::engraving::TupletBracketType(style()->styleValue(
                                                                               mu::engraving::Sid::tupletBracketType).toInt());
    autoBracket->setChecked(bt == mu::engraving::TupletBracketType::AUTO_BRACKET);
    bracket->setChecked(bt == mu::engraving::TupletBracketType::SHOW_BRACKET);
    noBracket->setChecked(bt == mu::engraving::TupletBracketType::SHOW_NO_BRACKET);
}

TupletNumberType TupletDialog::numberType() const
{
    if (number->isChecked()) {
        return TupletNumberType::SHOW_NUMBER;
    } else if (relation->isChecked()) {
        return TupletNumberType::SHOW_RELATION;
    } else if (noNumber->isChecked()) {
        return TupletNumberType::NO_TEXT;
    }

    return TupletNumberType::SHOW_NUMBER;
}

TupletBracketType TupletDialog::bracketType() const
{
    if (autoBracket->isChecked()) {
        return TupletBracketType::AUTO_BRACKET;
    } else if (bracket->isChecked()) {
        return TupletBracketType::SHOW_BRACKET;
    } else if (noBracket->isChecked()) {
        return TupletBracketType::SHOW_NO_BRACKET;
    }

    return TupletBracketType::AUTO_BRACKET;
}

TupletSelectedDuration TupletDialog::selectedDurationAs() const
{
    if (tupletLength->isChecked()) {
        return TupletSelectedDuration::TUPLET_LENGTH;
    }

    return TupletSelectedDuration::SUBDIVISION;
}

void TupletDialog::showEvent(QShowEvent* event)
{
    WidgetStateStore::restoreGeometry(this);
    QDialog::showEvent(event);
}

void TupletDialog::hideEvent(QHideEvent* event)
{
    WidgetStateStore::saveGeometry(this);
    QWidget::hideEvent(event);
}

INotationStylePtr TupletDialog::style() const
{
    return notation() ? notation()->style() : nullptr;
}

INotationPtr TupletDialog::notation() const
{
    return projectSession()->currentNotation();
}

ChordRest* TupletDialog::singleSelectedEntry() const
{
    const auto current = notation();
    auto* score = current ? current->elements()->msScore() : nullptr;
    if (!score || score->readOnly() || score->selection().isRange() || score->selection().isLocked()) {
        return nullptr;
    }
    const auto entries = score->getSelectedChordRests();
    if (entries.size() != 1) {
        return nullptr;
    }
    auto* entry = *entries.begin();
    const auto* staff = entry->staff();
    const auto* measure = entry->measure();
    if (!(entry->isChord() || entry->isRest()) || entry->isGrace() || entry->isFullMeasureRest()
        || entry->tuplet() || entry->links() || entry->staffMove() || !staff || staff->staffList().size() != 1
        || (staff->staffType(entry->tick())->group() != StaffGroup::STANDARD
            && staff->staffType(entry->tick())->group() != StaffGroup::TAB)
        || staff->timeStretch(entry->tick()) != Fraction(1, 1)
        || !measure || measure->isMMRest() || measure->isMeasureRepeatGroup(staff->idx())
        || !entry->segment() || entry->segment()->cr(entry->track()) != entry) {
        return nullptr;
    }
    return entry;
}

bool TupletDialog::entryStillFits() const
{
    const auto current = notation();
    const auto captured = m_targetNotation.lock();
    if (!current || captured != current || !m_targetId.isValid()) {
        return false;
    }
    const auto* entry = singleSelectedEntry();
    if (!entry || !current->undoStack() || current->undoStack()->isLocked()
        || entry->durationType() < TDuration(DurationType::V_512TH)
        || entry->eid() != m_targetId || entry->tick() != m_targetTick
        || entry->ticks() != m_targetLength || entry->track() != m_targetTrack) {
        return false;
    }
    const Fraction ratio(actualNotes->value(), normalNotes->value());
    if (ratio.numerator() < 2 || ratio.denominator() < 1) {
        return false;
    }
    const auto base = entry->ticks() * Fraction(1, ratio.denominator());
    return TDuration::isValid(base) && entry->score()->canAddTuplet(entry, ratio, TDuration(base));
}

void TupletDialog::updateEntryEligibility()
{
    const bool fits = entryStillFits();
    buttonBox->button(QDialogButtonBox::Ok)->setEnabled(fits);
    useSelectedDurationAsLabel->setText(fits
        ? tr("Use selected duration as:")
        : (m_targetId.isValid() ? tr("This ratio must fit the selected entry.") : tr("Select one timed note or rest first.")));
}

bool TupletDialog::applyToCapturedEntry()
{
    if (!entryStillFits()) {
        updateEntryEligibility();
        return false;
    }
    const auto interaction = notation()->interaction();
    if (!interaction) {
        return false;
    }
    TupletOptions options;
    options.ratio = Fraction(actualNotes->value(), normalNotes->value());
    options.numberType = numberType();
    options.bracketType = bracketType();
    options.selectedDurationAs = TupletSelectedDuration::TUPLET_LENGTH;
    interaction->addTupletToSelectedChordRests(options);
    return true;
}

void TupletDialog::apply()
{
    rcommand::Params params = {
        { "ratio", Val(Fraction(actualNotes->value(), normalNotes->value()).toString().toStdString()) },
        EnumContract<TupletNumberType>::param(numberType()),
        EnumContract<TupletBracketType>::param(bracketType()),
        EnumContract<TupletSelectedDuration>::param(selectedDurationAs()),
    };

    dispatcher()->dispatch(ADD_TUPLET_COMMAND, params);
}

void TupletDialog::bboxClicked(QAbstractButton* button)
{
    QDialogButtonBox::ButtonRole br = buttonBox->buttonRole(button);
    switch (br) {
    case QDialogButtonBox::ApplyRole:
        if (!m_fitSelectedEntry) {
            apply();
        }
        break;
    case QDialogButtonBox::AcceptRole:
        if (m_fitSelectedEntry) {
            if (applyToCapturedEntry()) {
                done(1);
            }
            break;
        }
        apply();
        done(1);
        break;
    case QDialogButtonBox::RejectRole:
        done(0);
        break;
    default:
        break;
    }
}

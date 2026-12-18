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

#include <QDir>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <algorithm>
#include <QWindow>
#include <QTimer>
#include <QVBoxLayout>
#include <limits>

#include "timedialog.h"

#include "translation.h"

#include "palettewidget.h"
#include "internal/palettecreator.h"

#include "engraving/dom/dummyparent.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/timesig.h"

using namespace mu::palette;
using namespace mu::engraving;

TimeEditor::TimeEditor(QWidget* parent)
    : QWidget(parent), muse::Contextable(muse::iocCtxForQWidget(this))
{
    setupUi(this);
}

void TimeEditor::classBegin()
{
    groups->classBegin();

    QLayout* l = new QVBoxLayout();
    l->setContentsMargins(0, 0, 0, 0);
    frame->setLayout(l);

    sp = new PaletteWidget(this, true /*setIocContext*/);
    sp->setPalette(PaletteCreator(iocContext()).newTimePalette());
    sp->setReadOnly(false);
    sp->setSelectable(true);

    ElementPtr el = sp->elementForCellAt(2);

    engravingRender()->layoutItem(el.get());

    connect(zNominal, &QSpinBox::editingFinished, this, &TimeEditor::zChanged);
    connect(nNominal, &QComboBox::currentIndexChanged, this, &TimeEditor::nChanged);
    connect(sp, &PaletteWidget::boxClicked, this, &TimeEditor::paletteChanged);
    connect(sp, &PaletteWidget::changed, this, &TimeEditor::setDirty);
    connect(addButton, &QPushButton::clicked, this, &TimeEditor::addClicked);
    connect(zText, &QLineEdit::textChanged, this, &TimeEditor::textChanged);
    connect(nText, &QLineEdit::textChanged, this, &TimeEditor::textChanged);

    _timePalette = new PaletteScrollArea(sp);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    _timePalette->setSizePolicy(policy);
    _timePalette->setRestrictHeight(false);

    l->addWidget(_timePalette);

    _dirty = false;

    if (m_capture || configuration()->useFactorySettings() || !sp->readFromFile(configuration()->timeSignaturesDirPath().toQString())) {
        Fraction sig(4, 4);
        groups->setSig(sig, Groups::endings(sig), zText->text(), nText->text());
    }
    for (int i = 0; i < sp->actualCellCount(); ++i) { // cells can be changed
        sp->setCellReadOnly(i, false);
    }

    sp->setSelected(2);
    paletteChanged(2);

    //! NOTE: It is necessary for the correct start of navigation in the dialog
    setFocus();
}

bool TimeEditor::dirty() const
{
    return _dirty;
}

bool TimeEditor::showTimePalette() const
{
    return _timePalette->isVisible();
}

//---------------------------------------------------------
//   addClicked
//---------------------------------------------------------

void TimeEditor::addClicked()
{
    auto ts = mu::engraving::Factory::makeTimeSig(paletteScoreProvider()->paletteScore()->dummy());
    ts->setSig(Fraction(zNominal->value(), denominator()));
    ts->setGroups(groups->groups());

    // check for special text
    if ((QString("%1").arg(zNominal->value()) != zText->text())
        || (QString("%1").arg(denominator()) != nText->text())) {
        ts->setNumeratorString(zText->text());
        ts->setDenominatorString(nText->text());
    }
    if (m_capture) {
        m_capture(ts);
        return;
    }
    // extend palette:
    sp->appendElement(ts, "");
    sp->setSelected(sp->actualCellCount() - 1);
    _dirty = true;

    paletteProvider()->addCustomItemRequested().send(ts);
}

//---------------------------------------------------------
//   showTimePalette
//---------------------------------------------------------

void TimeEditor::setShowTimePalette(bool val)
{
    _timePalette->setVisible(val);
}

//---------------------------------------------------------
//   save
//---------------------------------------------------------

void TimeEditor::save()
{
    QDir dir;
    dir.mkpath(configuration()->timeSignaturesDirPath().toQString());
    sp->writeToFile(configuration()->timeSignaturesDirPath().toQString());
}

//---------------------------------------------------------
//   zChanged
//---------------------------------------------------------

void TimeEditor::zChanged()
{
    int numerator = zNominal->value();
    int denominator = this->denominator();

    Fraction sig(numerator, denominator);

    // Update beam groups view
    groups->setSig(sig, Groups::endings(sig), zText->text(), nText->text());
}

//---------------------------------------------------------
//   nChanged
//---------------------------------------------------------

void TimeEditor::nChanged(int val)
{
    Q_UNUSED(val);
    Fraction sig(zNominal->value(), denominator());
    groups->setSig(sig, Groups::endings(sig), zText->text(), nText->text());
}

//---------------------------------------------------------
//   denominator2Idx
//---------------------------------------------------------

int TimeEditor::denominator2Idx(int denominator) const
{
    int val = 4;
    switch (denominator) {
    case 1:  val = 0;
        break;
    case 2:  val = 1;
        break;
    case 4:  val = 2;
        break;
    case 8:  val = 3;
        break;
    case 16: val = 4;
        break;
    case 32: val = 5;
        break;
    case 64: val = 6;
        break;
    case 128: val = 7;
        break;
    }
    return val;
}

//---------------------------------------------------------
//   denominator
//---------------------------------------------------------

int TimeEditor::denominator() const
{
    int val = 4;
    switch (nNominal->currentIndex()) {
    case 0: val = 1;
        break;
    case 1: val = 2;
        break;
    case 2: val = 4;
        break;
    case 3: val = 8;
        break;
    case 4: val = 16;
        break;
    case 5: val = 32;
        break;
    case 6: val = 64;
        break;
    case 7: val = 128;
        break;
    }
    return val;
}

//---------------------------------------------------------
//   paletteChanged
//---------------------------------------------------------

void TimeEditor::paletteChanged(int idx)
{
    ElementPtr element = sp->elementForCellAt(idx);
    const std::shared_ptr<TimeSig> timeSig = std::dynamic_pointer_cast<TimeSig>(element);

    if (!timeSig || !timeSig->isTimeSig()) {
        zNominal->setEnabled(false);
        nNominal->setEnabled(false);
        zText->setEnabled(false);
        nText->setEnabled(false);
        groups->setEnabled(false);
        addButton->setEnabled(false);
        return;
    }

    zNominal->setEnabled(true);
    nNominal->setEnabled(true);
    zText->setEnabled(true);
    nText->setEnabled(true);
    groups->setEnabled(true);
    addButton->setEnabled(true);

    Fraction sig(timeSig->sig());
    Groups g = timeSig->groups();
    if (g.empty()) {
        g = Groups::endings(sig);
    }

    zNominal->setValue(sig.numerator());
    nNominal->setCurrentIndex(denominator2Idx(sig.denominator()));
    zText->setText(timeSig->numeratorString());
    nText->setText(timeSig->denominatorString());
    groups->setSig(sig, g, zText->text(), nText->text());
}

//---------------------------------------------------------
//   textChanged
//---------------------------------------------------------

void TimeEditor::textChanged()
{
    Fraction sig(zNominal->value(), denominator());
    groups->setSig(sig, Groups::endings(sig), zText->text(), nText->text());
}

void TimeEditor::setDirty()
{
    _dirty = true;
}

TimeEditorDialog::TimeEditorDialog(QWidget* parent)
    : muse::ui::WidgetDialog(parent)
{
    setWindowTitle(muse::qtrc("palette", "Time signatures"));
    setWindowFlags(this->windowFlags() & ~Qt::WindowContextHelpButtonHint);
}

void TimeEditorDialog::classBegin()
{
    m_timeEditor = new TimeEditor(this);
    m_timeEditor->classBegin();

    this->resize(m_timeEditor->size());

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_timeEditor);
}

bool TimeEditorDialog::showTimePalette() const
{
    return m_timeEditor->showTimePalette();
}

void TimeEditorDialog::setShowTimePalette(bool showTimePalette)
{
    m_timeEditor->setShowTimePalette(showTimePalette);
}


QVariantMap mu::palette::requestTimeSignature(const muse::modularity::ContextPtr& context)
{
    if (!context) {
        return {};
    }
    const QPointer<QWindow> parent = QGuiApplication::focusWindow();
    const auto* screen = parent ? parent->screen() : QGuiApplication::primaryScreen();
    const QRect available = screen ? screen->availableGeometry() : QRect();
    QDialog dialog(nullptr, Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint
                   | Qt::WindowCloseButtonHint | Qt::MSWindowsFixedSizeDialogHint);
    dialog.setWindowTitle(muse::qtrc("palette", "Time signatures"));
    dialog.setProperty("ioc_context", context->id);
    dialog.setWindowModality(Qt::ApplicationModal);
    auto* layout = new QVBoxLayout(&dialog);
    auto* editor = new TimeEditor(&dialog);
    QVariantMap result;
    editor->m_capture = [&](const ElementPtr& item) {
        const auto* signature = toTimeSig(item.get());
        QVariantList stops;
        for (const auto& group : signature->groups().nodes()) {
            stops.push_back(QVariantMap{{"position", group.pos}, {"action", group.action}});
        }
        result = {{"n", signature->sig().numerator()}, {"d", signature->sig().denominator()},
                  {"top", signature->numeratorString().toQString()}, {"bottom", signature->denominatorString().toQString()},
                  {"groups", stops}};
        dialog.accept();
    };
    editor->classBegin();
    editor->setShowTimePalette(false);
    editor->zNominal->setMaximum(128);
    editor->nNominal->removeItem(editor->nNominal->count() - 1); // The receiving engraving API is bounded to 1–64.
    editor->addButton->hide();
    if (available.isValid() && editor->sizeHint().height() + 100 > available.height()) {
        auto* scroll = new QScrollArea(&dialog);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setWidget(editor);
        scroll->setFixedSize(std::min(available.width() - 48, editor->sizeHint().width() + 24),
                             available.height() - 112);
        layout->addWidget(scroll);
    } else {
        layout->addWidget(editor);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, editor, &TimeEditor::addClicked);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    dialog.winId();
    if (parent) {
        dialog.windowHandle()->setTransientParent(parent);
    }
    if (available.isValid()) {
        dialog.adjustSize();
        dialog.move(available.center() - dialog.rect().center());
    }
    return dialog.exec() == QDialog::Accepted ? result : QVariantMap();
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <memory>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include "async/asyncable.h"
#include "anchoredmark.h"
#include "engraving/dom/input.h"
#include "engraving/dom/score.h"
#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"

namespace reprise {
// A generic, view-owned native input state lease. It adds a single valid
// engraving articulation for ongoing native entry, never edits a current
// ChordRest and never writes selection/undo/profile/preferences.
class ScopedInputArticulation final : public muse::async::Asyncable
{
public:
    ~ScopedInputArticulation() override { release(); }

    bool active(const mu::notation::INotationPtr& notation) const
    {
        const auto input = m_input.lock();
        auto* score = nativeScore(notation);
        return notation && notation == m_notation.lock() && input && input->isNoteInputMode() && score
               && score->inputState().noteEntryMethod() == m_method
               && score->inputState().articulationIds().contains(m_symbol);
    }

    bool canAcquire(const mu::notation::INotationPtr& notation, const QString& symbol) const
    {
        const auto* score = nativeScore(notation);
        const auto interaction = notation ? notation->interaction() : nullptr;
        const auto input = interaction ? interaction->noteInput() : nullptr;
        const auto mark = AnchoredMark::parse(QStringLiteral("articulation"), symbol);
        return score && !score->readOnly() && input && input->isNoteInputMode()
               && !interaction->isTextEditingStarted() && !interaction->isEditingElement()
               && mark && mark->kind() == AnchoredMark::Kind::Articulation;
    }

    bool acquire(const mu::notation::INotationPtr& notation, const QString& symbol)
    {
        if (!canAcquire(notation, symbol)) return false;
        const auto mark = AnchoredMark::parse(QStringLiteral("articulation"), symbol);
        if (active(notation) && m_symbol == mark->symbol()) return true;
        release();
        if (!canAcquire(notation, symbol)) return false;
        auto& state = nativeScore(notation)->inputState();
        const auto input = notation->interaction()->noteInput();
        m_notation = notation;
        m_input = input;
        m_symbol = mark->symbol();
        m_method = state.noteEntryMethod();
        auto ids = state.articulationIds();
        m_owned = ids.insert(m_symbol).second;
        input->noteInputEnded().onNotify(this, [this]() { detach(); });
        input->stateChanged().onNotify(this, [this]() {
            const auto viewNotation = m_notation.lock();
            const auto liveInput = m_input.lock();
            if (!liveInput || !liveInput->isNoteInputMode()) {
                // endNoteInput rebuilds the native state from selection.
                detach();
            } else if (!active(viewNotation)) {
                // A switch of method or native removal withdraws the lease.
                // Never reinsert a symbol the user just removed natively.
                release(false);
            }
        });
        if (m_owned) {
            state.setArticulationIds(ids);
            input->stateChanged().notify();
        }
        return true;
    }

    void release(bool notify = true)
    {
        const auto notation = m_notation.lock();
        const auto input = m_input.lock();
        const auto symbol = m_symbol;
        const bool owned = m_owned;
        detach();
        // Native note-input exit resets from selection itself. Not operating
        // after exit also preserves a symbol selected by that native reset.
        if (!owned || !input || !input->isNoteInputMode()) return;
        auto* score = nativeScore(notation);
        if (!score) return;
        auto& state = score->inputState();
        auto ids = state.articulationIds();
        if (ids.erase(symbol)) {
            state.setArticulationIds(ids);
            if (notify) input->stateChanged().notify();
        }
    }

private:
    static mu::engraving::Score* nativeScore(const mu::notation::INotationPtr& notation)
    {
        const auto elements = notation ? notation->elements() : nullptr;
        return elements ? elements->msScore() : nullptr;
    }

    void detach()
    {
        if (const auto input = m_input.lock()) {
            input->stateChanged().disconnect(this);
            input->noteInputEnded().disconnect(this);
        }
        m_input.reset();
        m_notation.reset();
        m_symbol = mu::engraving::SymId::noSym;
        m_owned = false;
    }

    std::weak_ptr<mu::notation::INotation> m_notation;
    std::weak_ptr<mu::notation::INotationNoteInput> m_input;
    mu::engraving::SymId m_symbol = mu::engraving::SymId::noSym;
    mu::engraving::NoteEntryMethod m_method{};
    bool m_owned = false;
};

// The callback host can be called only while the profile router is dispatching
// a verified event (press/chooser result) for this notation; a dry run can
// read but cannot activate or change state.
class ScopedInputArticulationPort final : public QObject
{
    Q_OBJECT
public:
    using Open = std::function<bool(int, const QString&, const QString&)>;
    using ReadSettings = std::function<QVariantMap(const QString&)>;
    void enter(const mu::notation::INotationPtr& notation, bool writable, Open open = {}, ReadSettings settings = {})
    {
        m_notation = notation;
        m_writable = writable;
        m_open = std::move(open);
        m_settings = std::move(settings);
    }
    void leave()
    {
        m_open = {};
        m_settings = {};
        m_notation.reset();
        m_writable = false;
    }
    void reset() { m_lease.release(); }

    Q_INVOKABLE QVariantMap settings(const QString& module) const
    { return m_settings ? m_settings(module) : QVariantMap{}; }
    Q_INVOKABLE bool active() const { return m_lease.active(m_notation.lock()); }
    Q_INVOKABLE bool acquire(const QString& symbol)
    { return m_writable && m_lease.acquire(m_notation.lock(), symbol); }
    Q_INVOKABLE bool release()
    {
        if (!m_writable) return false;
        m_lease.release();
        return true;
    }
    Q_INVOKABLE bool openChooser(int id, const QString& file, const QString& title)
    { return m_writable && id > 0 && m_open && m_open(id, file, title); }

private:
    ScopedInputArticulation m_lease;
    std::weak_ptr<mu::notation::INotation> m_notation;
    Open m_open;
    ReadSettings m_settings;
    bool m_writable = false;
};

// A dialog submitted value, not an unrestricted score writer. The caller
// receives it only after returning from the authorized modal route.
class ScopedInputArticulationChoice final : public QObject
{
    Q_OBJECT
public:
    QString value() const { return m_choice; }
    Q_INVOKABLE bool choose(const QString& code)
    {
        const auto mark = AnchoredMark::parse(QStringLiteral("articulation"), code);
        if (!m_choice.isEmpty() || !mark || mark->kind() != AnchoredMark::Kind::Articulation) return false;
        m_choice = code;
        return true;
    }
private:
    QString m_choice;
};
}

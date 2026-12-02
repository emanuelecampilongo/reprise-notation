// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QPointer>
#include <optional>

#include "appshell/inotationtoolpanelprovider.h"
#include "engraving/types/fraction.h"
#include "interactive/iinteractive.h"
#include "async/asyncable.h"
#include "notation/inotation.h"
#include "notationscene/qml/MuseScore/NotationScene/inotationviewinputhook.h"
#include "palette/internal/ipalettevisibilityfilter.h"
#include "project/iprojectsession.h"
#include "ui/imainwindow.h"
#include "keyedit.h"

class QMouseEvent;

namespace reprise {
class SmartShapeGesture;
class SmartShapePalette;

class ClefTool final : public QObject,
    public mu::notation::INotationViewInputHookProvider,
    public mu::palette::IPaletteVisibilityFilter,
    public mu::appshell::INotationToolPanelProvider,
    public muse::Contextable,
    public muse::async::Asyncable
{
    Q_OBJECT

    muse::ContextInject<mu::project::IProjectSession> project = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };

public:
    explicit ClefTool(const muse::modularity::ContextPtr& context);
    ~ClefTool() override;
    void init();
    bool panelEnabled() const { return m_panelEnabled; }
    bool buttonEnabled() const { return m_panelEnabled && m_buttonEnabled; }
    bool keyButtonEnabled() const { return m_panelEnabled && m_keyButtonEnabled; }
    bool active() const { return m_armed != Tool::None; }
    bool clefActive() const { return m_armed == Tool::Clef; }
    bool keyActive() const { return m_armed == Tool::KeySignature; }
    bool timeButtonEnabled() const { return m_panelEnabled && m_timeButtonEnabled; }
    bool timeActive() const { return m_armed == Tool::TimeSignature; }
    static const muse::Uri& pickerUri();
    QObject* picker() const { return m_picker; }
    QUrl pickerSource() const;
    void toggleClef() { toggle(Tool::Clef); }
    void toggleKey() { toggle(Tool::KeySignature); }
    void toggleTime() { toggle(Tool::TimeSignature); }
    void toggleSmart() { toggle(Tool::SmartShape); }
    bool smartActive() const { return m_armed == Tool::SmartShape; }
    bool smartButtonEnabled() const { return m_panelEnabled && m_smartEnabled; }
    SmartShapePalette* smartPalette();

    std::unique_ptr<mu::notation::INotationViewInputHook> create(mu::notation::IControlledView& view) override;
    bool hides(mu::palette::Palette::Type type) const override;
    bool hides(const mu::engraving::EngravingItem& element) const override;
    void nativeElementApplied() override;
    muse::async::Notification changed() const override { return m_paletteChanged; }
    QUrl source() const override;
    QString title() const override { return QStringLiteral("Reprise"); }
    bool isVisible() const override { return panelEnabled(); }
    muse::async::Notification visibilityChanged() const override { return m_toolbarVisibilityChanged; }
    QUrl sidePanelSource() const override;
    QString sidePanelTitle() const override { return QStringLiteral("Smart Shape"); }
    bool sidePanelVisible() const override { return smartActive(); }
    void sidePanelClosed() override { if (smartActive()) { disarm(); } }

signals:
    void stateChanged();

private:
    friend class ClefInputHook;
    enum class Tool { None, Clef, KeySignature, TimeSignature, SmartShape };

    struct RangeSnapshot {
        std::weak_ptr<mu::notation::INotation> notation;
        size_t undoIndex;
        mu::engraving::Fraction first;
        mu::engraving::Fraction last;
    };

    std::optional<RangeSnapshot> captureRange(mu::notation::IControlledView& view) const;
    bool openPicker(mu::notation::IControlledView& view, const QMouseEvent& event, const std::optional<RangeSnapshot>& range);
    bool eventFilter(QObject* watched, QEvent* event) override;
    void watchNotation();
    void reload();
    void toggle(Tool tool);
    bool finaleActive() const;
    void disarm();
    void cancelPicker();

    bool m_panelEnabled = false;
    bool m_buttonEnabled = false;
    bool m_hidePalette = false;
    bool m_finale = false;
    bool m_keyButtonEnabled = false;
    bool m_hideKeyPalette = false;
    bool m_timeButtonEnabled = false;
    bool m_hideTimePalette = false;
    bool m_timeFinale = false;
    bool m_smartEnabled = false;
    bool m_hideShapes = false;
    bool m_magnetic = true;
    std::unique_ptr<SmartShapeGesture> m_smartGesture;
    QPointer<SmartShapePalette> m_smartPalette;
    KeyEditOptions m_keyOptions;
    Tool m_armed = Tool::None;
    muse::async::Notification m_paletteChanged;
    muse::async::Notification m_toolbarVisibilityChanged;
    std::weak_ptr<mu::notation::INotation> m_watchedNotation;
    QPointer<QObject> m_picker;
};
}

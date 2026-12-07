// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVariantList>
#include <optional>
#include <vector>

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
class QContextMenuEvent;

namespace mu::engraving { class EngravingItem; class Note; }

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
    SmartShapePalette* articulationPalette() const;
    SmartShapePalette* expressionPalette() const;
    bool repeatActive() const { return m_armed == Tool::Repeat; }
    bool repeatButtonEnabled() const { return m_panelEnabled && m_repeatEnabled; }
    void toggleRepeat() { toggle(Tool::Repeat); }
    static const muse::Uri& repeatUri();
    QVariantList repeatOptions(bool graphics) const;
    QString repeatTargetLabel() const;
    bool repeatCustom() const { return m_repeatCustom; }
    QString applyRepeat(const QString& id, const QString& passes, bool open);
    bool expressionActive() const { return m_armed == Tool::Expression; }
    bool expressionButtonEnabled() const { return m_panelEnabled && m_expressionEnabled; }
    void toggleExpression() { toggle(Tool::Expression); }
    bool articulationActive() const { return m_armed == Tool::Articulation; }
    bool articulationButtonEnabled() const { return m_panelEnabled && m_articulationEnabled; }
    void toggleArticulation() { toggle(Tool::Articulation); }
    static const muse::Uri& articulationUri();
    QUrl articulationSource() const;
    QVariantMap expressionTempoInfo(const QString& groupId, const QString& toolId);
    bool applyArticulation(const QString& groupId, const QString& toolId, double tempoBpm = 0);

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
    enum class Tool { None, Clef, KeySignature, TimeSignature, SmartShape, Articulation, Expression, Repeat };

    struct RangeSnapshot {
        std::weak_ptr<mu::notation::INotation> notation;
        size_t undoIndex;
        mu::engraving::Fraction first;
        mu::engraving::Fraction last;
    };

    std::optional<RangeSnapshot> repeatRange(mu::notation::IControlledView& view, const QPointF& point, bool onExisting) const;
    bool repeatContextMenu(mu::notation::IControlledView& view, const QContextMenuEvent& event, const std::optional<RangeSnapshot>& previous);
    bool openRepeat(RangeSnapshot target, bool custom = false);
    void cancelRepeat();
    bool repeatPaletteHas(const mu::engraving::EngravingItem& element) const;
    QString applyRepeatTo(const RangeSnapshot& range, const QString& id, const QString& passes, bool open);
    std::optional<RangeSnapshot> m_repeatTarget;
    mutable std::optional<QSet<QString>> m_repeatKeys;
    bool m_repeatCustom = false;

    std::optional<RangeSnapshot> captureRange(mu::notation::IControlledView& view) const;
    bool openPicker(mu::notation::IControlledView& view, const QMouseEvent& event, const std::optional<RangeSnapshot>& range);
    bool eventFilter(QObject* watched, QEvent* event) override;
    void watchNotation();
    void reload();
    void toggle(Tool tool);
    bool finaleActive() const;
    void disarm();
    void cancelPicker();
    bool openArticulation(const mu::notation::INotationPtr& notation);
    bool openExpression(const mu::notation::INotationPtr& notation, mu::engraving::EngravingItem* anchor);
    void cancelArticulation();

    struct ArticulationTarget {
        std::weak_ptr<mu::notation::INotation> notation;
        size_t undoIndex;
        std::vector<mu::engraving::Note*> notes;
        mu::engraving::EngravingItem* expressionAnchor = nullptr;
    };
    std::optional<ArticulationTarget> m_articulationTarget;
    mutable QPointer<SmartShapePalette> m_articulationPalette;
    mutable QPointer<SmartShapePalette> m_expressionPalette;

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
    bool m_articulationEnabled = false;
    bool m_hideArticulations = false;
    bool m_expressionEnabled = false;
    bool m_hideExpressions = false;
    bool m_repeatEnabled = false;
    bool m_hideRepeats = false;
    bool m_repeatContext = false;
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

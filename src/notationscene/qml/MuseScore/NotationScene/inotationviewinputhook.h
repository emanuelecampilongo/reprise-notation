// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <QEvent>

#include "draw/types/geometry.h"
#include "engraving/rendering/paintoptions.h"

#include "modularity/imoduleinterface.h"

class QKeyEvent;

namespace mu::engraving {
class EngravingItem;
}

namespace mu::notation {
class IControlledView;

// Read-only logical coordinates for a view-owned note-input overlay.
struct NoteInputOverlayGeometry {
    muse::RectF entry;
    double measureLeft = 0;
    double measureWidth = 0;
    double staffSpace = 0;
    double referencePitchY = 0; // Displayed middle C.
    double diatonicStepHeight = 0;
};

// An active editor may reserve clicks for positioning instead of using the
// stock mouse-insert/remove handlers. The separate hover gate then leaves
// native shadow-note previews hidden; ordinary note input keeps its defaults.
enum class NoteInputPointerPolicy { Native, CursorOnly };

constexpr bool blocksNativeNoteInputStart(NoteInputPointerPolicy policy, QEvent::Type type, Qt::MouseButton button)
{
    return policy == NoteInputPointerPolicy::CursorOnly && button != Qt::MiddleButton
           && (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick);
}

using SelectedItemOverlayFilter = std::function<bool(const engraving::EngravingItem&)>;

class INotationViewInputHook
{
public:
    virtual ~INotationViewInputHook() = default;

    // The hook owns every event it consumes, including the end of a captured gesture.
    virtual bool handleEvent(QEvent& event, bool canStartGesture) = 0;
    // Separate opt-in invariant: normal pointer tools are never eligible in note input.
    virtual void setNoteEntryContext(bool) { }
    virtual void noteEntryModeChanged(bool) { }
    virtual bool handleNoteEntryKey(const QKeyEvent&) { return false; }
    virtual NoteInputPointerPolicy noteInputPointerPolicy() { return NoteInputPointerPolicy::Native; }
    // Generic edit-view preview presentation, independent of input behaviour.
    virtual bool noteInputPreviewHeadOnly() { return false; }
    virtual bool noteInputPreviewFollowsPointer() { return false; }
    virtual bool noteInputPreviewUsesPointerStaff() { return false; }
    // A view-bound extension may present (or hide) a transient preview itself.
    virtual bool handleNoteInputPreview(const muse::PointF&) { return false; }
    virtual std::vector<muse::RectF> noteInputOverlay(const NoteInputOverlayGeometry&) { return {}; }
    // Only a pure native color transform with immutable captures may run during paint.
    virtual engraving::rendering::PaintOptions::DefaultItemColorOverride scoreDisplayColors() const { return {}; }
    // Marker filters, in contrast, are evaluated during GUI polish and discarded.
    virtual SelectedItemOverlayFilter selectedItemOverlayFilter() const { return {}; }
    // Native rectangle selection can be enabled for additional mouse buttons.
    virtual Qt::MouseButtons rectangleSelectionButtons() const { return {}; }
    virtual void cancelGesture() = 0;
    virtual void mouseUngrabbed() = 0;
};

class INotationViewInputHookProvider : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(INotationViewInputHookProvider)
public:
    virtual std::unique_ptr<INotationViewInputHook> create(IControlledView& view) = 0;
    // Presentation only; the native duration and commands are unchanged.
    virtual bool noteInputDurationIndicatorHidden() { return false; }
    // A provider can consume a validated native note-input toolbar command.
    // If not handled, the caller retains normal command dispatch.
    virtual bool handleNoteInputToolbarCommand(const QString&) { return false; }
};
}

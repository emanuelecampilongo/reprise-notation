// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "smartshapecatalog.h"
#include "../../../bridge/notationanchors.h"
#include "notation/inotation.h"

#include <QPointer>
#include <memory>

class QEvent;
class QQuickPaintedItem;
class QMouseEvent;

namespace reprise {
class SmartShapeGesture final : public muse::async::Asyncable
{
public:
    SmartShapeGesture();
    ~SmartShapeGesture();
    bool handle(mu::notation::IControlledView& view, const mu::notation::INotationPtr& notation, QEvent& event,
                const mu::palette::PaletteCellPtr& preset, bool eligible, bool magnetic);
    bool cancel();
    void forget(const mu::notation::IControlledView& view);

private:
    struct Anchor;
    struct Drag;
    std::unique_ptr<Drag> m_drag;
    const mu::notation::IControlledView* m_capture = nullptr;

    std::optional<Anchor> locate(const Drag& drag, const QMouseEvent& event, bool magnetic) const;
    bool commit(Drag& drag, const Anchor& end);
};
}

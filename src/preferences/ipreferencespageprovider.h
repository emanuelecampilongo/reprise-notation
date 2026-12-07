// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QList>
#include <QString>

#include "modularity/imoduleinterface.h"
#include "ui/view/iconcodes.h"

namespace mu::preferences {
struct PreferencePageContribution {
    QString id;
    QString title;
    muse::ui::IconCode::Code icon;
    QString source;
    QString iconSource;
};

class IPreferencesPageProvider : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IPreferencesPageProvider)
public:
    virtual QList<PreferencePageContribution> pages() const = 0;
};
}

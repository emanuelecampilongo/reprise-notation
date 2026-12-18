// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QList>
#include <QString>
#include <QUrl>
#include <QVariantMap>

#include "modularity/imoduleinterface.h"
#include "ui/view/iconcodes.h"

namespace mu::preferences {
struct PreferencePageContribution {
    QString id;
    QString title;
    muse::ui::IconCode::Code icon;
    // Trusted application-owned wrapper. Never load a third-party file here.
    QUrl hostPage;
    QUrl iconAsset; // Optional trusted application resource (qrc).
};

class IPreferencesPageProvider : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IPreferencesPageProvider)
public:
    virtual QList<PreferencePageContribution> pages() = 0;
    virtual QVariantMap initialProperties(const QString& id) = 0;
};
}

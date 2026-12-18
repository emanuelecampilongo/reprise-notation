// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QVariantMap>
#include "modularity/ioc.h"

namespace mu::palette {
// Opens the stock editor as a value picker, with no palette or score changes.
QVariantMap requestTimeSignature(const muse::modularity::ContextPtr& context);
}

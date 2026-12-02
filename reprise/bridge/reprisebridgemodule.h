// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "modularity/imodulesetup.h"

namespace reprise {
class RepriseBridgeModule final : public muse::modularity::IModuleSetup
{
public:
    std::string moduleName() const override;
    void registerApi() override;
    muse::modularity::IContextSetup* newContext(const muse::modularity::ContextPtr& context) const override;
};
}

// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "modularity/imodulesetup.h"

namespace reprise {
class RepriseProductModule final : public muse::modularity::IModuleSetup
{
public:
    std::string moduleName() const override;
    void registerExports() override;
    void registerUiTypes() override;
    void resolveImports() override;
    void registerResources() override;
    void onPreInit(const muse::IApplication::RunMode& mode) override;
    muse::modularity::IContextSetup* newContext(const muse::modularity::ContextPtr& context) const override;

private:
    bool m_newProfile = false;
};
}

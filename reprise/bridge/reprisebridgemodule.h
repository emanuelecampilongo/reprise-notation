// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>

#include "modularity/imodulesetup.h"

namespace reprise {
class TrustedFormatRegistration;
class RepriseBridgeModule final : public muse::modularity::IModuleSetup
{
public:
    RepriseBridgeModule();
    ~RepriseBridgeModule() override;
    void onAllInited(const muse::IApplication::RunMode&) override;
    void onDeinit() override;
    std::string moduleName() const override;
    void registerExports() override;
    void registerApi() override;
    void registerResources() override;
    void registerUiTypes() override;
    void resolveImports() override;
    muse::modularity::IContextSetup* newContext(const muse::modularity::ContextPtr& context) const override;

private:
    std::unique_ptr<TrustedFormatRegistration> m_readerRegistration;
};
}

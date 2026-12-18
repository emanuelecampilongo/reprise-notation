// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>

#include <QByteArray>
#include <QString>

#include "extensions/iextensionsregister.h"
#include "project/inotationreadersregister.h"

namespace reprise {
// This descriptor is supplied by compiled, trusted provisioning code, never by script or arbitrary manifest fields.
struct TrustedFormatReaderSpec {
    muse::Uri uri;
    QString bundleDirectory; // Exact canonical directory under a protected installed root.
    QString executableName; // One regular file in that directory, never a command or path from the document.
    QByteArray manifestSha256; // Exact installed manifest, required for registration.
    QByteArray executableSha256; // The 32 raw digest bytes pinned by the package.
    mu::project::INotationReadersRegister::ExtensionFormat format;
    std::function<bool()> userEnabled; // Optional committed package preference; cannot grant trust.
};

class TrustedFormatRegistration final
{
public:
    using Registry = mu::project::INotationReadersRegister;
    using Continue = std::function<bool()>;
    using Converter = std::function<muse::Ret(const QString& program, const QString& workingDirectory, const QByteArray& source,
                                              const Continue& keepGoing, QByteArray& musicXml)>;

    // Converter injection is only for compiled local tests. Production uses the direct child process.
    static std::unique_ptr<TrustedFormatRegistration> install(const std::shared_ptr<Registry>& registry,
                                                             const std::shared_ptr<muse::extensions::IExtensionsRegister>& provider,
                                                             TrustedFormatReaderSpec spec, Converter converter = {});
    ~TrustedFormatRegistration();
    TrustedFormatRegistration(const TrustedFormatRegistration&) = delete;
    TrustedFormatRegistration& operator=(const TrustedFormatRegistration&) = delete;

private:
    TrustedFormatRegistration(std::weak_ptr<Registry> registry, Registry::ExtensionRegistration token);
    std::weak_ptr<Registry> m_registry;
    Registry::ExtensionRegistration m_token;
};
}

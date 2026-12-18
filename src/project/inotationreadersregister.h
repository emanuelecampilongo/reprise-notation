/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#ifndef MU_PROJECT_INOTATIONREADERSREGISTER_H
#define MU_PROJECT_INOTATIONREADERSREGISTER_H

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "modularity/imoduleinterface.h"
#include "inotationreader.h"

namespace mu::project {
class INotationReadersRegister : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(INotationReadersRegister)

public:
    virtual ~INotationReadersRegister() = default;

    //! NOTE In the future, we need to replace the suffix with an enumerator
    //! or a better structure describing the format.
    virtual void reg(const std::vector<std::string>& suffixes, INotationReaderPtr reader) = 0;
    virtual INotationReaderPtr reader(const std::string& suffix) = 0;
    virtual INotationReaderPtr nativeReader(const std::string& suffix) const = 0;

    // Internal host adapter only. No script API and no process launch. All calls are on the project/UI thread.
    struct ExtensionFormat {
        std::string label; // Already localized, plain text, not a file-dialog filter expression.
        std::vector<std::string> suffixes;
    };

    using ExtensionRegistration = uint64_t;
    using ExtensionEnabled = std::function<bool()>;
    static constexpr ExtensionRegistration INVALID_EXTENSION_REGISTRATION = 0;

    // The trusted adapter owns isEnabled and must use live enabled/trust state, not manifest flags from script.
    // Unknown or unloaded owners must return false. The predicate must not enter the event loop or mutate the registry.
    // The handle is required for permanent withdrawal.
    virtual ExtensionRegistration registerExtensionReader(ExtensionFormat format, INotationReaderPtr reader,
                                                          ExtensionEnabled isEnabled) = 0;
    virtual void withdrawExtensionReader(ExtensionRegistration registration) = 0;
    virtual std::vector<ExtensionFormat> activeExtensionFormats() const = 0;
};
}

#endif // MU_PROJECT_INOTATIONREADERSREGISTER_H

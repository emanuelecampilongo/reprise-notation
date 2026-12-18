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
#ifndef MU_PROJECT_NOTATIONREADERSREGISTER_H
#define MU_PROJECT_NOTATIONREADERSREGISTER_H

#include <map>

#include "../inotationreadersregister.h"

namespace mu::project {
class NotationReadersRegister : public INotationReadersRegister
{
public:
    ~NotationReadersRegister() override;

    void reg(const std::vector<std::string>& suffixes, INotationReaderPtr reader) override;
    INotationReaderPtr reader(const std::string& suffix) override;
    INotationReaderPtr nativeReader(const std::string& suffix) const override;
    ExtensionRegistration registerExtensionReader(ExtensionFormat format, INotationReaderPtr reader,
                                                  ExtensionEnabled isEnabled) override;
    void withdrawExtensionReader(ExtensionRegistration registration) override;
    std::vector<ExtensionFormat> activeExtensionFormats() const override;

private:
    class GuardedReader;
    struct ExtensionEntry {
        ExtensionFormat format;
        std::shared_ptr<GuardedReader> reader;
    };

    static std::string normalizedExtensionSuffix(const std::string& suffix);
    std::map<std::string, INotationReaderPtr> m_readers;
    std::map<ExtensionRegistration, ExtensionEntry> m_extensionReaders;
    ExtensionRegistration m_nextExtensionRegistration = 1;
};
}

#endif // MU_PROJECT_NOTATIONREADERSREGISTER_H

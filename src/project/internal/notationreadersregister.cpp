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
#include "notationreadersregister.h"

#include <algorithm>
#include <set>
#include <string_view>
#include <utility>

#include "engraving/infrastructure/mscio.h"

using namespace mu::project;

class NotationReadersRegister::GuardedReader final : public INotationReader
{
public:
    GuardedReader(INotationReaderPtr reader, ExtensionEnabled isEnabled)
        : m_reader(std::move(reader)), m_isEnabled(std::move(isEnabled))
    {
    }

    bool enabled() const
    {
        return m_reader && m_isEnabled();
    }

    void revoke()
    {
        m_reader.reset();
        m_isEnabled = nullptr;
    }

    muse::Ret read(mu::engraving::MasterScore* score, const muse::io::path_t& path, const Options& options) override
    {
        // Recheck because a caller may have obtained the reader before the owner was disabled.
        if (!enabled()) {
            return muse::Ret(muse::Ret::Code::Cancel);
        }
        // Keep the delegate alive if a nested event loop withdraws the registration during this synchronous call.
        const auto reader = m_reader;
        return reader->read(score, path, options);
    }

private:
    INotationReaderPtr m_reader;
    ExtensionEnabled m_isEnabled;
};

NotationReadersRegister::~NotationReadersRegister()
{
    for (auto& registration : m_extensionReaders) {
        registration.second.reader->revoke();
    }
}

std::string NotationReadersRegister::normalizedExtensionSuffix(const std::string& suffix)
{
    if (suffix.empty() || suffix.size() > 16) {
        return {};
    }
    std::string normalized;
    for (char c : suffix) {
        if (c >= 'A' && c <= 'Z') {
            c = char(c - 'A' + 'a');
        }
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) {
            return {};
        }
        normalized += c;
    }
    return normalized;
}

void NotationReadersRegister::reg(const std::vector<std::string>& suffixes, INotationReaderPtr reader)
{
    for (const std::string& suffix : suffixes) {
        m_readers.insert({ suffix, reader });
        // A later native registration still wins. Revoke the whole conflicting extension format,
        // including readers cached by callers and its other aliases.
        const std::string normalized = normalizedExtensionSuffix(suffix);
        for (auto it = m_extensionReaders.begin(); it != m_extensionReaders.end();) {
            const auto& aliases = it->second.format.suffixes;
            if (std::find(aliases.begin(), aliases.end(), normalized) != aliases.end()) {
                it->second.reader->revoke();
                it = m_extensionReaders.erase(it);
            } else {
                ++it;
            }
        }
    }
}

INotationReaderPtr NotationReadersRegister::nativeReader(const std::string& suffix) const
{
    const auto it = m_readers.find(suffix);
    return it != m_readers.end() ? it->second : nullptr;
}

INotationReaderPtr NotationReadersRegister::reader(const std::string& suffix)
{
    if (auto native = nativeReader(suffix)) {
        return native;
    }
    const std::string normalized = normalizedExtensionSuffix(suffix);
    for (const auto& registration : m_extensionReaders) {
        const auto& entry = registration.second;
        if (std::find(entry.format.suffixes.begin(), entry.format.suffixes.end(), normalized) != entry.format.suffixes.end()
            && entry.reader->enabled()) {
            return entry.reader;
        }
    }
    return nullptr;
}

NotationReadersRegister::ExtensionRegistration NotationReadersRegister::registerExtensionReader(
    ExtensionFormat format, INotationReaderPtr reader, ExtensionEnabled isEnabled)
{
    if (!reader || !isEnabled || format.suffixes.empty() || format.suffixes.size() > 8 || format.label.empty()
        || format.label.size() > 120 || format.label.find_first_not_of(' ') == std::string::npos
        || std::any_of(format.label.begin(), format.label.end(), [](unsigned char ch) {
        return ch < 32 || ch == 127 || std::string_view("();*?[]").find(char(ch)) != std::string_view::npos;
    })) {
        return INVALID_EXTENSION_REGISTRATION;
    }

    std::set<std::string> suffixes;
    for (std::string& suffix : format.suffixes) {
        suffix = normalizedExtensionSuffix(suffix);
        if (suffix.empty() || mu::engraving::isMuseScoreFile(suffix) || !suffixes.insert(suffix).second
            || std::any_of(m_readers.begin(), m_readers.end(), [&suffix](const auto& native) {
            return normalizedExtensionSuffix(native.first) == suffix;
        })) {
            return INVALID_EXTENSION_REGISTRATION;
        }

        for (const auto& registration : m_extensionReaders) {
            const auto& aliases = registration.second.format.suffixes;
            if (std::find(aliases.begin(), aliases.end(), suffix) != aliases.end()) {
                return INVALID_EXTENSION_REGISTRATION;
            }
        }
    }

    if (m_nextExtensionRegistration == INVALID_EXTENSION_REGISTRATION) {
        return INVALID_EXTENSION_REGISTRATION;
    }
    const auto token = m_nextExtensionRegistration++;
    m_extensionReaders.emplace(token, ExtensionEntry {
        std::move(format), std::make_shared<GuardedReader>(std::move(reader), std::move(isEnabled))
    });
    return token;
}

void NotationReadersRegister::withdrawExtensionReader(ExtensionRegistration registration)
{
    auto it = m_extensionReaders.find(registration);
    if (it != m_extensionReaders.end()) {
        it->second.reader->revoke();
        m_extensionReaders.erase(it);
    }
}

std::vector<NotationReadersRegister::ExtensionFormat> NotationReadersRegister::activeExtensionFormats() const
{
    std::vector<ExtensionFormat> formats;
    for (const auto& registration : m_extensionReaders) {
        const auto& entry = registration.second;
        if (entry.reader->enabled()) {
            formats.push_back(entry.format);
        }
    }
    return formats;
}

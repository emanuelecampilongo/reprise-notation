// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <map>
#include <optional>

namespace mu::notation {
// Runtime-only policy, separate from the native persisted setting.
// Agreement among live owners is required; one window cannot release another.
class ScopedBooleanSettingOverride
{
public:
    void set(const void* owner, std::optional<bool> value)
    {
        if (!owner) return;
        if (value) m_owners[owner] = *value;
        else m_owners.erase(owner);
        m_value.reset();
        for (const auto& entry : m_owners) {
            if (m_value && *m_value != entry.second) {
                m_value.reset();
                return;
            }
            m_value = entry.second;
        }
    }
    std::optional<bool> value() const { return m_value; }

private:
    std::map<const void*, bool> m_owners;
    std::optional<bool> m_value;
};
}


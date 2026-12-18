// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>
#include <vector>

#include "async/asyncable.h"
#include "async/notification.h"
#include "engraving/dom/score.h"
#include "scopedinputepoch.h"

namespace reprise {
// Owner thread only. Observes delivered notifications; it does not claim
// synchronous coverage when the native publisher queues or omits an edge.
class ScopedInputObservation final : public muse::async::Asyncable
{
public:
    explicit ScopedInputObservation(ScopedInputEpoch& epoch) : m_epoch(epoch) {}
    ~ScopedInputObservation() override { disconnect(); }
    ScopedInputObservation(const ScopedInputObservation&) = delete;
    ScopedInputObservation& operator=(const ScopedInputObservation&) = delete;

    bool rebind(const std::shared_ptr<void>& owner)
    {
        if (m_owner.lock() == owner && (owner || !m_binding)) return false;
        disconnect();
        m_owner = owner;
        m_binding = owner ? std::make_shared<int>(0) : nullptr;
        m_epoch.invalidate();
        return bool(owner);
    }
    void add(muse::async::Notification source)
    {
        source.onNotify(this, [this, binding = std::weak_ptr<int>(m_binding)]() {
            if (!binding.expired()) m_epoch.invalidate();
        });
        m_notifications.push_back(source);
    }
    void add(muse::async::Channel<mu::engraving::ScoreChanges> source)
    {
        source.onReceive(this, [this, binding = std::weak_ptr<int>(m_binding)](const mu::engraving::ScoreChanges&) {
            if (!binding.expired()) m_epoch.invalidate();
        });
        m_edits.push_back(source);
    }
    void add(muse::async::Channel<bool> source)
    {
        source.onReceive(this, [this, binding = std::weak_ptr<int>(m_binding)](bool) {
            if (!binding.expired()) m_epoch.invalidate();
        });
        m_flags.push_back(source);
    }

private:
    void disconnect()
    {
        m_binding.reset();
        for (auto& source : m_notifications) source.disconnect(this);
        for (auto& source : m_edits) source.disconnect(this);
        for (auto& source : m_flags) source.disconnect(this);
        m_notifications.clear(); m_edits.clear(); m_flags.clear();
    }

    ScopedInputEpoch& m_epoch;
    std::weak_ptr<void> m_owner;
    std::shared_ptr<int> m_binding;
    std::vector<muse::async::Notification> m_notifications;
    std::vector<muse::async::Channel<mu::engraving::ScoreChanges>> m_edits;
    std::vector<muse::async::Channel<bool>> m_flags;
};
}

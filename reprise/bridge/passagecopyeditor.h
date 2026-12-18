// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include <QObject>
#include <QVariantMap>
#include "boundedstaffcopy.h"
#include "project/iprojectsession.h"

namespace reprise {
class PassageCopyEditor final : public QObject
{
    Q_OBJECT
public:
    PassageCopyEditor(const std::shared_ptr<mu::project::IProjectSession>& project, const mu::notation::INotationPtr& notation,
                      CopyArea source, CopyArea target, bool markingsOnly, std::function<bool()> live);

    bool available() const;
    Q_INVOKABLE bool markingsOnly() const { return m_markings; }
    Q_INVOKABLE QVariantMap copyLimits() const;
    Q_INVOKABLE QString copyFiltered(bool articulations, bool dynamics);
    Q_INVOKABLE QString copyMultiple(bool down, int count);

private:
    mu::notation::INotationPtr resolve() const;
    std::weak_ptr<mu::project::IProjectSession> m_project;
    std::weak_ptr<mu::notation::INotation> m_notation;
    CopyArea m_source;
    CopyArea m_target;
    bool m_markings;
    std::function<bool()> m_live;
    size_t m_revision = 0;
    bool m_consumed = false;
};
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <memory>
#include <QVariantMap>

namespace reprise {
class TrustedFormatRegistration;
std::unique_ptr<TrustedFormatRegistration> installBundledReader();
QVariantMap bundledReaderPreference(const QString& ownerUri);
}

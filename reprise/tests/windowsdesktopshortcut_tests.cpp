// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

#include "windowsdesktopshortcut.h"

using reprise::DesktopShortcutStatus;
using reprise::desktopshortcut::save;

namespace {
bool writeFile(const QString& name, const QByteArray& bytes)
{
    QFile file(name);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size();
}
}

TEST(RepriseDesktopShortcut, UsesUnicodeDesktopAndUpdatesOnlyManagedCanonicalLink)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir directory(temp.path());
    ASSERT_TRUE(directory.mkdir(QStringLiteral("Desktop \u00e0")));
    ASSERT_TRUE(directory.mkdir(QStringLiteral("Previous")));
    ASSERT_TRUE(directory.mkdir(QStringLiteral("Current")));
    const auto desktop = directory.filePath(QStringLiteral("Desktop \u00e0"));
    const auto previous = QDir::toNativeSeparators(directory.filePath(QStringLiteral("Previous/RepriseNotation5.exe")));
    const auto current = QDir::toNativeSeparators(directory.filePath(QStringLiteral("Current/RepriseNotation5.exe")));
    ASSERT_TRUE(writeFile(previous, QByteArray("previous test target")));
    ASSERT_TRUE(writeFile(current, QByteArray("current test target")));
    const QDir links(desktop);
    const auto other = links.filePath(QStringLiteral("ScoreDraw.lnk"));
    ASSERT_TRUE(writeFile(other, QByteArray("leave intact")));

    EXPECT_EQ(save(desktop, previous, previous), DesktopShortcutStatus::Created);
    EXPECT_EQ(save(desktop, previous, previous), DesktopShortcutStatus::AlreadyPresent);
    EXPECT_EQ(save(desktop, current, current), DesktopShortcutStatus::Updated);
    EXPECT_EQ(save(desktop, current, current), DesktopShortcutStatus::AlreadyPresent);
    // Qt can classify a Windows .lnk with an unresolved/unreadable target
    // (including the deliberately opaque fixture) as a system entry.
    const auto entries = links.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                                         QDir::Name);
    EXPECT_EQ(entries, (QStringList{ QStringLiteral("Reprise Notation.lnk"), QStringLiteral("ScoreDraw.lnk") }));

    QFile untouched(other);
    ASSERT_TRUE(untouched.open(QIODevice::ReadOnly));
    EXPECT_EQ(untouched.readAll(), QByteArray("leave intact"));
}

TEST(RepriseDesktopShortcut, RefusesAnUnrelatedCanonicalShortcutWithoutMakingCopies)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QDir folder(temp.path());
    const auto target = QDir::toNativeSeparators(folder.filePath(QStringLiteral("RepriseNotation5.exe")));
    const auto conflict = folder.filePath(QStringLiteral("Reprise Notation.lnk"));
    ASSERT_TRUE(writeFile(target, QByteArray("test target")));
    ASSERT_TRUE(writeFile(conflict, QByteArray("do not overwrite")));
    EXPECT_EQ(save(temp.path(), target, target), DesktopShortcutStatus::NameConflict);
    const auto entries = folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                                           QDir::Name);
    EXPECT_EQ(entries, (QStringList{ QStringLiteral("Reprise Notation.lnk"), QStringLiteral("RepriseNotation5.exe") }));

    QFile untouched(conflict);
    ASSERT_TRUE(untouched.open(QIODevice::ReadOnly));
    EXPECT_EQ(untouched.readAll(), QByteArray("do not overwrite"));
}

TEST(RepriseDesktopShortcut, RecognizesOnlyTheCanonicalExecutableOfItsOwnStoreFamily)
{
    using reprise::desktopshortcut::isLegacyPackageTarget;
    const auto root = QStringLiteral("C:/Program Files/WindowsApps");
    const auto family = QStringLiteral("EmanueleCampilongo.RepriseNotation_testpublisher");
    const auto base = root + QStringLiteral("/EmanueleCampilongo.RepriseNotation_1.2.34.0_x64__testpublisher");
    EXPECT_TRUE(isLegacyPackageTarget(base + QStringLiteral("/bin/Reprise Notation.exe"), root, family));
    EXPECT_TRUE(isLegacyPackageTarget(base + QStringLiteral("/bin/RepriseNotation5.exe"), root, family));
    EXPECT_FALSE(isLegacyPackageTarget(base + QStringLiteral("/bin/Other.exe"), root, family));
    EXPECT_FALSE(isLegacyPackageTarget(base + QStringLiteral("/bin/../RepriseNotation5.exe"), root, family));
    EXPECT_FALSE(isLegacyPackageTarget(base + QStringLiteral("/bin/Reprise Notation.exe"), root,
                                       QStringLiteral("EmanueleCampilongo.RepriseNotation_otherpublisher")));
    EXPECT_FALSE(isLegacyPackageTarget(base + QStringLiteral("/bin/RepriseNotation5.exe"),
                                       QStringLiteral("D:/Program Files/WindowsApps"), family));
}

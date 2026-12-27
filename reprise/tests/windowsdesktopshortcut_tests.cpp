// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

#include <windows.h>
#include <shobjidl.h>
#include <objbase.h>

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

namespace {
bool writeInstallerLink(const QString& path, const QString& executable, const QString& icon, const QString& args = {})
{
    const auto com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) {
        return false;
    }
    const auto w = [](const QString& value) { return reinterpret_cast<LPCWSTR>(value.utf16()); };
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    const bool success = SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))
                         && SUCCEEDED(link->SetPath(w(executable)))
                         && SUCCEEDED(link->SetIconLocation(w(icon), 0))
                         && SUCCEEDED(link->SetArguments(w(args)))
                         && SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))
                         && SUCCEEDED(file->Save(w(path), FALSE));
    if (file) file->Release();
    if (link) link->Release();
    if (SUCCEEDED(com)) CoUninitialize();
    return success;
}

QByteArray readFile(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
}

TEST(RepriseDesktopShortcut, RepairsOnlyInstallerShortcutAndDoesNotRecreateAfterDeletion)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir directory(temp.path());
    const QString family = QStringLiteral("EmanueleCampilongo.RepriseNotation_testpublisher");
    const auto packageRoot = directory.filePath(QStringLiteral("WindowsApps"));
    const auto package = QDir(packageRoot).filePath(QStringLiteral("EmanueleCampilongo.RepriseNotation_1.3.236.0_x64__testpublisher"));
    ASSERT_TRUE(directory.mkpath(package + QStringLiteral("/bin")));
    ASSERT_TRUE(directory.mkpath(package + QStringLiteral("/Assets")));
    ASSERT_TRUE(directory.mkdir(QStringLiteral("Desktop")));
    const auto exe = QDir::toNativeSeparators(package + QStringLiteral("/bin/RepriseNotation5.exe"));
    const auto icon = QDir::toNativeSeparators(package + QStringLiteral("/Assets/RepriseAppIcon.ico"));
    const auto customIcon = QDir::toNativeSeparators(package + QStringLiteral("/Assets/Custom.ico"));
    const auto identity = QDir::toNativeSeparators(directory.filePath(family + QStringLiteral("!RepriseNotation")));
    ASSERT_TRUE(writeFile(exe, QByteArray("synthetic package target")));
    ASSERT_TRUE(writeFile(icon, QByteArray("synthetic installer icon")));
    ASSERT_TRUE(writeFile(customIcon, QByteArray("synthetic customized icon")));
    ASSERT_TRUE(writeFile(identity, QByteArray("synthetic stable PIDL target")));
    const auto desktop = directory.filePath(QStringLiteral("Desktop"));
    const auto link = QDir::toNativeSeparators(QDir(desktop).filePath(QStringLiteral("Reprise Notation.lnk")));

    EXPECT_EQ(save(desktop, identity, {}, packageRoot, true), DesktopShortcutStatus::NoRepairNeeded);
    EXPECT_FALSE(QFile::exists(link));
    ASSERT_TRUE(writeInstallerLink(link, exe, customIcon));
    const auto customized = readFile(link);
    ASSERT_FALSE(customized.isEmpty());
    EXPECT_EQ(save(desktop, identity, {}, packageRoot, true), DesktopShortcutStatus::NameConflict);
    EXPECT_EQ(readFile(link), customized);

    ASSERT_TRUE(writeInstallerLink(link, exe, icon, QStringLiteral("--custom")));
    const auto protectedArgs = readFile(link);
    EXPECT_EQ(save(desktop, identity, {}, packageRoot, true), DesktopShortcutStatus::NameConflict);
    EXPECT_EQ(readFile(link), protectedArgs);

    ASSERT_TRUE(writeInstallerLink(link, exe, icon));
    EXPECT_EQ(save(desktop, identity, {}, packageRoot, true), DesktopShortcutStatus::Updated);
    EXPECT_EQ(save(desktop, identity, {}, packageRoot, true), DesktopShortcutStatus::AlreadyPresent);
    ASSERT_TRUE(QFile::remove(link)); // simulated user deletion, confined to the temporary QA folder
    EXPECT_EQ(save(desktop, identity, {}, packageRoot, true), DesktopShortcutStatus::NoRepairNeeded);
    EXPECT_FALSE(QFile::exists(link));
}

TEST(RepriseDesktopShortcut, StartupRepairNeverCreatesPortableShortcut)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto exe = QDir::toNativeSeparators(QDir(temp.path()).filePath(QStringLiteral("RepriseNotation5.exe")));
    ASSERT_TRUE(writeFile(exe, QByteArray("portable target")));
    EXPECT_EQ(save(temp.path(), exe, exe, {}, true), DesktopShortcutStatus::NoRepairNeeded);
    EXPECT_FALSE(QFile::exists(QDir(temp.path()).filePath(QStringLiteral("Reprise Notation.lnk"))));
}

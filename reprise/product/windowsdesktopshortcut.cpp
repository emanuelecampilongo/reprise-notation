// SPDX-License-Identifier: GPL-3.0-only
#include "windowsdesktopshortcut.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryDir>

#include <array>
#include <memory>
#include <vector>

#include <windows.h>
#include <appmodel.h>
#include <objbase.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>

using reprise::DesktopShortcutStatus;

namespace {
constexpr wchar_t managedDescription[] = L"Reprise Notation - managed desktop shortcut";
constexpr auto shortcutFileName = "Reprise Notation.lnk";

LPCWSTR winString(const QString& value)
{
    return reinterpret_cast<LPCWSTR>(value.utf16());
}

class ComApartment
{
public:
    ComApartment() : m_status(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)) {}
    ~ComApartment()
    {
        if (SUCCEEDED(m_status)) {
            CoUninitialize();
        }
    }

    bool usable() const { return SUCCEEDED(m_status) || m_status == RPC_E_CHANGED_MODE; }

private:
    HRESULT m_status;
};

struct ComRelease {
    template<typename T>
    void operator()(T* ptr) const { ptr->Release(); }
};

struct ShellFree {
    void operator()(void* ptr) const { CoTaskMemFree(ptr); }
};

using Link = std::unique_ptr<IShellLinkW, ComRelease>;
using Persist = std::unique_ptr<IPersistFile, ComRelease>;
struct PidlFree {
    using pointer = PIDLIST_ABSOLUTE;
    void operator()(pointer ptr) const { CoTaskMemFree(ptr); }
};
using Pidl = std::unique_ptr<ITEMIDLIST, PidlFree>;

Link makeLink()
{
    IShellLinkW* ptr = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&ptr)))) {
        return {};
    }
    return Link(ptr);
}

Persist persistFor(const Link& link)
{
    IPersistFile* ptr = nullptr;
    if (!link || FAILED(link->QueryInterface(IID_PPV_ARGS(&ptr)))) {
        return {};
    }
    return Persist(ptr);
}

Pidl parseTarget(const QString& target)
{
    PIDLIST_ABSOLUTE ptr = nullptr;
    if (FAILED(SHParseDisplayName(winString(target), nullptr, &ptr, 0, nullptr))) {
        return {};
    }
    return Pidl(ptr);
}

enum class Existing { Missing, Matches, ManagedOld, Unrelated, Unavailable };

Existing inspectShortcut(const QString& path, const Pidl& target, const QString& executable,
                         const QString& packageRoot, const QString& packageFamily, bool repairOnly)
{
    const auto flags = GetFileAttributesW(winString(path));
    if (flags == INVALID_FILE_ATTRIBUTES) {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? Existing::Missing : Existing::Unavailable;
    }
    if (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) {
        return Existing::Unrelated;
    }
    auto link = makeLink();
    auto file = persistFor(link);
    if (!file || FAILED(file->Load(winString(path), STGM_READ))) {
        return Existing::Unrelated;
    }
    std::vector<wchar_t> args(32768);
    if (FAILED(link->GetArguments(args.data(), int(args.size()))) || args.front() != L'\0') {
        return Existing::Unrelated; // Keep existing custom profile/launch arguments intact.
    }
    PIDLIST_ABSOLUTE previous = nullptr;
    if (SUCCEEDED(link->GetIDList(&previous))) {
        const Pidl previousTarget(previous);
        if (previousTarget && ILIsEqual(previousTarget.get(), target.get())) {
            return Existing::Matches;
        }
    }
    if (!executable.isEmpty() || !packageRoot.isEmpty()) {
        std::vector<wchar_t> existingPath(32768);
        if (SUCCEEDED(link->GetPath(existingPath.data(), int(existingPath.size()), nullptr, SLGP_RAWPATH))
            && existingPath.front() != L'\0') {
            const auto existingExe = QDir::fromNativeSeparators(QString::fromWCharArray(existingPath.data()));
            if (executable.isEmpty()) {
                if (!reprise::desktopshortcut::isLegacyPackageTarget(existingExe, packageRoot, packageFamily)) {
                    return Existing::Unrelated;
                }
                if (repairOnly) {
                    // Automatic repair is narrower than the explicit user command.
                    // Preserve links with custom icon, description or working directory.
                    std::vector<wchar_t> icon(32768), work(32768), description(2049);
                    int iconIndex = -1;
                    if (FAILED(link->GetIconLocation(icon.data(), int(icon.size()), &iconIndex))
                        || FAILED(link->GetDescription(description.data(), int(description.size())))
                        || FAILED(link->GetWorkingDirectory(work.data(), int(work.size())))
                        || !reprise::desktopshortcut::isLegacyInstallerShortcut(existingExe, packageRoot, packageFamily,
                                                                                QString::fromWCharArray(icon.data()), iconIndex,
                                                                                QString::fromWCharArray(description.data()),
                                                                                QString::fromWCharArray(work.data()))) {
                        return Existing::Unrelated;
                    }
                }
                return Existing::ManagedOld;
            }
            if (existingExe.compare(QDir::fromNativeSeparators(executable), Qt::CaseInsensitive) == 0) {
                return Existing::Matches;
            }
            // Only update a stale portable link with our marker and the expected executable name.
            std::array<wchar_t, 256> description {};
            if (SUCCEEDED(link->GetDescription(description.data(), int(description.size())))
                && QString::fromWCharArray(description.data()) == QString::fromWCharArray(managedDescription)
                && QDir::isAbsolutePath(existingExe)
                && QFileInfo(existingExe).fileName().compare(QFileInfo(executable).fileName(), Qt::CaseInsensitive) == 0) {
                return Existing::ManagedOld;
            }
        }
    }
    return Existing::Unrelated;
}

QString packagedTarget()
{
    UINT32 length = 0;
    if (GetCurrentApplicationUserModelId(&length, nullptr) != ERROR_INSUFFICIENT_BUFFER || length < 2 || length > 256) {
        return {};
    }
    std::vector<wchar_t> identity(length);
    if (GetCurrentApplicationUserModelId(&length, identity.data()) != ERROR_SUCCESS) {
        return {};
    }
    return QStringLiteral("shell:AppsFolder\\") + QString::fromWCharArray(identity.data());
}
}

bool reprise::desktopshortcut::isLegacyPackageTarget(const QString& path, const QString& packageRoot,
                                                      const QString& packageFamily)
{
    const auto root = QDir::cleanPath(QDir::fromNativeSeparators(packageRoot));
    const auto absolute = QDir::fromNativeSeparators(path);
    if (packageRoot.isEmpty() || !QDir::isAbsolutePath(root) || absolute != QDir::cleanPath(absolute)
        || !absolute.startsWith(root + '/', Qt::CaseInsensitive)) {
        return false;
    }
    const auto sep = packageFamily.lastIndexOf('_');
    if (sep <= 0 || sep == packageFamily.size() - 1) return false;
    const auto identity = QRegularExpression::escape(packageFamily.left(sep));
    const auto publisher = QRegularExpression::escape(packageFamily.mid(sep + 1));
    const auto pattern = QStringLiteral("\\A%1_(?:[0-9]{1,5}\\.){3}[0-9]{1,5}_(?:x64|x86|arm64|arm|neutral)__%2"
                                        "/bin/(?:Reprise Notation|RepriseNotation5)\\.exe\\z").arg(identity, publisher);
    return QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption)
        .match(absolute.mid(root.size() + 1)).hasMatch();
}

bool reprise::desktopshortcut::isLegacyInstallerShortcut(const QString& path, const QString& packageRoot,
                                                         const QString& packageFamily, const QString& icon,
                                                         int iconIndex, const QString& description, const QString& workingDirectory)
{
    if (!isLegacyPackageTarget(path, packageRoot, packageFamily) || iconIndex != 0 || !description.isEmpty()) {
        return false;
    }
    const auto binDirectory = QFileInfo(QDir::fromNativeSeparators(path)).absolutePath();
    const auto expectedIcon = QDir::cleanPath(QDir(binDirectory).filePath(QStringLiteral("../Assets/RepriseAppIcon.ico")));
    return QDir::fromNativeSeparators(icon).compare(expectedIcon, Qt::CaseInsensitive) == 0
           && (workingDirectory.isEmpty() || QDir::fromNativeSeparators(workingDirectory).compare(binDirectory, Qt::CaseInsensitive) == 0);
}

DesktopShortcutStatus reprise::desktopshortcut::save(const QString& desktop, const QString& shellTarget,
                                                       const QString& executable, const QString& packageRoot, bool repairOnly)
{
    if (repairOnly && (!executable.isEmpty() || packageRoot.isEmpty())) {
        return DesktopShortcutStatus::NoRepairNeeded;
    }
    if (!QDir::isAbsolutePath(desktop) || !QFileInfo(desktop).isDir()) {
        return DesktopShortcutStatus::DesktopUnavailable;
    }
    const QDir desktopDir(desktop);
    const auto path = QDir::toNativeSeparators(desktopDir.filePath(QString::fromLatin1(shortcutFileName)));
    if (repairOnly) {
        // Query the .lnk itself, not its target (the old package may have been removed).
        if (GetFileAttributesW(winString(path)) == INVALID_FILE_ATTRIBUTES) {
            const auto error = GetLastError();
            return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
                   ? DesktopShortcutStatus::NoRepairNeeded : DesktopShortcutStatus::Failed;
        }
    }
    const ComApartment com;
    if (!com.usable()) {
        return DesktopShortcutStatus::Failed;
    }
    const auto target = parseTarget(shellTarget);
    if (!target) {
        return DesktopShortcutStatus::TargetUnavailable;
    }
    const auto packageFamily = packageRoot.isEmpty() ? QString() : shellTarget.section('\\', -1).section('!', 0, 0);
    const auto original = inspectShortcut(path, target, executable, packageRoot, packageFamily, repairOnly);
    if (repairOnly && original == Existing::Missing) {
        return DesktopShortcutStatus::NoRepairNeeded;
    }
    if (original == Existing::Matches) {
        return DesktopShortcutStatus::AlreadyPresent;
    }
    if (original == Existing::Unrelated) {
        return DesktopShortcutStatus::NameConflict;
    }
    if (original == Existing::Unavailable) {
        return DesktopShortcutStatus::Failed;
    }

    auto link = makeLink();
    auto file = persistFor(link);
    if (!file || FAILED(link->SetDescription(managedDescription))) {
        return DesktopShortcutStatus::Failed;
    }
    if (!executable.isEmpty()) {
        const auto workingDirectory = QDir::toNativeSeparators(QFileInfo(executable).absolutePath());
        if (FAILED(link->SetPath(winString(executable))) || FAILED(link->SetWorkingDirectory(winString(workingDirectory)))) {
            return DesktopShortcutStatus::Failed;
        }
    } else if (FAILED(link->SetIDList(target.get()))) {
        return DesktopShortcutStatus::Failed;
    }
    // IPersistFile must create the .lnk itself with no Qt file handle already open.
    const QTemporaryDir temp(desktopDir.filePath(QStringLiteral(".reprise-shortcut-XXXXXX")));
    if (!temp.isValid()) {
        return DesktopShortcutStatus::Failed;
    }
    const auto staged = QDir::toNativeSeparators(temp.filePath(QString::fromLatin1(shortcutFileName)));
    if (FAILED(file->Save(winString(staged), FALSE)) || inspectShortcut(staged, target, executable, packageRoot, packageFamily, repairOnly) != Existing::Matches) {
        return DesktopShortcutStatus::Failed;
    }
    // Never use replace-on-existing for creation. Recheck a managed destination before refreshing it.
    const auto rechecked = inspectShortcut(path, target, executable, packageRoot, packageFamily, repairOnly);
    if (rechecked != original) {
        if (rechecked == Existing::Matches) {
            return DesktopShortcutStatus::AlreadyPresent;
        }
        return DesktopShortcutStatus::NameConflict;
    }
    const auto update = original == Existing::ManagedOld;
    if (!MoveFileExW(winString(staged), winString(path), update ? MOVEFILE_REPLACE_EXISTING : 0)) {
        const auto error = GetLastError();
        return error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS
               ? DesktopShortcutStatus::NameConflict : DesktopShortcutStatus::Failed;
    }
    return update ? DesktopShortcutStatus::Updated : DesktopShortcutStatus::Created;
}

static DesktopShortcutStatus createDesktopShortcutImpl(bool repairOnly)
{
    UINT32 packageLength = 0;
    const auto packageResult = GetCurrentPackageFullName(&packageLength, nullptr);
    QString executable;
    QString target;
    QString packageRoot;
    if (packageResult == APPMODEL_ERROR_NO_PACKAGE) {
        if (repairOnly) {
            return DesktopShortcutStatus::NoRepairNeeded;
        }
        executable = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        if (!QDir::isAbsolutePath(executable) || !QFileInfo(executable).isFile()) {
            return DesktopShortcutStatus::TargetUnavailable;
        }
        target = executable;
    } else if (packageResult == ERROR_INSUFFICIENT_BUFFER) {
        target = packagedTarget();
        UINT32 length = 0;
        if (GetCurrentPackagePath(&length, nullptr) == ERROR_INSUFFICIENT_BUFFER && length >= 2 && length <= 32768) {
            std::vector<wchar_t> packagePath(length);
            if (GetCurrentPackagePath(&length, packagePath.data()) == ERROR_SUCCESS) {
                packageRoot = QFileInfo(QDir::fromNativeSeparators(QString::fromWCharArray(packagePath.data()))).absolutePath();
            }
        }
    }
    if (target.isEmpty()) {
        return DesktopShortcutStatus::TargetUnavailable;
    }
    const ComApartment com;
    if (!com.usable()) {
        return DesktopShortcutStatus::Failed;
    }
    PWSTR desktop = nullptr;
    const auto getDesktop = SHGetKnownFolderPath(FOLDERID_Desktop, KF_FLAG_DEFAULT, nullptr, &desktop);
    const std::unique_ptr<wchar_t, ShellFree> knownFolder(desktop);
    if (FAILED(getDesktop) || !knownFolder || !*knownFolder.get()) {
        return DesktopShortcutStatus::DesktopUnavailable;
    }
    return reprise::desktopshortcut::save(QString::fromWCharArray(knownFolder.get()), target, executable, packageRoot, repairOnly);
}

DesktopShortcutStatus reprise::createDesktopShortcut()
{
    return createDesktopShortcutImpl(false);
}

void reprise::repairPackagedDesktopShortcut()
{
    (void)createDesktopShortcutImpl(true);
}

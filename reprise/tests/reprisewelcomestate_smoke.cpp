// SPDX-License-Identifier: GPL-3.0-only
// Standalone QtCore fixture; only temporary profile files are touched.
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include "reprisewelcomestate.h"

using mu::appshell::RepriseWelcomeState;

static bool write(const QString& path, const QByteArray& data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

static QByteArray read(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir fixture;
    if (!fixture.isValid()) {
        return 2;
    }
    const auto nativePath = fixture.filePath("native.ini");
    const auto identityPath = nativePath + ".reprise-identity.ini";
    const auto pluginPath = fixture.filePath("metatools.ini");
    const QByteArray native("[application]\nwelcomeDialogShowOnStartup=false\n"
                           "welcomeDialogLastShownVersion=4.7.0\nwelcomeDialogLastShownIndex=5\n"
                           "[layout]\nsentinel=1\n");
    const QByteArray plugin("[meta]\nassignment=staccato\nenabled=true\n");
    if (!write(nativePath, native) || !write(pluginPath, plugin)) {
        return 2;
    }
    RepriseWelcomeState state(identityPath);
    if (!state.showOnStartup() || QFile::exists(identityPath) || !state.setShowOnStartup(false)) {
        return 1;
    }
    {
        QSettings identity(identityPath, QSettings::IniFormat);
        identity.setValue("unrelated/sentinel", "untouched");
        identity.sync();
    }
    const auto beforeCancel = read(identityPath);
    if (RepriseWelcomeState(identityPath).showOnStartup() || !state.restoreDefaultsIfConfirmed(false)
        || state.showOnStartup() || read(identityPath) != beforeCancel) {
        return 1;
    }
    if (state.restoreScheduled() || !state.scheduleRestore(true)
        || !RepriseWelcomeState(identityPath).restoreScheduled() || state.showOnStartup()
        || !state.scheduleRestore(false) || state.restoreScheduled()
        || RepriseWelcomeState(QString()).scheduleRestore(true)) {
        return 1;
    }
    if (!state.scheduleRestore(true) || !state.restoreDefaultsIfConfirmed(true)
        || !state.scheduleRestore(false) || state.restoreScheduled()
        || !RepriseWelcomeState(identityPath).showOnStartup()
        || read(nativePath) != native || read(pluginPath) != plugin) {
        return 1;
    }
    QSettings identity(identityPath, QSettings::IniFormat);
    if (identity.value("unrelated/sentinel").toString() != "untouched"
        || identity.contains("welcome/showOnStartup")
        || RepriseWelcomeState(QString()).restoreDefaultsIfConfirmed(true)) {
        return 1;
    }
    QTextStream(stdout) << "PASS: independent default, explicit confirmation, exact native/plugin preservation" << Qt::endl;
}

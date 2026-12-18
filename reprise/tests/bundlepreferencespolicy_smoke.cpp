// SPDX-License-Identifier: GPL-3.0-only
// Standalone QtCore smoke of the inert discovery policy. No QML executes.
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include "bundlepreferencespolicy.h"

using reprise::describeBundlePreferences;

static bool write(const QString& path, const QByteArray& data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size();
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir bundle;
    if (!bundle.isValid()) {
        return 2;
    }
    const auto root = QDir(bundle.path()).canonicalPath();
    const auto manifest = QDir(root).filePath("manifest.json");
    const auto uri = QStringLiteral("extension://fixture/owned");
    const auto component = QDir(root).filePath("Settings.qml");
    if (!write(component, "deliberately not valid QML")) {
        return 2;
    }
    const auto declaration = [](const QByteArray& fields) {
        return QByteArray(R"({"uri":"extension://fixture/owned","apiversion":2,"preferences":{)") + fields + "}}";
    };
    const auto valid = declaration(R"("title":"Tool settings","component":"Settings.qml","shortcutsNavigation":true)");
    if (!write(manifest, valid)) {
        return 2;
    }

    bool ok = true;
    const auto expect = [&](bool satisfied, const char* message) {
        if (!satisfied) {
            QTextStream(stderr) << message << Qt::endl;
            ok = false;
        }
    };
    const QStringList approved{ root };
    const auto admitted = describeBundlePreferences(uri, manifest, true, approved, true);
    expect(admitted && admitted->source.toLocalFile() == component && admitted->shortcutsNavigation, "approved declaration");
    const auto noShortcuts = describeBundlePreferences(uri, manifest, true, approved, false);
    expect(noShortcuts && !noShortcuts->shortcutsNavigation, "no native Shortcuts capability");
    expect(!describeBundlePreferences(uri, manifest, false, approved, true), "disabled bundle");
    expect(!describeBundlePreferences(uri, manifest, true, {}, true), "unapproved bundle");
    expect(!describeBundlePreferences(QStringLiteral("extension://fixture/duplicate"), manifest, true, approved, true),
           "registry URI must match");
    for (const auto& bad : {
             R"("title":"Tool","component":"../Settings.qml")",
             R"("title":"Tool","component":"https://example.test/Settings.qml")",
             R"("title":"Tool","component":"Settings.qml","shortcutsNavigation":"shortcuts")",
             R"("title":"Tool","component":"Settings.qml","route":"shortcuts")",
             R"("title":"Tool","component":"Missing.qml")",
             R"("title":"<b>Tool</b>","component":"Settings.qml")"
         }) {
        expect(write(manifest, declaration(bad)) && !describeBundlePreferences(uri, manifest, true, approved, true),
               "unsafe declaration denied");
    }
    expect(write(manifest, valid + QByteArray(65536, ' '))
           && !describeBundlePreferences(uri, manifest, true, approved, true), "oversized manifest");
    if (ok) {
        QTextStream(stdout) << "PASS: canonical declaration, authorization, navigation, malformed/oversized manifest" << Qt::endl;
    }
    return ok ? 0 : 1;
}

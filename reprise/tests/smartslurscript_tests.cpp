// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include <QFile>
#include <QJSEngine>

namespace reprise {
TEST(SmartSlurScriptTests, PreviewDuringDragAndCommitOnceOnRelease)
{
    QFile file(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/gesture.js"));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));

    QJSEngine engine;
    engine.globalObject().setProperty(QStringLiteral("exports"), engine.newObject());
    const auto evaluation = engine.evaluate(QString::fromUtf8(file.readAll()), file.fileName());
    ASSERT_FALSE(evaluation.isError()) << evaluation.toString().toStdString();

    const auto exports = engine.globalObject().property(QStringLiteral("exports"));
    auto begin = exports.property(QStringLiteral("begin"));
    auto move = exports.property(QStringLiteral("move"));
    auto finish = exports.property(QStringLiteral("finish"));
    ASSERT_TRUE(begin.isCallable() && move.isCallable() && finish.isCallable());

    auto host = engine.evaluate(QStringLiteral(R"(
        ({
            preview: 0,
            committed: 0,
            cleared: 0,
            captureStart(x, y) { return x === 10 && y === 10; },
            showSlurPreview() { this.preview++; },
            clearPreview() { this.cleared++; },
            commitSlur() { this.committed++; }
        })
    )"));
    EXPECT_FALSE(begin.call({ host, 1, 1 }).toBool());
    ASSERT_TRUE(begin.call({ host, 10, 10 }).toBool());
    move.call({ host, 11, 11 });
    EXPECT_EQ(host.property(QStringLiteral("preview")).toInt(), 0);
    move.call({ host, 20, 10 });
    EXPECT_EQ(host.property(QStringLiteral("preview")).toInt(), 1);
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 0);
    finish.call({ host, 20, 10 });
    EXPECT_EQ(host.property(QStringLiteral("cleared")).toInt(), 1);
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 1);
}
}

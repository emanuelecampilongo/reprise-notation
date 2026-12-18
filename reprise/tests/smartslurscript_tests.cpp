// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include <QFile>
#include <QJSEngine>

namespace reprise {
TEST(SmartSlurScriptTests, SecondPressThresholdAndSpanSelection)
{
    QFile file(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/gesture.js"));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));

    QJSEngine engine;
    engine.globalObject().setProperty(QStringLiteral("exports"), engine.newObject());
    QFile catalog(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/catalog.js"));
    ASSERT_TRUE(catalog.open(QIODevice::ReadOnly));
    const auto loadedCatalog = engine.evaluate(QString::fromUtf8(catalog.readAll()), catalog.fileName());
    ASSERT_FALSE(loadedCatalog.isError());
    auto require = engine.evaluate(QStringLiteral("(function(port) { return function() { return port; }; })"));
    engine.globalObject().setProperty(QStringLiteral("require"),
                                      require.call({ engine.globalObject().property(QStringLiteral("exports")) }));
    const auto evaluation = engine.evaluate(QString::fromUtf8(file.readAll()), file.fileName());
    ASSERT_FALSE(evaluation.isError()) << evaluation.toString().toStdString();

    const auto exports = engine.globalObject().property(QStringLiteral("exports"));
    auto begin = exports.property(QStringLiteral("begin"));
    auto move = exports.property(QStringLiteral("move"));
    auto finish = exports.property(QStringLiteral("finish"));
    ASSERT_TRUE(begin.isCallable() && move.isCallable() && finish.isCallable());

    auto host = engine.evaluate(QStringLiteral(R"(
        ({
            captured: 0, preview: 0, committed: 0, cleared: 0, radius: 0, shape: "",
            platformDragDistance() { return 12; },
            captureStart(x, y, radius, rests) { this.captured++; return x === 10 && y === 10 && radius === 9 && rests; },
            sampleTarget(x, y, radius) {
                this.radius = radius;
                return { later: x > 10, sameStaff: y === 10, sameTrack: false, sameSystem: false };
            },
            showSpanPreview() { this.preview++; },
            clearPreview() { this.cleared++; },
            commitSpan(shape) { this.committed++; this.shape = shape; }
        })
    )"));
    const auto start = [&](bool doublePress, const QString& shape) {
        return begin.call({ host, 10, 10, doublePress, shape }).toBool();
    };
    EXPECT_FALSE(start(false, QStringLiteral("slur")));
    EXPECT_FALSE(start(true, QStringLiteral("unknown")));
    EXPECT_EQ(host.property(QStringLiteral("captured")).toInt(), 0);
    ASSERT_TRUE(start(true, QStringLiteral("slur")));
    move.call({ host, 11, 10 });
    EXPECT_EQ(host.property(QStringLiteral("preview")).toInt(), 1);
    EXPECT_EQ(host.property(QStringLiteral("radius")).toInt(), 9);
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 0);
    finish.call({ host, 21, 10 });
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 0);
    ASSERT_TRUE(start(true, QStringLiteral("slur")));
    move.call({ host, 22, 10 });
    finish.call({ host, 22, 10 });
    EXPECT_EQ(host.property(QStringLiteral("radius")).toInt(), 14);
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 1);
    EXPECT_EQ(host.property(QStringLiteral("shape")).toString(), QStringLiteral("slur"));
    finish.call({ host, 22, 10 });
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 1);

    ASSERT_TRUE(start(true, QStringLiteral("crescendo")));
    finish.call({ host, 40, 12 });
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 1);
    ASSERT_TRUE(start(true, QStringLiteral("crescendo")));
    finish.call({ host, 40, 10 });
    EXPECT_EQ(host.property(QStringLiteral("committed")).toInt(), 2);
    EXPECT_EQ(host.property(QStringLiteral("shape")).toString(), QStringLiteral("crescendo"));
}
}

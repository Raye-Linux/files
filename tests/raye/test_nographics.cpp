/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// Files on a PC without a 3D driver (a virtual machine, safe graphics): Qt
// draws the QML pages itself, and nothing of them may go missing.

#include "preview/frameview.h"
#include "ui/graphics.h"
#include "ui/tokens.h"

#include <QDir>
#include <QFile>
#include <QMediaPlayer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QVideoFrame>
#include <QVideoFrameFormat>

#include <memory>

namespace
{
constexpr auto page = R"(
    import QtQuick
    import org.raye.files
    Window {
        width: 640; height: 480; visible: true; color: "white"
        property alias popup: popup
        %1 { id: popup; parent: Overlay.overlay; x: 200; y: 120; width: 240; height: 200; visible: true }
    })";

QImage settled(QQuickWindow *window)
{
    QTest::qWait(600);
    return window->grabWindow();
}
}

class NoGraphicsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        Raye::Ui::registerQmlTypes();
        qunsetenv("QT_QUICK_BACKEND");
        qunsetenv("QSG_RHI_BACKEND");
        qunsetenv("LIBGL_ALWAYS_SOFTWARE");
    }

    void findsTheGraphicsCard_data()
    {
        QTest::addColumn<QString>("device");
        QTest::addColumn<QByteArray>("features");
        QTest::addColumn<bool>("card");
        QTest::newRow("no render node") << QString() << QByteArray() << false;
        QTest::newRow("a real card") << QStringLiteral("drm") << QByteArray() << true;
        QTest::newRow("virtual, no 3D") << QStringLiteral("virtio0") << QByteArray("01000000\n") << false;
        QTest::newRow("virtual with 3D") << QStringLiteral("virtio0") << QByteArray("11000000\n") << true;
    }

    void findsTheGraphicsCard()
    {
        QFETCH(QString, device);
        QFETCH(QByteArray, features);
        QFETCH(bool, card);
        QTemporaryDir sys;
        QVERIFY(QDir(sys.path()).mkpath(QStringLiteral("class/drm/card0")));
        if (!device.isEmpty()) {
            const QString path = sys.filePath(QStringLiteral("class/drm/renderD128/device/") + device);
            QVERIFY(QDir().mkpath(path));
            if (!features.isEmpty()) {
                QFile file(path + QStringLiteral("/features"));
                QVERIFY(file.open(QIODevice::WriteOnly));
                file.write(features);
            }
        }
        QCOMPARE(Raye::Ui::hasGraphicsCard(sys.path()), card);
    }

    void onlyWithoutACard()
    {
        const QString before = QQuickWindow::sceneGraphBackend();
        Raye::Ui::choosePageRenderer(true);
        QCOMPARE(QQuickWindow::sceneGraphBackend(), before);
        qputenv("QT_QUICK_BACKEND", "rhi");
        Raye::Ui::choosePageRenderer(false);
        QVERIFY(QQuickWindow::sceneGraphBackend() != QStringLiteral("software"));
        qunsetenv("QT_QUICK_BACKEND");
        Raye::Ui::choosePageRenderer(false);
        QCOMPARE(QQuickWindow::sceneGraphBackend(), QStringLiteral("software"));
    }

    void popupsKeepTheirShadow_data()
    {
        QTest::addColumn<QString>("type");
        QTest::newRow("menu") << QStringLiteral("Flyout");
        QTest::newRow("dialog") << QStringLiteral("CardDialog");
    }

    void popupsKeepTheirShadow()
    {
        QFETCH(QString, type);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QString::fromUtf8(page).arg(type).replace(QStringLiteral("import org.raye.files"), QStringLiteral("import QtQuick.Controls.Basic\nimport org.raye.files")).toUtf8(), QUrl());
        std::unique_ptr<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto *window = qobject_cast<QQuickWindow *>(root.get());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QCOMPARE(window->rendererInterface()->graphicsApi(), QSGRendererInterface::Software);
        QObject *popup = root->property("popup").value<QObject *>();
        const QImage shot = settled(window);
        const int below = popup->property("y").toInt() + popup->property("height").toInt() + 4;
        const int middle = popup->property("x").toInt() + popup->property("width").toInt() / 2;
        const int near = qGray(shot.pixel(middle, below));
        const int far = qGray(shot.pixel(4, 4));
        QVERIFY2(near < far - 8, qPrintable(QStringLiteral("%1 under the card, %2 far from it").arg(near).arg(far)));
    }

    void videoShows()
    {
        QQuickWindow window;
        window.resize(320, 240);
        window.setColor(Qt::black);
        auto *view = new Raye::Preview::FrameView(window.contentItem());
        view->setSize(QSizeF(320, 240));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // the player finds where to put its pictures
        QMediaPlayer player;
        player.setVideoOutput(view);
        QCOMPARE(player.videoSink(), view->videoSink());
        QImage picture(160, 80, QImage::Format_RGB32);
        picture.fill(Qt::red);
        view->videoSink()->setVideoFrame(QVideoFrame(picture));
        const QImage shot = settled(&window);
        QCOMPARE(shot.pixelColor(160, 120), QColor(Qt::red));
        // its shape is kept: bars above and under a wide picture
        QCOMPARE(shot.pixelColor(160, 20), QColor(Qt::black));
    }
};

QTEST_MAIN(NoGraphicsTest)

#include "test_nographics.moc"

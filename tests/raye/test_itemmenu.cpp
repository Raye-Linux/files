/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// The right-click menu of an item on a page (Home, Gallery): all of it can
// be reached wherever it is opened, and its icons can be recognised.

#include "ui/tokens.h"

#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTest>
#include <QWheelEvent>

#include <memory>

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
#include <KLocalizedContext>
QT_WARNING_POP

namespace
{
constexpr auto page = R"(
    import QtQuick
    import org.raye.files
    Window {
        id: window
        width: 640; height: 480; visible: true
        property alias menu: itemMenu
        function openAt(x, y) { itemMenu.popupAt(spot, x, y) }
        Item {
            id: spot
            anchors.fill: parent
            ItemMenu {
                id: itemMenu
                picture: true
                canFavorite: true
                pageModel: QtObject {
                    function openLocation(url) {}
                    function setAsBackground(url) {}
                    function copyAsPath(url) {}
                    function properties(url) {}
                }
            }
        }
    })";

QQuickItem *entry(QQuickItem *under, const QString &text)
{
    if (under->isVisible() && under->property("text").toString() == text && under->property("tintIcon").isValid()) {
        return under;
    }
    const auto items = under->childItems();
    for (QQuickItem *child : items) {
        if (QQuickItem *found = entry(child, text)) {
            return found;
        }
    }
    return nullptr;
}

QRectF inWindow(QQuickItem *item)
{
    return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
}
}

class TestItemMenu : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        Raye::Ui::registerQmlTypes();
    }

    void init()
    {
        m_engine = std::make_unique<QQmlEngine>();
        m_engine->addImportPath(qEnvironmentVariable("RAYE_FILES_BINARY_DIR", QStringLiteral(RAYE_FILES_BINARY_DIR)) + QStringLiteral("/bin"));
        QT_WARNING_PUSH
        QT_WARNING_DISABLE_DEPRECATED
        m_engine->rootContext()->setContextObject(new KLocalizedContext(m_engine.get()));
        QT_WARNING_POP
        QQmlComponent component(m_engine.get());
        component.setData(page, QUrl());
        if (component.isError() && component.errorString().contains(QLatin1String("module \"org.raye.files\" is not installed"))
            && !qEnvironmentVariableIsSet("RAYE_TESTS_STRICT")) {
            QSKIP("the org.raye.files module is not built here");
        }
        m_root.reset(component.create());
        QVERIFY2(m_root, qPrintable(component.errorString()));
        m_window = qobject_cast<QQuickWindow *>(m_root.get());
        QVERIFY(m_window);
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
        m_menu = m_root->property("menu").value<QObject *>();
        QVERIFY(m_menu);
    }

    void cleanup()
    {
        m_root.reset();
        m_engine.reset();
    }

    void staysInTheWindow_data()
    {
        QTest::addColumn<QPointF>("at");
        QTest::newRow("middle") << QPointF(200, 100);
        QTest::newRow("bottom") << QPointF(200, 470);
        QTest::newRow("right") << QPointF(630, 100);
        QTest::newRow("bottom right corner") << QPointF(639, 479);
    }

    void staysInTheWindow()
    {
        QFETCH(QPointF, at);
        open(at);
        const QRectF menu = inWindow(background());
        QVERIFY2(QRectF(0, 0, 640, 480).contains(menu), qPrintable(QStringLiteral("%1,%2 %3x%4").arg(menu.x()).arg(menu.y()).arg(menu.width()).arg(menu.height())));
        QQuickItem *last = entry(m_window->contentItem(), QStringLiteral("Properties"));
        QVERIFY(last);
        QVERIFY(menu.contains(inWindow(last)));
        if (qstrcmp(QTest::currentDataTag(), "middle") == 0) {
            QCOMPARE(menu.topLeft(), at);
        }
    }

    // A window too short for the menu: the wheel brings the last entry in.
    void scrollsInAShortWindow()
    {
        m_window->setHeight(120);
        QTRY_COMPARE(m_window->contentItem()->height(), 120.0);
        open(QPointF(200, 60));
        const QRectF menu = inWindow(background());
        QVERIFY(QRectF(0, 0, 640, 120).contains(menu));
        QQuickItem *last = entry(m_window->contentItem(), QStringLiteral("Properties"));
        QVERIFY(last);
        QVERIFY(!menu.contains(inWindow(last)));
        for (int i = 0; i < 10; ++i) {
            const QPointF at = menu.center();
            QWheelEvent down(at, m_window->mapToGlobal(at), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QGuiApplication::sendEvent(m_window, &down);
        }
        QTRY_VERIFY(inWindow(background()).contains(inWindow(last)));
        QTest::mouseClick(m_window, Qt::LeftButton, {}, inWindow(last).center().toPoint());
        QTRY_VERIFY(!m_menu->property("visible").toBool());
    }

    // An app icon has a filled background: in one colour it is a plain square.
    void backgroundIconKeepsItsColours()
    {
        open(QPointF(20, 20));
        QQuickItem *wallpaper = entry(m_window->contentItem(), QStringLiteral("Set as desktop background"));
        QVERIFY(wallpaper);
        QCOMPARE(wallpaper->property("tintIcon").toBool(), false);
        QQuickItem *copy = entry(m_window->contentItem(), QStringLiteral("Copy as path"));
        QVERIFY(copy);
        QCOMPARE(copy->property("tintIcon").toBool(), true);
    }

private:
    void open(const QPointF &at)
    {
        QVERIFY(QMetaObject::invokeMethod(m_root.get(), "openAt", Q_ARG(QVariant, at.x()), Q_ARG(QVariant, at.y())));
        QTRY_VERIFY(m_menu->property("opened").toBool());
        QTRY_COMPARE(m_menu->property("_slide").toReal(), 0.0);
    }

    QQuickItem *background() const
    {
        return m_menu->property("background").value<QQuickItem *>();
    }

    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QObject> m_root;
    QQuickWindow *m_window = nullptr;
    QObject *m_menu = nullptr;
};

QTEST_MAIN(TestItemMenu)

#include "test_itemmenu.moc"

/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// The QML pages of a window (Home in every tab, This PC, the dialogs) share
// one engine, and it goes with the last of them.

#include "raye/jobs/quickhost.h"
#include "raye/ui/tokens.h"

#include <QApplication>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QTest>

#include <memory>

class RayeQuickHostTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void pagesShareOneEngine();
    void engineGoesWithTheLastPage();
    void anOpenPageFollowsDayAndNight();
};

void RayeQuickHostTest::pagesShareOneEngine()
{
    QQuickWidget *home = Raye::Jobs::quickPage(QStringLiteral("HomePage"));
    QQuickWidget *errors = Raye::Jobs::quickPage(QStringLiteral("ErrorPage"));
    QVERIFY(home->rootObject());
    QVERIFY(errors->rootObject());
    QCOMPARE(home->engine(), errors->engine());
    delete home;
    delete errors;
}

void RayeQuickHostTest::engineGoesWithTheLastPage()
{
    QQuickWidget *first = Raye::Jobs::quickPage(QStringLiteral("HomePage"));
    QQuickWidget *second = Raye::Jobs::quickPage(QStringLiteral("HomePage"));
    QPointer<QQmlEngine> engine = first->engine();
    delete first;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(engine);
    QVERIFY(second->rootObject());
    delete second;
    QTRY_VERIFY(!engine);

    // and the next page has an engine of its own again
    QQuickWidget *again = Raye::Jobs::quickPage(QStringLiteral("HomePage"));
    QVERIFY(again->rootObject());
    delete again;
}

// The pages are see-through by day: what is behind them changes with them,
// or Home is grey until Files is opened again.
void RayeQuickHostTest::anOpenPageFollowsDayAndNight()
{
    using Raye::Ui::TokenSet;
    const QPalette before = QApplication::palette();
    QApplication::setPalette(TokenSet::table(true).palette());
    std::unique_ptr<QQuickWidget> page(Raye::Jobs::quickPage(QStringLiteral("HomePage"), {}, nullptr, "bgLayerSolid"));
    const QColor night = TokenSet::table(true).color(TokenSet::bgLayerSolid);
    const QColor day = TokenSet::table(false).color(TokenSet::bgLayerSolid);
    QTRY_COMPARE(page->quickWindow()->color(), night);
    QApplication::setPalette(TokenSet::table(false).palette());
    QTRY_COMPARE(page->quickWindow()->color(), day);
    QApplication::setPalette(before);
}

QTEST_MAIN(RayeQuickHostTest)

#include "test_quickhost.moc"

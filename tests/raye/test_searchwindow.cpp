/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// The search box in a real window. Typing searches 300 ms after a key and
// the focus stays in the box, so the next letters go on the words (forum
// report 2026-12-18: one letter, then the box lost the focus and the top of
// the tab moved). Dolphin's own search bar, which the box replaces, never
// slides in above the files, and Ctrl+F goes to the box, which alone owns
// the search keys.

#include "dolphinmainwindow.h"
#include "dolphinviewcontainer.h"
#include "search/searchbox.h"
#include "views/dolphinview.h"
#include "ui/motion.h"

#include <KActionCollection>
#include <KStandardAction>

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class RayeSearchWindowTest : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
        static QTemporaryDir home;
        qputenv("HOME", home.path().toLocal8Bit());
        qunsetenv("XDG_CONFIG_HOME");
        qunsetenv("XDG_DATA_HOME");
        qunsetenv("XDG_CACHE_HOME");
        QStandardPaths::setTestModeEnabled(true);
    }

private Q_SLOTS:
    void initTestCase();
    void typingKeepsFocus();
    void clearingKeepsFocus();
    void findGoesToBox();
    void searchKeysOnBoxOnly();

private:
    bool openWindow(DolphinMainWindow &window);
    static QString focusName();
    QTemporaryDir m_tree;
};

void RayeSearchWindowTest::initTestCase()
{
    Raye::Ui::Motion::setSpeedFactor(0);
    QVERIFY(m_tree.isValid());
    for (const QString &name : {QStringLiteral("report one.txt"), QStringLiteral("recipe.txt"), QStringLiteral("other.txt")}) {
        QFile file(m_tree.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
    }
}

bool RayeSearchWindowTest::openWindow(DolphinMainWindow &window)
{
    window.openDirectories({QUrl::fromLocalFile(m_tree.path())}, false);
    window.show();
    static_cast<QWidget &>(window).activateWindow();
    return QTest::qWaitForWindowActive(&window);
}

QString RayeSearchWindowTest::focusName()
{
    QWidget *w = QApplication::focusWidget();
    return w ? QString::fromLatin1(w->metaObject()->className()) + QLatin1Char(' ') + w->objectName() : QStringLiteral("nothing");
}

void RayeSearchWindowTest::typingKeepsFocus()
{
    DolphinMainWindow window;
    QVERIFY(openWindow(window));
    auto *box = window.findChild<Raye::Search::SearchBox *>();
    QVERIFY(box);
    QLineEdit *edit = box->lineEdit();
    DolphinViewContainer *container = window.activeViewContainer();

    edit->setFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(edit->hasFocus());
    QTest::keyClick(edit, Qt::Key_X);
    QTRY_VERIFY(isSearchUrl(container->url()));
    // The view asked for the focus on the next turn of the event loop.
    QTest::qWait(200);
    QVERIFY2(edit->hasFocus(), qPrintable(QStringLiteral("focus went to ") + focusName()));
    QVERIFY(!container->isSearchBarVisible());

    QTest::keyClick(edit, Qt::Key_K);
    QCOMPARE(edit->text(), QStringLiteral("xk"));
    QTest::qWait(500);
    QVERIFY(edit->hasFocus());
    QVERIFY(container->url().toString().contains(QLatin1String("xk")));
    QVERIFY(!container->isSearchBarVisible());
    // The tab still names the search, from the URL.
    QVERIFY2(container->caption().contains(QLatin1String("xk")), qPrintable(container->caption()));
}

void RayeSearchWindowTest::clearingKeepsFocus()
{
    DolphinMainWindow window;
    QVERIFY(openWindow(window));
    auto *box = window.findChild<Raye::Search::SearchBox *>();
    QVERIFY(box);
    QLineEdit *edit = box->lineEdit();
    DolphinViewContainer *container = window.activeViewContainer();

    edit->setFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(edit->hasFocus());
    QTest::keyClicks(edit, QStringLiteral("rec"));
    box->searchNow();
    QTRY_VERIFY(isSearchUrl(container->url()));
    edit->setFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(edit->hasFocus());

    // Erasing the words goes back to the folder; the box keeps the focus
    // for the next words.
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(edit, Qt::Key_Backspace);
    }
    QTRY_VERIFY(!isSearchUrl(container->url()));
    QCOMPARE(container->url().adjusted(QUrl::StripTrailingSlash), QUrl::fromLocalFile(m_tree.path()));
    QTest::qWait(200);
    QVERIFY2(edit->hasFocus(), qPrintable(QStringLiteral("focus went to ") + focusName()));
}

void RayeSearchWindowTest::findGoesToBox()
{
    DolphinMainWindow window;
    QVERIFY(openWindow(window));
    auto *box = window.findChild<Raye::Search::SearchBox *>();
    QVERIFY(box);
    // No recent searches: they would drop down and take the focus.
    box->clearRecentSearches();
    QAction *find = window.actionCollection()->action(KStandardAction::name(KStandardAction::Find));
    QVERIFY(find);
    window.activeViewContainer()->view()->setFocus();
    find->trigger();
    QTRY_VERIFY(box->lineEdit()->hasFocus());
    QVERIFY(!window.activeViewContainer()->isSearchBarVisible());
}

// Ctrl+F on two actions made Qt say "The key sequence 'Ctrl+F' is
// ambiguous" and do nothing.
void RayeSearchWindowTest::searchKeysOnBoxOnly()
{
    DolphinMainWindow window;
    const QList<QAction *> actions = window.actionCollection()->actions();
    for (const QKeySequence &key : {QKeySequence(Qt::CTRL | Qt::Key_E), QKeySequence(Qt::CTRL | Qt::Key_F), QKeySequence(Qt::Key_F3)}) {
        QStringList owners;
        for (QAction *action : actions) {
            if (action->shortcuts().contains(key)) {
                owners.append(action->objectName());
            }
        }
        QVERIFY2(owners == QStringList{QStringLiteral("raye_focus_search")},
                 qPrintable(key.toString() + QLatin1String(": ") + owners.join(QLatin1String(", "))));
    }
}

QTEST_MAIN(RayeSearchWindowTest)

#include "test_searchwindow.moc"

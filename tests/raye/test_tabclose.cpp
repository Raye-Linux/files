/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// Closing tabs in a real window (forum report 2026-12-19: the X of a tab
// shrank it, then it came back). The strip draws its own close buttons, so
// it is not "closable" for Qt, and QTabWidget then passes on none of its
// close requests. The X, a middle click and the tab's menu all ask that way.

#include "dolphinmainwindow.h"
#include "dolphintabpage.h"
#include "dolphintabwidget.h"
#include "dolphinviewcontainer.h"
#include "ui/motion.h"
#include "views/dolphinview.h"
#include "viewdefaults/viewdefaults.h"
#include "views/viewproperties.h"

#include <KActionCollection>
#include <KIconLoader>
#include <KUrlNavigator>

#include <QAbstractButton>
#include <QAction>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QMenu>
#include <QPointer>
#include <QStandardPaths>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

class RayeTabCloseTest : public QObject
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
    void initTestCase()
    {
        Raye::Ui::Motion::setSpeedFactor(0);
        QVERIFY(m_dir.isValid());
    }

    void closeButtonClosesItsTab()
    {
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 3);
        QVERIFY(tabs);
        QWidget *kept = tabs->widget(0);
        auto *button = qobject_cast<QAbstractButton *>(tabs->tabBar()->tabButton(1, QTabBar::RightSide));
        QVERIFY(button);
        button->click();
        QTRY_COMPARE(tabs->count(), 2);
        QTest::qWait(100);
        QCOMPARE(tabs->count(), 2); // one request closes one tab
        QCOMPARE(tabs->widget(0), kept);
    }

    // Dolphin's own address bar is never shown: one for the window is what
    // its actions need, not one more for each tab.
    void tabsHaveNoHiddenAddressBar()
    {
        DolphinMainWindow window;
        QVERIFY(open(window, 3));
        int bars = 0;
        const auto widgets = QApplication::allWidgets();
        for (QWidget *widget : widgets) {
            bars += qobject_cast<KUrlNavigator *>(widget) != nullptr;
        }
        QCOMPARE(bars, 0);
    }

    // Two actions with one key: Qt calls it ambiguous and the key does
    // nothing (Ctrl+L, Alt+D and F4 of the address bar, F10).
    void noKeyBelongsToTwoActions()
    {
        DolphinMainWindow window;
        QVERIFY(open(window, 1));
        QHash<QKeySequence, QStringList> owners;
        QSet<QAction *> actions;
        for (QAction *action : window.findChildren<QAction *>() + window.actionCollection()->actions()) {
            actions << action;
        }
        for (QAction *action : actions) {
            // Dolphin switches delete_shortcut off while movetotrash is on.
            if (action->objectName() == QLatin1String("delete_shortcut") || action->associatedObjects().isEmpty() || action->shortcutContext() != Qt::WindowShortcut) {
                continue;
            }
            const auto keys = action->shortcuts();
            for (const QKeySequence &key : keys) {
                owners[key] << action->objectName();
            }
        }
        QStringList doubled;
        for (auto it = owners.cbegin(); it != owners.cend(); ++it) {
            if (it.value().size() > 1) {
                doubled << it.key().toString() + QStringLiteral(": ") + it.value().join(QStringLiteral(", "));
            }
        }
        QVERIFY2(doubled.isEmpty(), qPrintable(doubled.join(QStringLiteral("; "))));
    }

    void zoomButtonsComeWithTheirMenu()
    {
        DolphinMainWindow window;
        QVERIFY(open(window, 1));
        QMenu *menu = window.actionCollection()->action(QStringLiteral("view_settings"))->menu();
        QAction *zoom = window.actionCollection()->action(QStringLiteral("zoom"));
        QVERIFY(!menu->actions().contains(zoom));
        for (int i = 0; i < 2; ++i) {
            Q_EMIT menu->aboutToShow();
            QCOMPARE(menu->actions().count(zoom), 1);
            QCOMPARE(menu->actions().indexOf(zoom) + 1, menu->actions().indexOf(window.actionCollection()->action(QStringLiteral("sort"))));
        }
    }

    // Opening and closing the second view, with either side in use.
    void splitViewWorksWithoutABar()
    {
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 2);
        QVERIFY(tabs);
        DolphinTabPage *page = tabs->currentTabPage();
        for (bool primary : {true, false}) {
            page->setSplitViewEnabled(true, WithoutAnimation);
            QVERIFY(page->splitViewEnabled());
            QVERIFY(page->secondaryViewContainer());
            if (primary) {
                page->primaryViewContainer()->setActive(true);
            }
            tabs->activateNextTab();
            tabs->activateNextTab();
            QCOMPARE(tabs->currentTabPage(), page);
            page->setSplitViewEnabled(false, WithoutAnimation);
            QVERIFY(!page->splitViewEnabled());
            QVERIFY(page->activeViewContainer());
        }
        window.activeViewContainer()->setUrl(QUrl::fromLocalFile(QStringLiteral("/usr")));
        QTRY_COMPARE(window.activeViewContainer()->url(), QUrl::fromLocalFile(QStringLiteral("/usr")));
        for (const QString &name : {QStringLiteral("replace_location"), QStringLiteral("editable_location"), QStringLiteral("edit_select_all")}) {
            if (QAction *action = window.actionCollection()->action(name)) {
                action->trigger();
            }
        }
    }

    void theFirstTabsHaveTheirIcon()
    {
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 2);
        QVERIFY(tabs);
        QTRY_VERIFY(!tabs->tabBar()->tabIcon(0).isNull());
        QVERIFY(!tabs->tabBar()->tabIcon(1).isNull());
        QVERIFY(tabs->tabBar()->tabToolTip(0) != tabs->tabBar()->tabToolTip(1));
    }

    // A closed tab's page is deleted a moment later; its title may still
    // change until then (the trash fills or empties, a search starts).
    void titleOfAClosedTabChanges()
    {
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 2);
        QVERIFY(tabs);
        const QString left = tabs->tabText(0);
        QPointer<DolphinViewContainer> closed = tabs->tabPageAt(1)->activeViewContainer();
        tabs->closeTab(1);
        QCOMPARE(tabs->count(), 1);
        QVERIFY(closed);
        Q_EMIT closed->captionChanged();
        QCOMPARE(tabs->tabText(0), left);
    }

    void middleClickClosesTheTab()
    {
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 2);
        QVERIFY(tabs);
        QTest::mouseClick(tabs->tabBar(), Qt::MiddleButton, {}, tabs->tabBar()->tabRect(0).center());
        QTRY_COMPARE(tabs->count(), 1);
    }

    void menuClosesTabs_data()
    {
        QTest::addColumn<QString>("action");
        QTest::addColumn<int>("left");
        QTest::newRow("this one") << QStringLiteral("close_tab") << 3;
        QTest::newRow("the others") << QStringLiteral("close_other_tabs") << 1;
        QTest::newRow("to the right") << QStringLiteral("close_tabs_right") << 2;
    }

    void menuClosesTabs()
    {
        QFETCH(QString, action);
        QFETCH(int, left);
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 4);
        QVERIFY(tabs);
        QTabBar *bar = tabs->tabBar();
        bool found = false;
        // the menu may run its own event loop
        QTimer::singleShot(200, this, [&] {
            const auto widgets = QApplication::allWidgets();
            for (QWidget *widget : widgets) {
                auto *menu = qobject_cast<QMenu *>(widget);
                if (!menu || !menu->isVisible())
                    continue;
                const auto actions = menu->actions();
                for (QAction *a : actions) {
                    if (a->objectName() == action) {
                        found = true;
                        a->trigger();
                    }
                }
                menu->close();
            }
        });
        const QPoint at = bar->tabRect(1).center();
        QContextMenuEvent event(QContextMenuEvent::Mouse, at, bar->mapToGlobal(at));
        QApplication::sendEvent(bar, &event);
        QTRY_VERIFY(found);
        QTRY_COMPARE(tabs->count(), left);
    }

    // Behind Home, Gallery and This PC sits a folder view. It listed the home
    // folder and started a preview helper for each folder in it, unseen, at
    // every start of Files: it lists once the page is left.
    void theViewBehindAPageListsNothingUntilItIsShown()
    {
        QFile file(QDir::homePath() + QStringLiteral("/behind-home.txt"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 1);
        QVERIFY(tabs);
        tabs->openNewActivatedTab(QUrl(QStringLiteral("raye:home")));
        DolphinViewContainer *container = tabs->currentTabPage()->activeViewContainer();
        QVERIFY(container->isShowingPage());
        QTest::qWait(800);
        QCOMPARE(container->view()->itemsCount(), 0);

        // the very folder it stands on: nothing else would load it
        container->setUrl(QUrl::fromLocalFile(QDir::homePath()));
        QVERIFY(!container->isShowingPage());
        QTRY_VERIFY(container->view()->itemsCount() > 0);
    }

    // The colors of the window change before the icon set does.
    void iconsFollowTheIconSet()
    {
        DolphinMainWindow window;
        DolphinTabWidget *tabs = open(window, 1);
        QVERIFY(tabs);
        struct Paints : QObject {
            int count = 0;
            bool eventFilter(QObject *, QEvent *event) override
            {
                count += event->type() == QEvent::Paint;
                return false;
            }
        } paints;
        tabs->tabBar()->installEventFilter(&paints);
        QTest::qWait(300);
        paints.count = 0;
        Q_EMIT KIconLoader::global()->iconLoaderSettingsChanged();
        QTRY_VERIFY(paints.count > 0);
    }

    // All folders share one set of properties. Pictures shows icons and
    // Downloads groups by date on top of it: a visit there, or a change made
    // there, must not hand those to every other folder.
    void placeDefaultsStayInTheirPlace()
    {
        const QUrl documents = QUrl::fromLocalFile(m_dir.path());
        const QUrl pictures = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
        const QUrl downloads = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        QVERIFY(QDir().mkpath(pictures.toLocalFile()) && QDir().mkpath(downloads.toLocalFile()));
        QVERIFY(ViewProperties(pictures).viewMode() == DolphinView::IconsView);
        QVERIFY(ViewProperties(documents).viewMode() == DolphinView::DetailsView);
        {
            ViewProperties props(pictures);
            props.setHiddenFilesShown(true);
        }
        QVERIFY(ViewProperties(documents).hiddenFilesShown());
        QCOMPARE(ViewProperties(documents).viewMode(), DolphinView::DetailsView);
        QCOMPARE(ViewProperties(pictures).viewMode(), DolphinView::IconsView);
        {
            ViewProperties props(downloads);
            QVERIFY(props.groupedSorting());
            props.setHiddenFilesShown(false);
        }
        QVERIFY(!ViewProperties(documents).hiddenFilesShown());
        QVERIFY(!ViewProperties(documents).groupedSorting());
        QCOMPARE(ViewProperties(documents).sortRole(), QByteArray("text"));
        QCOMPARE(ViewProperties(documents).sortOrder(), Qt::AscendingOrder);
        QVERIFY(ViewProperties(downloads).groupedSorting());
        { // a view chosen by hand is still the view of all folders
            ViewProperties props(documents);
            props.setRayeViewMode(int(Raye::ViewDefaults::Mode::List));
        }
        QCOMPARE(ViewProperties(documents).rayeViewMode(), int(Raye::ViewDefaults::Mode::List));
        {
            ViewProperties props(downloads);
            props.setHiddenFilesShown(true);
        }
        QCOMPARE(ViewProperties(documents).rayeViewMode(), int(Raye::ViewDefaults::Mode::List));
    }

    // "Apply to all folders" in Pictures hands its icons on, although they look
    // like the default of that place; and a saved object still says what the
    // window shows, because the dialog reads it again at the next Apply.
    void placeViewCanBeHandedOnPurpose()
    {
        const QUrl documents = QUrl::fromLocalFile(m_dir.path());
        const QUrl pictures = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
        QVERIFY(QDir().mkpath(pictures.toLocalFile()));
        ViewProperties(documents).setRayeViewMode(int(Raye::ViewDefaults::Mode::Details));
        QCOMPARE(ViewProperties(documents).viewMode(), DolphinView::DetailsView);

        ViewProperties shown(pictures);
        shown.setAutoSaveEnabled(false);
        shown.setHiddenFilesShown(!shown.hiddenFilesShown());
        shown.save();
        QCOMPARE(shown.viewMode(), DolphinView::IconsView);
        QCOMPARE(ViewProperties(documents).viewMode(), DolphinView::DetailsView);

        {
            ViewProperties all(pictures);
            all.setDirProperties(shown);
            all.save();
        }
        QCOMPARE(ViewProperties(documents).viewMode(), DolphinView::IconsView);
        ViewProperties(documents).setRayeViewMode(int(Raye::ViewDefaults::Mode::Details));
    }

private:
    DolphinTabWidget *open(DolphinMainWindow &window, int count)
    {
        QList<QUrl> urls;
        for (int i = 0; i < count; ++i) {
            const QString name = QString::number(i);
            QDir(m_dir.path()).mkpath(name);
            urls << QUrl::fromLocalFile(m_dir.filePath(name));
        }
        window.openDirectories(urls, false);
        window.show();
        auto *tabs = window.findChild<DolphinTabWidget *>();
        return tabs && QTest::qWaitForWindowExposed(&window) && tabs->count() == count ? tabs : nullptr;
    }

    QTemporaryDir m_dir;
};

QTEST_MAIN(RayeTabCloseTest)

#include "test_tabclose.moc"

/*
 * SPDX-FileCopyrightText: 2011 Peter Penz <peter.penz19@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "kitemviews/kfileitemlistview.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "testdir.h"

#include <KDirLister>
#include <KIconLoader>

#include <QGraphicsView>
#include <QIcon>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class KFileItemListViewTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();
    void testGroupedItemChanges();
    void testIconsFollowTheIconTheme_data();
    void testIconsFollowTheIconTheme();

private:
    KFileItemListView *m_listView;
    KFileItemModel *m_model;
    TestDir *m_testDir;
    QGraphicsView *m_graphicsView;
};

void KFileItemListViewTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
}

void KFileItemListViewTest::init()
{
    qRegisterMetaType<KItemRangeList>("KItemRangeList");
    qRegisterMetaType<KFileItemList>("KFileItemList");

    m_testDir = new TestDir();
    m_model = new KFileItemModel();
    m_model->m_dirLister->setAutoUpdate(false);

    m_listView = new KFileItemListView();
    m_listView->onModelChanged(m_model, nullptr);

    m_graphicsView = new QGraphicsView();
    m_graphicsView->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_graphicsView));
}

void KFileItemListViewTest::cleanup()
{
    delete m_graphicsView;
    m_graphicsView = nullptr;

    delete m_listView;
    m_listView = nullptr;

    delete m_model;
    m_model = nullptr;

    delete m_testDir;
    m_testDir = nullptr;
}

/**
 * If grouping is enabled, the group headers must be updated
 * when items have been inserted or removed. This updating
 * may only be done after all multiple ranges have been inserted
 * or removed and not after each individual range (see description
 * in #ifndef QT_NO_DEBUG-block of KItemListView::slotItemsInserted()
 * and KItemListView::slotItemsRemoved()). This test inserts and
 * removes multiple ranges and will trigger the Q_ASSERT in the
 * ifndef QT_NO_DEBUG-block in case if a group-header will be updated
 * too early.
 */
void KFileItemListViewTest::testGroupedItemChanges()
{
    QSignalSpy itemsInsertedSpy(m_model, &KFileItemModel::itemsInserted);
    QVERIFY(itemsInsertedSpy.isValid());
    QSignalSpy itemsRemovedSpy(m_model, &KFileItemModel::itemsRemoved);
    QVERIFY(itemsRemovedSpy.isValid());

    m_model->setGroupedSorting(true);

    m_testDir->createFiles({"1", "3", "5"});
    m_model->loadDirectory(m_testDir->url());
    QVERIFY(itemsInsertedSpy.wait());
    QCOMPARE(m_model->count(), 3);

    m_testDir->createFiles({"2", "4"});
    m_model->m_dirLister->updateDirectory(m_testDir->url());
    QVERIFY(itemsInsertedSpy.wait());
    QCOMPARE(m_model->count(), 5);

    m_testDir->removeFiles({"1", "3", "5"});
    m_model->m_dirLister->updateDirectory(m_testDir->url());
    QVERIFY(itemsRemovedSpy.wait());
    QCOMPARE(m_model->count(), 2);
}

void KFileItemListViewTest::testIconsFollowTheIconTheme_data()
{
    QTest::addColumn<KStandardItemListView::ItemLayout>("layout");
    QTest::newRow("details") << KStandardItemListView::DetailsLayout;
    QTest::newRow("icons") << KStandardItemListView::IconsLayout;
    QTest::newRow("compact") << KStandardItemListView::CompactLayout;
}

/**
 * Dark mode comes with other icons. The colors of the window may change
 * first: the icons drawn in between must not stay.
 */
void KFileItemListViewTest::testIconsFollowTheIconTheme()
{
    QFETCH(KStandardItemListView::ItemLayout, layout);

    // two themes where every icon is a plain square
    QTemporaryDir themes;
    const QList<std::pair<QString, QColor>> colors{{QStringLiteral("day"), Qt::red}, {QStringLiteral("night"), Qt::green}};
    for (const auto &[theme, color] : colors) {
        const QString folder = themes.filePath(theme);
        QVERIFY(QDir().mkpath(folder + QStringLiteral("/all")));
        QFile index(folder + QStringLiteral("/index.theme"));
        QVERIFY(index.open(QIODevice::WriteOnly));
        index.write("[Icon Theme]\nName=Test\nDirectories=all\n[all]\nSize=16\nType=Scalable\nMinSize=1\nMaxSize=512\n");
        QImage square(16, 16, QImage::Format_ARGB32);
        square.fill(color);
        for (const char *name : {"folder", "inode-directory", "unknown", "text-plain", "application-octet-stream"}) {
            QVERIFY(square.save(folder + QStringLiteral("/all/") + QLatin1String(name) + QStringLiteral(".png")));
        }
    }
    const QStringList pathsBefore = QIcon::themeSearchPaths();
    const QString themeBefore = QIcon::themeName();
    QIcon::setThemeSearchPaths({themes.path()});
    QIcon::setThemeName(QStringLiteral("day"));

    auto model = new KFileItemModel();
    auto view = new KFileItemListView();
    view->setItemLayout(layout);
    auto controller = new KItemListController(model, view);
    KItemListContainer container(controller);
    controller->setParent(&container);
    model->setParent(&container);
    container.resize(400, 200);
    container.show();
    QVERIFY(QTest::qWaitForWindowExposed(&container));

    for (int i = 0; i < 60; ++i) {
        m_testDir->createDir(QStringLiteral("folder%1").arg(i));
    }
    QSignalSpy loaded(model, &KFileItemModel::directoryLoadingCompleted);
    QSignalSpy inserted(model, &KFileItemModel::itemsInserted);
    model->loadDirectory(m_testDir->url());
    QVERIFY(loaded.wait());

    const auto drawn = [&container](const QColor &color) {
        const QImage image = container.grab().toImage();
        int count = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                count += image.pixelColor(x, y) == color;
            }
        }
        return count;
    };
    QTRY_VERIFY(drawn(Qt::red) > 100);
    controller->selectionManager()->setSelected(3, 2);
    view->setScrollOffset(40);
    const int insertedBefore = inserted.count();

    // to the night and back, several times
    for (int i = 0; i < 3; ++i) {
        for (const auto &[theme, color] : {colors.at(1), colors.at(0)}) {
            const QColor old = color == QColor(Qt::red) ? QColor(Qt::green) : QColor(Qt::red);
            // the colors change, everything is drawn once more with the old icons
            QPalette palette = container.palette();
            palette.setColor(QPalette::Window, i % 2 ? Qt::white : Qt::black);
            container.setPalette(palette);
            QCOMPARE_GT(drawn(old), 100);
            QIcon::setThemeName(theme);
            Q_EMIT KIconLoader::global()->iconLoaderSettingsChanged();
            QTRY_COMPARE(drawn(old), 0);
            QCOMPARE_GT(drawn(color), 100);
        }
    }

    // the place and the choice of the person stay, the folder is not read again
    QCOMPARE(controller->selectionManager()->selectedItems().count(), 2);
    QCOMPARE(view->scrollOffset(), 40.0);
    QCOMPARE(inserted.count(), insertedBefore);

    QIcon::setThemeName(themeBefore);
    QIcon::setThemeSearchPaths(pathsBefore);
}

QTEST_MAIN(KFileItemListViewTest)

#include "kfileitemlistviewtest.moc"

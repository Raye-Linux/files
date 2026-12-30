/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// What Files says when a drive or a folder does not open: a Windows drive
// that Windows did not close gets one clear sentence, and no sentence is
// said twice.

#include "locations/driveerrors.h"

#include <KIO/Global>
#include <KIO/Job>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Raye::Locations;

class DriveErrorsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void windowsDidNotClose_data()
    {
        QTest::addColumn<QByteArray>("reason");
        QTest::addColumn<QString>("words");
        const QString closed = QStringLiteral("Start Windows once and choose Restart");
        QTest::newRow("hibernated") << QByteArray("hibernated\n") << closed;
        QTest::newRow("journal open") << QByteArray("unclean\n") << closed;
        QTest::newRow("dirty mark") << QByteArray("dirty\n") << QStringLiteral("not closed properly");
        QTest::newRow("no clear answer") << QByteArray("unreadable\n") << QStringLiteral("could not be read safely");
        QTest::newRow("unknown word") << QByteArray("tomorrow\n") << QStringLiteral("bad superblock");
        QTest::newRow("no reason") << QByteArray() << QStringLiteral("bad superblock");
    }

    void windowsDidNotClose()
    {
        QFETCH(QByteArray, reason);
        QFETCH(QString, words);
        QTemporaryDir dir;
        if (!reason.isEmpty()) {
            QFile f(dir.filePath(QStringLiteral("sdb2")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(reason);
        }
        const QString detail = QStringLiteral("wrong fs type, bad option, bad superblock on /dev/sdb2");
        const QString said = driveError(QStringLiteral("/dev/sdb2"), detail, dir.path());
        QVERIFY2(said.contains(words), qPrintable(said));
        // another drive's reason is not this one's
        QCOMPARE(driveError(QStringLiteral("/dev/sdb3"), detail, dir.path()), detail);
    }

    void withoutAnyDetail()
    {
        QCOMPARE(driveError(QString(), QString(), QStringLiteral("/nowhere")), QStringLiteral("This drive could not be opened."));
    }

    void saidOnce()
    {
        const int error = KIO::ERR_CANNOT_ENTER_DIRECTORY;
        const QString path = QStringLiteral("/mnt/files2");
        const QString once = KIO::buildErrorString(error, path);
        const QString twice = KIO::buildErrorString(error, once);
        QCOMPARE(jobErrorOnce(error, once, twice), once);
        QCOMPARE(jobErrorOnce(error, path, once), once);
        QCOMPARE(jobErrorOnce(KIO::ERR_UNKNOWN, path, QStringLiteral("x")), QStringLiteral("x"));
    }
};

QTEST_GUILESS_MAIN(DriveErrorsTest)

#include "test_driveerrors.moc"

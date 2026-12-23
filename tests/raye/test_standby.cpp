// SPDX-FileCopyrightText: 2026 techoraye
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Files stays in memory after its last window closes: who may, and for how long.

#include "raye/window/standby.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Raye::Window;

class RayeStandbyTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void onlyPcsWithEightGigabytes()
    {
        QVERIFY(!Standby::enoughMemory(3937408)); // 4 GB
        QVERIFY(!Standby::enoughMemory(6000000)); // 6 GB
        QVERIFY(Standby::enoughMemory(7600000)); // 8 GB, part of it for the graphics
        QVERIFY(Standby::enoughMemory(16300000));
    }

    void leavesWhenMemoryGetsShort()
    {
        QVERIFY(Standby::memoryShort(8000000, 900000)); // under 1 GiB free
        QVERIFY(Standby::memoryShort(32000000, 3000000)); // under an eighth
        QVERIFY(!Standby::memoryShort(8000000, 2000000));
    }

    void onlyAPlainLaunchIsHandedOver()
    {
        QVERIFY(Standby::isPlainLaunch({}));
        QVERIFY(Standby::isPlainLaunch({QStringLiteral("/home/x/Downloads"), QStringLiteral("smb://nas/share")}));
        QVERIFY(!Standby::isPlainLaunch({QStringLiteral("--daemon")}));
        QVERIFY(!Standby::isPlainLaunch({QStringLiteral("--select"), QStringLiteral("/tmp/a")}));
    }

    void anUpdateChangesTheStamp()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("dolphin"));
        const auto write = [&file](const QByteArray &data) {
            QFile::remove(file);
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(data);
        };
        write("old");
        const QByteArray before = Standby::stamp({file});
        QCOMPARE(Standby::stamp({file}), before);
        write("the new one");
        QVERIFY(Standby::stamp({file}) != before);
        QFile::remove(file);
        QVERIFY(Standby::stamp({file}) != before);
    }

    void neverHoldsADiskThatCanBeEjected()
    {
        QVERIFY(Standby::isEjectablePath(QStringLiteral("/media/x/STICK/photos")));
        QVERIFY(Standby::isEjectablePath(QStringLiteral("/run/media/x/STICK")));
        QVERIFY(Standby::isEjectablePath(QStringLiteral("/mnt/nas/file.txt")));
        QVERIFY(Standby::isEjectablePath(QStringLiteral("/run/user/1000/kio-fuse-abc/smb/nas/f")));
        QVERIFY(!Standby::isEjectablePath(QStringLiteral("/home/x/media/")));
        QVERIFY(!Standby::isEjectablePath(QStringLiteral("/usr/share/icons")));
    }

    void goesAfterItsTime()
    {
        Standby standby([](const QStringList &) {}, QStringLiteral("org.raye.Files.StandbyTest"));
        standby.setLifetime(100);
        standby.setMinimumMemory(0);
        QSignalSpy left(&standby, &Standby::left);
        if (!standby.enter()) {
            QSKIP("no session bus");
        }
        QVERIFY(standby.isWaiting());
        QVERIFY(left.wait(2000));
        QVERIFY(!standby.isWaiting());
    }

    void opensTheWindowItIsAskedFor()
    {
        QStringList opened;
        Standby standby(
            [&opened](const QStringList &args) {
                opened = args;
            },
            QStringLiteral("org.raye.Files.StandbyTest"));
        standby.setMinimumMemory(0);
        if (!standby.enter()) {
            QSKIP("no session bus");
        }
        QVERIFY(standby.Open({QStringLiteral("/tmp")}, QString()));
        QCOMPARE(opened, QStringList{QStringLiteral("/tmp")});
        QVERIFY(!standby.isWaiting());
    }

    void aSmallPcNeverStays()
    {
        Standby standby([](const QStringList &) {}, QStringLiteral("org.raye.Files.StandbyTest"));
        standby.setMinimumMemory(quint64(1) << 40);
        QVERIFY(!standby.enter());
        QVERIFY(!standby.isWaiting());
    }
};

QTEST_MAIN(RayeStandbyTest)

#include "test_standby.moc"

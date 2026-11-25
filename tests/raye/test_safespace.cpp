/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// Asking how full a drive is must never hold the window: a share that does
// not answer, or one kept in fstab as an automount that has not mounted yet,
// reads as unavailable at once (explorer opened up to 15 s late, 2026-11-22).

#include "locations/safespace.h"
#include "pages/thispcmodel.h"

#include <KLocalizedString>

#include <QElapsedTimer>
#include <QTest>
#include <QThread>

#include <atomic>

using namespace Raye::Locations;

namespace
{
// / on ext4, the NAS automount of the laptop (placeholder only), a stick
const QByteArray automountOnly =
    "25 1 8:2 / / rw - ext4 /dev/sda2 rw\n"
    "60 25 0:50 / /mnt/nas rw,relatime shared:30 - autofs systemd-1 rw,fd=45,pgrp=1,timeout=0,minproto=5,maxproto=5,direct\n"
    "61 25 8:17 / /media/ann/USB\\040STICK rw - vfat /dev/sdb1 rw\n";
// the same, once the share was reached: the share is stacked over the placeholder
const QByteArray automountMounted = automountOnly + "70 60 0:60 / /mnt/nas rw - cifs //10.255.255.1/share rw,vers=3.1.1\n";
}

class SafeSpaceTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        setMountInfoReader({});
        setSpaceProbe({});
        forgetSpaceAnswers();
    }
    void cleanup()
    {
        init();
    }

    void kindsComeFromMountinfoText()
    {
        QCOMPARE(mountKindOf(QStringLiteral("/home/ann"), automountOnly), MountKind::Local);
        QCOMPARE(mountKindOf(QStringLiteral("/mnt/nas"), automountOnly), MountKind::Automount);
        QCOMPARE(mountKindOf(QStringLiteral("/mnt/nas/photos/2024"), automountOnly), MountKind::Automount);
        QCOMPARE(mountKindOf(QStringLiteral("/mnt/nas"), automountMounted), MountKind::Remote);
        QCOMPARE(mountKindOf(QStringLiteral("/mnt/nasty"), automountMounted), MountKind::Local);
        QCOMPARE(mountKindOf(QStringLiteral("/media/ann/USB STICK"), automountOnly), MountKind::Local);
    }

    void anAutomountThatIsNotMountedIsNeverAsked()
    {
        setMountInfoReader([] {
            return automountOnly;
        });
        std::atomic<int> asked{0};
        setSpaceProbe([&asked](const QString &) {
            ++asked;
            return SpaceInfo{};
        });
        QElapsedTimer t;
        t.start();
        const SpaceInfo s = readSpace(QStringLiteral("/mnt/nas"));
        QVERIFY(s.unavailable);
        QCOMPARE(asked.load(), 0); // asking would have mounted it
        QVERIFY2(t.elapsed() < 100, "an automount placeholder took time");
    }

    void aShareThatDoesNotAnswerReadsAsUnavailableAtOnce()
    {
        setMountInfoReader([] {
            return automountMounted;
        });
        std::atomic<int> asked{0};
        std::atomic<bool> release{false};
        setSpaceProbe([&](const QString &) {
            ++asked;
            while (!release) {
                QThread::msleep(10);
            }
            SpaceInfo s;
            s.total = 100;
            s.free = 40;
            return s;
        });
        QElapsedTimer t;
        t.start();
        QVERIFY(readSpace(QStringLiteral("/mnt/nas"), 120).unavailable);
        QVERIFY2(t.elapsed() < 1000, "a share that does not answer held the caller");
        // asked again while the first question is out: no second question, no wait
        t.restart();
        QVERIFY(readSpace(QStringLiteral("/mnt/nas"), 120).unavailable);
        QVERIFY2(t.elapsed() < 100, "a second look waited for the same share");
        QCOMPARE(asked.load(), 1);
        // the late answer is kept for the next look
        release = true;
        QTRY_VERIFY_WITH_TIMEOUT(!readSpace(QStringLiteral("/mnt/nas"), 0).unavailable, 3000);
        const SpaceInfo s = readSpace(QStringLiteral("/mnt/nas"), 0);
        QCOMPARE(s.total, qint64(100));
        QCOMPARE(s.free, qint64(40));
        QCOMPARE(asked.load(), 1);
    }

    void aShareThatAnswersFastIsShown()
    {
        setMountInfoReader([] {
            return automountMounted;
        });
        setSpaceProbe([](const QString &) {
            SpaceInfo s;
            s.total = 1000;
            s.free = 250;
            return s;
        });
        const SpaceInfo s = readSpace(QStringLiteral("/mnt/nas"), 1000);
        QVERIFY(!s.unavailable);
        QCOMPARE(s.total, qint64(1000));
    }

    void aLocalDriveIsAskedDirectly()
    {
        setMountInfoReader([] {
            return automountOnly;
        });
        setSpaceProbe([](const QString &path) {
            SpaceInfo s;
            s.total = path == QLatin1String("/") ? 500 : 5;
            s.free = 1;
            return s;
        });
        QCOMPARE(readSpace(QStringLiteral("/")).total, qint64(500));
    }

    void thisPcSaysUnavailableAndStaysQuick()
    {
        setMountInfoReader([] {
            return automountOnly;
        });
        setSpaceProbe([](const QString &) {
            QTest::qWait(3000); // would be the 15 s of the real share
            return SpaceInfo{};
        });
        const auto drives = [] {
            return QList<Raye::Locations::Drive>{
                {QStringLiteral("/mnt/nas"), QStringLiteral("NAS"), QStringLiteral("drive-harddisk"), false},
            };
        };
        QElapsedTimer t;
        t.start();
        Raye::Pages::ThisPcModel model(drives, {}, nullptr);
        QVERIFY2(t.elapsed() < 500, "This PC waited for the share");
        QCOMPARE(model.rowCount(), 1);
        const QString text = model.data(model.index(0, 0), Raye::Pages::ThisPcModel::SpaceRole).toString();
        QCOMPARE(text, i18nc("@info a network drive that does not answer", "Unavailable"));
    }
};

QTEST_GUILESS_MAIN(SafeSpaceTest)
#include "test_safespace.moc"

/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "dolphin_export.h"

#include <QByteArray>
#include <QEventLoopLocker>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <memory>

namespace Raye::Window
{

// After its last window is closed, Files stays in memory for a while and shows
// the next window itself. Only on a PC with 8 GB or more; never with a disk
// that can be ejected in its hands; gone when memory gets short, when it was
// updated, or after ten minutes.
class DOLPHIN_EXPORT Standby : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.raye.Files.Standby")

public:
    static const QString Service;
    using Opener = std::function<void(const QStringList &args)>;

    explicit Standby(Opener opener, const QString &service = Service, QObject *parent = nullptr);
    ~Standby() override;

    // Starts waiting for the next launch. False: not here, Files quits as usual.
    bool enter();
    void leave();
    bool isWaiting() const;

    void setLifetime(int milliseconds);
    void setMinimumMemory(quint64 kibibytes);

    // Before the application is made: asks a waiting Files to show the window.
    static bool handOver(int &argc, char **argv);

    static bool enoughMemory(quint64 totalKiB);
    static bool memoryShort(quint64 totalKiB, quint64 availableKiB);
    static bool isPlainLaunch(const QStringList &args);
    static bool isEjectablePath(const QString &path);
    static QByteArray stamp(const QStringList &files);

public Q_SLOTS:
    Q_SCRIPTABLE bool Open(const QStringList &args, const QString &activationToken);

Q_SIGNALS:
    void left();

private:
    bool mayStay() const;

    Opener m_opener;
    QString m_service;
    QStringList m_files;
    QByteArray m_stamp;
    quint64 m_minimumKiB;
    QTimer m_lifetime;
    QTimer m_watch;
    std::unique_ptr<QEventLoopLocker> m_locker;
};

}

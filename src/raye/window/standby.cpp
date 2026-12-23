/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "standby.h"

#include "raye/jobs/quickhost.h"

#include <KWindowSystem>
#include <Solid/DeviceNotifier>
#include <Solid/Device>
#include <Solid/StorageAccess>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSessionManager>

#include <dlfcn.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace Raye::Window;

const QString Standby::Service = QStringLiteral("org.raye.Files.Standby");

namespace
{
constexpr auto ObjectPath = "/org/raye/Files/Standby";
constexpr int Lifetime = 10 * 60 * 1000;
// an 8 GB PC reports less: the firmware and the graphics keep a part
constexpr quint64 EightGigabytes = 7300000;

quint64 memInfo(const QByteArray &name)
{
    QFile file(QStringLiteral("/proc/meminfo"));
    if (!file.open(QIODevice::ReadOnly)) {
        return 0;
    }
    const QList<QByteArray> lines = file.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith(QByteArray(name + ':'))) {
            return line.mid(name.size() + 1).simplified().split(' ').first().toULongLong();
        }
    }
    return 0;
}

// This process and the helpers it started: an open file or folder there would
// stop the ejection.
bool holdsAnotherDisk()
{
    QStringList pids{QString::number(QCoreApplication::applicationPid())};
    for (int i = 0; i < pids.size(); ++i) {
        const QString proc = QStringLiteral("/proc/") + pids.at(i);
        const QStringList tasks = QDir(proc + QStringLiteral("/task")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &task : tasks) {
            QFile children(proc + QStringLiteral("/task/") + task + QStringLiteral("/children"));
            if (children.open(QIODevice::ReadOnly)) {
                pids += QString::fromLatin1(children.readAll()).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            }
        }
        if (Standby::isEjectablePath(QFile::symLinkTarget(proc + QStringLiteral("/cwd")))) {
            return true;
        }
        const QFileInfoList open = QDir(proc + QStringLiteral("/fd")).entryInfoList(QDir::Files | QDir::Dirs | QDir::System | QDir::NoDotAndDotDot);
        for (const QFileInfo &fd : open) {
            if (Standby::isEjectablePath(fd.symLinkTarget())) {
                return true;
            }
        }
    }
    return false;
}

// What an update would replace: the program, its library, and the package
// database for everything under them.
QStringList programFiles()
{
    QStringList files{QCoreApplication::applicationFilePath(), QStringLiteral("/var/lib/dpkg/status")};
    Dl_info info{};
    if (dladdr(reinterpret_cast<const void *>(&Standby::memoryShort), &info) && info.dli_fname) {
        files << QFile::decodeName(info.dli_fname);
    }
    return files;
}
// The launch goes to the Files that waits, if one does and it may take it.
bool askWaiting(const QDBusConnection &bus, QStringList args)
{
    if (!bus.interface()->isServiceRegistered(Standby::Service)) {
        return false;
    }
    if (!args.isEmpty()) {
        // a folder asked for may belong in a window that is already open
        const QString waiting = bus.interface()->serviceOwner(Standby::Service).value();
        const QStringList names = bus.interface()->registeredServiceNames().value();
        for (const QString &name : names) {
            if (name.startsWith(QLatin1String("org.kde.dolphin-")) && bus.interface()->serviceOwner(name).value() != waiting) {
                return false;
            }
        }
    }
    for (QString &arg : args) {
        if (!arg.contains(QLatin1String(":/"))) {
            arg = QDir::current().absoluteFilePath(arg);
        }
    }
    QDBusMessage call = QDBusMessage::createMethodCall(Standby::Service, QString::fromLatin1(ObjectPath), Standby::Service, QStringLiteral("Open"));
    call << args << qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    const QDBusReply<bool> reply = bus.call(call, QDBus::Block, 3000);
    return reply.isValid() && reply.value();
}
}

Standby::Standby(Opener opener, const QString &service, QObject *parent)
    : QObject(parent)
    , m_opener(std::move(opener))
    , m_service(service)
    , m_files(programFiles())
    , m_stamp(stamp(m_files))
    , m_minimumKiB(EightGigabytes)
{
    bool ok = false;
    const quint64 asked = qEnvironmentVariable("RAYE_FILES_STANDBY_MIN_KIB").toULongLong(&ok);
    if (ok) {
        m_minimumKiB = asked;
    }
    m_lifetime.setSingleShot(true);
    m_lifetime.setInterval(Lifetime);
    connect(&m_lifetime, &QTimer::timeout, this, &Standby::leave);
    m_watch.setInterval(5000);
    connect(&m_watch, &QTimer::timeout, this, [this] {
        if (!mayStay()) {
            leave();
        }
    });
    // a drive on its way out, or gone
    connect(Solid::DeviceNotifier::instance(), &Solid::DeviceNotifier::deviceRemoved, this, &Standby::leave);
    const auto drives = Solid::Device::listFromType(Solid::DeviceInterface::StorageAccess);
    for (const Solid::Device &drive : drives) {
        if (auto *access = Solid::Device(drive).as<Solid::StorageAccess>()) {
            connect(access, &Solid::StorageAccess::teardownRequested, this, &Standby::leave);
        }
    }
    // the session ends: go, and do not come back with it
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        connect(app, &QGuiApplication::commitDataRequest, this, [this](QSessionManager &manager) {
            if (isWaiting()) {
                manager.setRestartHint(QSessionManager::RestartNever);
                leave();
            }
        });
    }
}

Standby::~Standby() = default;

bool Standby::enoughMemory(quint64 totalKiB)
{
    return totalKiB >= EightGigabytes;
}

bool Standby::memoryShort(quint64 totalKiB, quint64 availableKiB)
{
    return availableKiB < std::max<quint64>(totalKiB / 8, 1024 * 1024);
}

bool Standby::isPlainLaunch(const QStringList &args)
{
    return std::none_of(args.cbegin(), args.cend(), [](const QString &arg) {
        return arg.startsWith(QLatin1Char('-'));
    });
}

bool Standby::isEjectablePath(const QString &path)
{
    return path.startsWith(QLatin1String("/media/")) || path.startsWith(QLatin1String("/run/media/")) || path.startsWith(QLatin1String("/mnt/"))
        || (path.startsWith(QLatin1String("/run/user/")) && (path.contains(QLatin1String("/kio-fuse")) || path.contains(QLatin1String("/gvfs/"))));
}

QByteArray Standby::stamp(const QStringList &files)
{
    QByteArray result;
    for (const QString &file : files) {
        const QFileInfo info(file);
        result += info.exists() ? QByteArray::number(info.lastModified().toMSecsSinceEpoch()) + ':' + QByteArray::number(info.size()) : QByteArray("-");
        result += ';';
    }
    return result;
}

bool Standby::mayStay() const
{
    const quint64 total = memInfo("MemTotal");
    return total >= m_minimumKiB && !memoryShort(total, memInfo("MemAvailable")) && stamp(m_files) == m_stamp && !holdsAnotherDisk();
}

bool Standby::enter()
{
    if (isWaiting()) {
        return true;
    }
    if (!mayStay()) {
        return false;
    }
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.registerService(m_service)) {
        return false; // another Files already waits
    }
    bus.registerObject(QString::fromLatin1(ObjectPath), this, QDBusConnection::ExportScriptableSlots);
    Raye::Jobs::keepPageEngine(true);
    m_locker = std::make_unique<QEventLoopLocker>();
    m_lifetime.start();
    m_watch.start();
    return true;
}

void Standby::leave()
{
    if (!isWaiting()) {
        return;
    }
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterObject(QString::fromLatin1(ObjectPath));
    bus.unregisterService(m_service);
    m_lifetime.stop();
    m_watch.stop();
    Raye::Jobs::keepPageEngine(false);
    Q_EMIT left();
    // with no window and no running copy, this ends the application
    m_locker.reset();
}

bool Standby::isWaiting() const
{
    return m_locker != nullptr;
}

void Standby::setLifetime(int milliseconds)
{
    m_lifetime.setInterval(milliseconds);
}

void Standby::setMinimumMemory(quint64 kibibytes)
{
    m_minimumKiB = kibibytes;
}

bool Standby::Open(const QStringList &args, const QString &activationToken)
{
    if (!isWaiting() || !mayStay()) {
        leave();
        return false;
    }
    if (!activationToken.isEmpty() && KWindowSystem::isPlatformWayland()) {
        KWindowSystem::setCurrentXdgActivationToken(activationToken);
    }
    m_opener(args);
    // after the window: it holds the application from here
    leave();
    return true;
}

bool Standby::handOver(int &argc, char **argv)
{
    // In a child: a QCoreApplication made and destroyed here leaves the real
    // one with a D-Bus connection that never delivers a message.
    const pid_t child = fork();
    if (child == 0) {
        QCoreApplication app(argc, argv);
        const QStringList args = app.arguments().mid(1);
        QDBusConnection bus = QDBusConnection::sessionBus();
        _exit(isPlainLaunch(args) && bus.isConnected() && askWaiting(bus, args) ? 0 : 1);
    }
    int status = 0;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

#include "moc_standby.cpp"

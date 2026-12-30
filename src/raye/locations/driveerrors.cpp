/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "driveerrors.h"

#include <KIO/Job>
#include <KLocalizedString>

#include <QFile>
#include <QFileInfo>

namespace Raye::Locations
{
QString driveError(const QString &device, const QString &detail, const QString &reasons)
{
    static const QList<QByteArray> notClosed{QByteArrayLiteral("hibernated"), QByteArrayLiteral("unclean")};
    const QString name = QFileInfo(device).fileName();
    QFile reason(reasons + QLatin1Char('/') + name);
    const QByteArray word = !name.isEmpty() && reason.open(QIODevice::ReadOnly) ? reason.read(32).trimmed() : QByteArray();
    if (word == "unreadable") {
        return i18nc("@info", "This drive could not be read safely, so it was not opened.");
    }
    // a check is due: Windows says so, or the PC lost power with the drive open
    if (word == "dirty") {
        return i18nc("@info",
                     "This drive was not closed properly, so it stays closed to protect your files. Start Windows once so that it can check the drive, choose Restart, then come back.");
    }
    if (notClosed.contains(word)) {
        return i18nc("@info",
                     "Windows was not fully shut down, so this drive stays closed to protect your files. Start Windows once and choose Restart, then come back.");
    }
    return detail.isEmpty() ? i18nc("@info", "This drive could not be opened.") : detail;
}

QString jobErrorOnce(int error, const QString &errorText, const QString &errorString)
{
    // the sentence around a path, in the person's language
    const QString mark(QChar(0x1));
    const QStringList around = KIO::buildErrorString(error, mark).split(mark);
    if (around.size() == 2 && !around.first().isEmpty() && errorText.startsWith(around.first()) && errorText.endsWith(around.last())) {
        return errorText;
    }
    return errorString;
}
}

/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "dolphin_export.h"

#include <QString>

namespace Raye::Locations
{
// What to tell a person when a drive did not open. "device" is its block
// device ("/dev/sdb2"), "detail" what the system said about it.
//
// A Windows drive that Windows did not close is refused by mount.ntfs3
// (raye-system), which leaves the reason, one word, in
// /run/raye/windows-drives/<device name>. The system's own text about it
// ("wrong fs type, bad superblock") sounds like a broken disk.
DOLPHIN_EXPORT QString driveError(const QString &device, const QString &detail, const QString &reasons = QStringLiteral("/run/raye/windows-drives"));

// The sentence of a failed KIO job. A worker that hands on the error of
// another one gives a finished sentence where KIO expects a path, and KIO
// then says it twice: "Could not enter folder Could not enter folder /x..".
DOLPHIN_EXPORT QString jobErrorOnce(int error, const QString &errorText, const QString &errorString);
}

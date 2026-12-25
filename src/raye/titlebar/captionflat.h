/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "dolphin_export.h"

#include <QColor>
#include <QString>

// The title row of a look with a flat window frame: "frame" in its file
// (raye/looks/<id>/look.json of raye-theme). The same colours as the frame
// the decoration draws around Files (kdecoration/rayeflat there).
namespace Raye::Title::CaptionFlat
{
struct Row {
    bool on = false;
    // Close stands on its red, not only under the pointer
    bool closeFilled = false;
    QColor restDay;
    QColor restNight;
    bool operator==(const Row &) const = default;
};

// nothing for a look whose file names no frame
DOLPHIN_EXPORT Row read(const QString &look);

// the accent in the window in use, a grey in the others
DOLPHIN_EXPORT QColor color(const Row &row, bool night, bool active, const QColor &accent);

// white or a dark ink, the one that reads better on a colour
DOLPHIN_EXPORT QColor ink(const QColor &on);
}

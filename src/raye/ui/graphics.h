/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "uiexport.h"

#include <QString>

namespace Raye::Ui
{

// True when a graphics card with a 3D driver can draw: not in a virtual
// machine without 3D, nor with "safe graphics".
RAYE_UI_EXPORT bool hasGraphicsCard(const QString &sysfs = QStringLiteral("/sys"));

// Without such a card the processor does the work of OpenGL, and the QML
// pages open later and scroll about five times slower than when Qt draws
// them itself. Call it before the first page; QT_QUICK_BACKEND still decides.
RAYE_UI_EXPORT void choosePageRenderer(bool graphicsCard = hasGraphicsCard());

}

/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QColor>
#include <QRectF>

class QPainter;

// The title row and the caption buttons of the retro look, the same as those
// of the other windows (kdecoration/rayeretro of raye-theme): change both
// together. Sizes are logical pixels.
namespace Raye::Title::CaptionRetro
{
constexpr int buttonSize = 21;
constexpr int buttonsSpacing = 2;

// blue, paler while another window is in use
void paintRow(QPainter *painter, const QRectF &row, bool night, bool windowActive);

// one square button: blue, or red (or the chosen colour) for Close
void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, bool enabled, bool night,
                 const QColor &closeColor = QColor());
}

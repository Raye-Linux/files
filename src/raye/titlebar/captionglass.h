/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QColor>
#include <QList>
#include <QPainterPath>
#include <QRectF>
#include <QSizeF>

class QPainter;

// The caption buttons of the Windows 7 look, the same as those of the other
// windows (kdecoration/rayeglass of raye-theme): change both together.
// Sizes are logical pixels.
namespace Raye::Title::CaptionGlass
{
constexpr int minimizeWidth = 29;
constexpr int maximizeWidth = 27;
constexpr int closeWidth = 49;
constexpr int buttonHeight = 19;
constexpr qreal buttonRadius = 5;

// One line on whole pixels of the screen.
qreal hairline(qreal scale);

// A glossy face, red or the chosen colour for Close; brighter when hovered, darker when pressed.
void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, const QColor &closeColor = QColor());

// The outline of the joined buttons: square at the top, round at the bottom.
QPainterPath buttonsShape(const QRectF &row);

// The lines around the joined buttons and between them.
void paintButtonLines(QPainter *painter, const QRectF &row, const QList<qreal> &separators, bool night, bool windowActive, qreal scale);

enum class Sign { Minimize, Maximize, Restore, Close };
// The bold sign of a button, centred on it; `unit` makes it larger or smaller.
QPainterPath signShape(Sign sign, const QRectF &button, qreal scale, qreal unit = 1);
void paintSign(QPainter *painter, const QPainterPath &sign, const QColor &color, qreal scale);
}

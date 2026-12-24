/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "captionretro.h"

#include <QLinearGradient>
#include <QPainter>

namespace Raye::Title::CaptionRetro
{
void paintRow(QPainter *painter, const QRectF &row, bool night, bool windowActive)
{
    QLinearGradient light(row.topLeft(), row.bottomLeft());
    if (night) {
        light.setStops(windowActive
                           ? QGradientStops{{0.0, 0xff5b8ae0}, {0.08, 0xff3565bd}, {0.35, 0xff234c99}, {0.85, 0xff2a57ab}, {1.0, 0xff183873}}
                           : QGradientStops{{0.0, 0xff566480}, {0.08, 0xff434f69}, {0.35, 0xff364159}, {0.85, 0xff3b4761}, {1.0, 0xff2a344a}});
    } else {
        light.setStops(windowActive
                           ? QGradientStops{{0.0, 0xff6ea6fb}, {0.08, 0xff3a7bee}, {0.35, 0xff1f5cd8}, {0.85, 0xff2c6eea}, {1.0, 0xff1746b4}}
                           : QGradientStops{{0.0, 0xffb3c6f1}, {0.08, 0xff96aee6}, {0.35, 0xff839edd}, {0.85, 0xff8ca6e3}, {1.0, 0xff7189c6}});
    }
    painter->fillRect(row, light);
}

void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, bool enabled, bool night,
                 const QColor &closeColor)
{
    QColor base(close ? (closeColor.isValid() ? closeColor : QColor(0xd9, 0x4a, 0x2b)) : QColor(0x34, 0x6f, 0xe4));
    if (night) {
        base = base.darker(125);
    }
    if (pressed) {
        base = base.darker(130);
    } else if (hovered) {
        base = base.lighter(118);
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(!enabled ? 0.45 : windowActive || hovered || pressed ? 1.0 : 0.65);
    const QRectF face(button.adjusted(0.5, 0.5, -0.5, -0.5));
    QLinearGradient light(face.topLeft(), face.bottomRight());
    light.setColorAt(0.0, pressed ? base.darker(115) : base.lighter(155));
    light.setColorAt(0.45, base);
    light.setColorAt(1.0, pressed ? base.lighter(115) : base.darker(125));
    painter->setBrush(light);
    painter->setPen(QPen(QColor(255, 255, 255, night ? 170 : 235), 1));
    painter->drawRoundedRect(face, 4, 4);
    painter->restore();
}
}

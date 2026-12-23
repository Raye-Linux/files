/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "captionglass.h"

#include <QLinearGradient>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace Raye::Title::CaptionGlass
{
namespace
{
const QColor edgeInk(0x08, 0x14, 0x2C);

struct Face {
    QColor top;
    QColor upper;
    QColor lower;
    QColor bottom;
};

QColor withAlpha(QColor color, qreal alpha)
{
    color.setAlphaF(alpha);
    return color;
}

// a line of `width` just inside `outer`
QPainterPath ring(const QRectF &outer, qreal width)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    const QRectF inner = outer.adjusted(width, width, -width, -width);
    path.addRect(outer);
    path.addRect(inner);
    return path;
}

QPainterPath outline(const QRectF &buttons, qreal radius)
{
    const qreal r = std::min(radius, std::min(buttons.width(), buttons.height()) / 2);
    QPainterPath shape;
    shape.moveTo(buttons.topLeft());
    shape.lineTo(buttons.topRight());
    shape.lineTo(buttons.right(), buttons.bottom() - r);
    shape.arcTo(QRectF(buttons.right() - 2 * r, buttons.bottom() - 2 * r, 2 * r, 2 * r), 0, -90);
    shape.lineTo(buttons.left() + r, buttons.bottom());
    shape.arcTo(QRectF(buttons.left(), buttons.bottom() - 2 * r, 2 * r, 2 * r), 270, -90);
    shape.closeSubpath();
    return shape;
}
}

QPainterPath buttonsShape(const QRectF &row)
{
    return outline(row, buttonRadius);
}

qreal hairline(qreal scale)
{
    return std::max<qreal>(1.0, std::floor(scale)) / std::max<qreal>(scale, 0.1);
}

void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, const QColor &closeColor)
{
    // the face: a light upper half and a deeper lower half, as a glossy key.
    // Under the pointer it lights up from below, blue, or orange on Close
    Face face;
    if (close && closeColor.isValid() && (pressed || hovered || windowActive)) {
        const QColor base(pressed ? closeColor.darker(135) : hovered ? closeColor.lighter(115) : closeColor);
        const auto lit = [&base](qreal share) {
            const auto channel = [share](int value) {
                return qRound(value + (255 - value) * share);
            };
            return QColor(channel(base.red()), channel(base.green()), channel(base.blue()));
        };
        face = {lit(0.55), lit(0.25), base, lit(0.30)};
    } else if (close && pressed) {
        face = {QColor(0xC9, 0x8E, 0x80), QColor(0xA6, 0x48, 0x38), QColor(0x7C, 0x19, 0x0A), QColor(0xC0, 0x62, 0x3A)};
    } else if (close && hovered) {
        face = {QColor(0xFA, 0xC3, 0xB4), QColor(0xEB, 0x7A, 0x62), QColor(0xD4, 0x3C, 0x1C), QColor(0xFF, 0xB0, 0x68)};
    } else if (close && windowActive) {
        face = {QColor(0xF0, 0xA7, 0x9B), QColor(0xD6, 0x61, 0x4F), QColor(0xBB, 0x2E, 0x18), QColor(0xD9, 0x69, 0x4E)};
    } else if (pressed) {
        face = {QColor(0x86, 0xA6, 0xBE), QColor(0x42, 0x72, 0x98), QColor(0x15, 0x40, 0x64), QColor(0x30, 0x88, 0xB0)};
    } else if (hovered) {
        face = {QColor(0xBC, 0xDF, 0xF6), QColor(0x70, 0xB2, 0xDE), QColor(0x2A, 0x77, 0xB4), QColor(0x5E, 0xCC, 0xF2)};
    } else {
        // over glass the face is mostly light, and fades with the window
        const qreal share = windowActive ? 1.0 : 0.45;
        face = {withAlpha(Qt::white, 0.53 * share), withAlpha(Qt::white, 0.20 * share), withAlpha(Qt::black, 0.11 * share), withAlpha(Qt::white, 0.18 * share)};
    }
    QLinearGradient fill(button.topLeft(), button.bottomLeft());
    fill.setColorAt(0.00, face.top);
    fill.setColorAt(0.48, face.upper);
    fill.setColorAt(0.50, face.lower);
    fill.setColorAt(1.00, face.bottom);
    painter->fillRect(button, fill);
}

void paintButtonLines(QPainter *painter, const QRectF &row, const QList<qreal> &separators, bool night, bool windowActive, qreal scale)
{
    const qreal line = hairline(scale);
    const qreal radius = buttonRadius;
    const QColor inner = withAlpha(Qt::white, (night ? 0.28 : (windowActive ? 0.62 : 0.45)) * 0.6);
    const QColor outer = withAlpha(edgeInk, windowActive ? 0.72 : 0.50);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setClipRect(row, Qt::IntersectClip);
    for (const qreal x : separators) {
        painter->fillRect(QRectF(x - line, row.top(), 3 * line, row.height() - line), inner);
        painter->fillRect(QRectF(x, row.top(), line, row.height()), outer);
    }
    // the top of the row is the light line of the frame: these start above it
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(inner, line));
    painter->drawPath(outline(row.adjusted(1.5 * line, -2 * line, -1.5 * line, -1.5 * line), std::max<qreal>(0, radius - line)));
    painter->setPen(QPen(outer, line));
    painter->drawPath(outline(row.adjusted(line / 2, -2 * line, -line / 2, -line / 2), radius));
    painter->restore();
}

QPainterPath signShape(Sign sign, const QRectF &button, qreal scale, qreal unit)
{
    const qreal grid = std::max<qreal>(scale, 0.1);
    const auto snap = [grid](qreal value) {
        return std::round(value * grid) / grid;
    };
    const qreal width = snap(11 * unit);
    const qreal height = snap(9 * unit);
    const qreal bold = snap(2 * unit);
    const QRectF box(snap(button.center().x() - width / 2), snap(button.center().y() - height / 2), width, height);

    QPainterPath shape;
    switch (sign) {
    case Sign::Minimize:
        shape.addRect(QRectF(box.left(), box.bottom() - snap(3 * unit), box.width(), snap(3 * unit)));
        break;
    case Sign::Maximize:
        shape = ring(box, bold);
        break;
    case Sign::Restore: {
        // a window with a second one behind it, up and right
        const qreal step = snap(3 * unit);
        const QRectF front(box.left(), box.top() + step, box.width() - step, box.height() - step);
        const QRectF back(box.left() + step, box.top(), box.width() - step, box.height() - step);
        QPainterPath cover;
        cover.addRect(front.adjusted(0, -hairline(scale), hairline(scale), 0));
        shape = ring(back, bold).subtracted(cover).united(ring(front, bold));
        break;
    }
    case Sign::Close: {
        QPainterPath cross;
        cross.moveTo(box.topLeft());
        cross.lineTo(box.bottomRight());
        cross.moveTo(box.topRight());
        cross.lineTo(box.bottomLeft());
        QPainterPathStroker stroker;
        stroker.setWidth(2.6 * unit);
        stroker.setCapStyle(Qt::FlatCap);
        shape = stroker.createStroke(cross).simplified();
        break;
    }
    }
    return shape;
}

void paintSign(QPainter *painter, const QPainterPath &sign, const QColor &color, qreal scale)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (color.lightnessF() > 0.5) {
        painter->strokePath(sign, QPen(withAlpha(edgeInk, 0.62 * color.alphaF()), 2 * hairline(scale), Qt::SolidLine, Qt::SquareCap, Qt::RoundJoin));
    }
    painter->fillPath(sign, color);
    painter->restore();
}
}

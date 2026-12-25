/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// What the look in use says (raye/looks/<id>/look.json of raye-theme, the
// file every Raye app reads). The default look has no file: everything here
// is empty then, and Files paints as it always did.
#pragma once

#include "uiexport.h"

#include <QColor>
#include <QJsonObject>
#include <QString>

#include <array>

class QPainter;
class QPainterPath;
class QRectF;

namespace Raye::Ui
{

// A glossy key: a light upper half over a deeper lower half.
struct LookFace {
    std::array<QColor, 4> stops;
    QColor border;
    QColor light;
    QColor text;
    bool isValid() const
    {
        return border.isValid();
    }
};

class RAYE_UI_EXPORT LookValues
{
public:
    LookValues() = default;
    // The values of a look, over those of the look it is like.
    static LookValues of(const QString &look, bool night);

    bool isEmpty() const
    {
        return m_values.isEmpty();
    }
    QColor color(const QString &name) const; // invalid: not in this look
    int number(const char *name, int fallback) const;
    QString word(const char *name) const;
    LookFace face(const char *name) const; // invalid: not in this look

    bool operator==(const LookValues &) const = default;

private:
    QJsonObject m_values;
};

// The file of a look, empty for the default one.
RAYE_UI_EXPORT QJsonObject lookFile(const QString &look);

// A key in the shape it has, its outline inside that shape.
RAYE_UI_EXPORT void paintFace(QPainter *painter, const QPainterPath &shape, const QPainterPath &outline, const LookFace &face);
RAYE_UI_EXPORT void paintFace(QPainter *painter, const QRectF &rect, qreal radius, const LookFace &face);
// The row of buttons of a window: no outline, a light line above, a dark one below.
RAYE_UI_EXPORT void paintBar(QPainter *painter, const QRectF &rect, const LookFace &face);

}

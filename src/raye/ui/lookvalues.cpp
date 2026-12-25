/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "lookvalues.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QStandardPaths>

namespace Raye::Ui
{

namespace
{
void put(QJsonObject &values, const QJsonObject &over)
{
    for (auto it = over.begin(); it != over.end(); ++it) {
        values.insert(it.key(), it.value());
    }
}

QLinearGradient gradientOf(const QRectF &rect, const LookFace &face)
{
    QLinearGradient gradient(rect.topLeft(), rect.bottomLeft());
    gradient.setColorAt(0, face.stops[0]);
    gradient.setColorAt(0.49, face.stops[1]);
    gradient.setColorAt(0.5, face.stops[2]);
    gradient.setColorAt(1, face.stops[3]);
    return gradient;
}
}

// A word, never a path; the default look has no file.
QJsonObject lookFile(const QString &look)
{
    static const QRegularExpression word(QStringLiteral("\\A[a-z][a-z0-9-]{1,31}\\z"));
    if (!word.match(look).hasMatch()) {
        return {};
    }
    QFile file(QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("raye/looks/%1/look.json").arg(look)));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

LookValues LookValues::of(const QString &look, bool night)
{
    LookValues result;
    const QJsonObject own = lookFile(look);
    if (own.isEmpty()) {
        return result;
    }
    const QString like = own.value(QLatin1String("like")).toString();
    const QString base = like.isEmpty() ? look : like;
    if (base == QLatin1String("windows10")) {
        // square, as the token table of the theme has it
        result.m_values = {{QStringLiteral("radiusControl"), 0}, {QStringLiteral("radiusOverlay"), 0}};
    }
    const QLatin1String mode(night ? "night" : "day");
    for (const QJsonObject &file : {like.isEmpty() ? QJsonObject() : lookFile(like), own}) {
        put(result.m_values, file.value(QLatin1String("values")).toObject());
        put(result.m_values, file.value(mode).toObject());
    }
    return result;
}

QColor LookValues::color(const QString &name) const
{
    return QColor::fromString(m_values.value(name).toString());
}

int LookValues::number(const char *name, int fallback) const
{
    return m_values.value(QLatin1String(name)).toInt(fallback);
}

QString LookValues::word(const char *name) const
{
    return m_values.value(QLatin1String(name)).toString();
}

LookFace LookValues::face(const char *name) const
{
    LookFace face;
    const QJsonObject data = m_values.value(QLatin1String(name)).toObject();
    const QJsonArray stops = data.value(QLatin1String("stops")).toArray();
    if (stops.size() != qsizetype(face.stops.size())) {
        return face;
    }
    for (qsizetype i = 0; i < stops.size(); ++i) {
        face.stops[i] = QColor::fromString(stops.at(i).toString());
    }
    face.border = QColor::fromString(data.value(QLatin1String("border")).toString());
    face.light = QColor::fromString(data.value(QLatin1String("light")).toString());
    face.text = QColor::fromString(data.value(QLatin1String("text")).toString());
    return face;
}

void paintFace(QPainter *painter, const QPainterPath &shape, const QPainterPath &outline, const LookFace &face)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->fillPath(shape, gradientOf(shape.boundingRect(), face));
    painter->save();
    painter->setClipPath(outline);
    painter->strokePath(outline, QPen(face.light, 3));
    painter->restore();
    painter->strokePath(outline, QPen(face.border, 1));
    painter->restore();
}

void paintFace(QPainter *painter, const QRectF &rect, qreal radius, const LookFace &face)
{
    QPainterPath shape;
    shape.addRoundedRect(rect, radius, radius);
    QPainterPath outline;
    outline.addRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), qMax(0.0, radius - 0.5), qMax(0.0, radius - 0.5));
    paintFace(painter, shape, outline, face);
}

void paintBar(QPainter *painter, const QRectF &rect, const LookFace &face)
{
    painter->fillRect(rect, gradientOf(rect, face));
    painter->fillRect(QRectF(rect.left(), rect.top(), rect.width(), 1), face.light);
    painter->fillRect(QRectF(rect.left(), rect.bottom() - 1, rect.width(), 1), face.border);
}

}

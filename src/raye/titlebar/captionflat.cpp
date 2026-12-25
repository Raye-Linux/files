/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "captionflat.h"

#include "ui/tokens.h"

#include <QJsonObject>

#include <cmath>

namespace Raye::Title::CaptionFlat
{
namespace
{
qreal luminance(const QColor &color)
{
    const auto part = [](qreal v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * part(color.redF()) + 0.7152 * part(color.greenF()) + 0.0722 * part(color.blueF());
}
}

Row read(const QString &look)
{
    const QJsonObject frame = Ui::Tokens::lookFile(look).value(QLatin1String("values")).toObject().value(QLatin1String("frame")).toObject();
    if (frame.value(QLatin1String("width")).toInt() <= 0) {
        return {};
    }
    const auto named = [&frame](QLatin1String key) {
        return QColor::fromString(frame.value(key).toString());
    };
    return {.on = true,
            .closeFilled = frame.value(QLatin1String("closeFilled")).toBool(),
            .restDay = named(QLatin1String("restDay")),
            .restNight = named(QLatin1String("restNight"))};
}

QColor color(const Row &row, bool night, bool active, const QColor &accent)
{
    if (active) {
        return QColor(accent.rgb());
    }
    const QColor rest = night ? row.restNight : row.restDay;
    return rest.isValid() ? rest : night ? QColor(0x3A, 0x3A, 0x40) : QColor(0xD6, 0xD6, 0xDB);
}

QColor ink(const QColor &on)
{
    const QColor dark(0x17, 0x15, 0x1C);
    const qreal under = luminance(on) + 0.05;
    return 1.05 / under >= under / (luminance(dark) + 0.05) ? QColor(Qt::white) : dark;
}
}

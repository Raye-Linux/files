/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "cardshadow.h"
#include "shadow.h"

#include <QPainter>
#include <QtMath>
#include <qdrawutil.h>

namespace Raye::Ui
{

CardShadow::CardShadow(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    connect(this, &CardShadow::changed, this, [this] {
        m_tile = {};
        update();
    });
}

int CardShadow::reach() const
{
    return Shadow::margin(m_dialog ? Elevation::Dialog : Elevation::Flyout, m_night);
}

void CardShadow::paint(QPainter *painter)
{
    const Elevation elevation = m_dialog ? Elevation::Dialog : Elevation::Flyout;
    const int corner = 2 * reach() + qCeil(m_radius);
    if (m_tile.isNull()) {
        // The corners are drawn once, the sides are stretched between them.
        const int side = 2 * (corner - reach()) + 1;
        m_tile = QPixmap::fromImage(Shadow::image(QSize(side, side), m_radius, elevation, m_night, false));
    }
    const QRect area(0, 0, qRound(width()), qRound(height()));
    if (area.width() <= 2 * corner || area.height() <= 2 * corner) {
        const QSize card = area.size() - QSize(2 * reach(), 2 * reach());
        if (!card.isEmpty()) {
            painter->drawImage(0, 0, Shadow::image(card, m_radius, elevation, m_night, false));
        }
        return;
    }
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    qDrawBorderPixmap(painter, area, QMargins(corner, corner, corner, corner), m_tile);
}

}

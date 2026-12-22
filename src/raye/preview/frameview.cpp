/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "frameview.h"

#include <QPainter>
#include <QVideoFrame>

namespace Raye::Preview
{

FrameView::FrameView(QQuickItem *parent)
    : QQuickPaintedItem(parent)
    , m_sink(new QVideoSink(this))
{
    connect(m_sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &frame) {
        m_frame = isVisible() ? frame.toImage() : QImage();
        update();
    });
}

QVideoSink *FrameView::videoSink() const
{
    return m_sink;
}

void FrameView::paint(QPainter *painter)
{
    if (m_frame.isNull()) {
        return;
    }
    QRectF target(QPointF(), QSizeF(m_frame.size()).scaled(size(), Qt::KeepAspectRatio));
    target.moveCenter(QRectF(QPointF(), size()).center());
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(target, m_frame);
}

}

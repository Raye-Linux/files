/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "dolphin_export.h"

#include <QImage>
#include <QQuickPaintedItem>
#include <QVideoSink>

namespace Raye::Preview
{

// Shows a playing video when Qt draws without OpenGL, where VideoOutput
// stays black. MediaPlayer.videoOutput takes it like a VideoOutput.
class DOLPHIN_EXPORT FrameView : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QVideoSink *videoSink READ videoSink CONSTANT)

public:
    explicit FrameView(QQuickItem *parent = nullptr);

    Q_INVOKABLE QVideoSink *videoSink() const;
    void paint(QPainter *painter) override;

private:
    QVideoSink *m_sink;
    QImage m_frame;
};

}

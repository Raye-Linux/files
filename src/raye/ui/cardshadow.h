/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "uiexport.h"

#include <QPixmap>
#include <QQuickPaintedItem>

namespace Raye::Ui
{

// The shadow under a card of a QML page (org.raye.files.kit CardShadow):
//   CardShadow { anchors { fill: card; margins: -reach } }
// Unlike RectangularShadow it also shows when Qt draws without OpenGL.
class RAYE_UI_EXPORT CardShadow : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(qreal radius MEMBER m_radius NOTIFY changed)
    // the shadow of a dialog instead of a menu's
    Q_PROPERTY(bool dialog MEMBER m_dialog NOTIFY changed)
    Q_PROPERTY(bool night MEMBER m_night NOTIFY changed)
    // how far it goes past the card
    Q_PROPERTY(int reach READ reach NOTIFY changed)

public:
    explicit CardShadow(QQuickItem *parent = nullptr);

    int reach() const;
    void paint(QPainter *painter) override;

Q_SIGNALS:
    void changed();

private:
    qreal m_radius = 8;
    bool m_dialog = false;
    bool m_night = false;
    QPixmap m_tile;
};

}

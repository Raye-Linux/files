/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

import QtQuick
import QtQuick.Layouts

// The entries of a menu, one under the other. In a window too short for all
// of them they scroll.
Flickable {
    id: flick

    default property alias entries: column.data

    implicitWidth: column.implicitWidth
    implicitHeight: column.implicitHeight
    contentWidth: width
    contentHeight: column.implicitHeight
    interactive: contentHeight > height
    clip: interactive
    boundsBehavior: Flickable.StopAtBounds

    ColumnLayout {
        id: column
        width: flick.width
        spacing: 0
    }

    WheelScroll { target: flick }
}

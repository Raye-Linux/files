/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

import QtQuick
import QtQuick.Layouts
import org.raye.files.kit

// An empty list of Home: one line that says what will show there.
ColumnLayout {
    id: empty

    property string text: ""

    Text {
        textFormat: Text.PlainText
        Layout.alignment: Qt.AlignHCenter
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: empty.text
        font: Kit.body
        color: Kit.colors.textSecondary
        wrapMode: Text.Wrap
    }
}

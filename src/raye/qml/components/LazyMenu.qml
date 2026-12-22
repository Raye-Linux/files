/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

import QtQuick

// The menu of an item on a page, made the first time it is asked for: a page
// full of items would otherwise build all their entries before it shows.
Loader {
    active: false

    function popupAt(anchor, x, y) {
        active = true
        item.popupAt(anchor, x, y)
    }
}

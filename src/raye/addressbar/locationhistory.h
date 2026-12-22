/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "dolphin_export.h"

#include <KCoreUrlNavigator>

// Where a view is and where it was: the history half of KUrlNavigator, with
// its names, without the address bar nobody saw. A whole hidden bar per view
// took 25 ms of every window and looked through all of KIO's plugins several
// times for a raye: page.
class DOLPHIN_EXPORT LocationHistory : public KCoreUrlNavigator
{
    Q_OBJECT

public:
    explicit LocationHistory(const QUrl &url = QUrl(), QObject *parent = nullptr);

    void setLocationUrl(const QUrl &url);
    void saveLocationState(const QByteArray &state);
    QByteArray locationState(int historyIndex = -1) const;

Q_SIGNALS:
    void urlChanged(const QUrl &url);
    void urlAboutToBeChanged(const QUrl &url);
};

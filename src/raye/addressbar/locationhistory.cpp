/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "locationhistory.h"

#include <QVariant>

LocationHistory::LocationHistory(const QUrl &url, QObject *parent)
    : KCoreUrlNavigator(url, parent)
{
    connect(this, &KCoreUrlNavigator::currentLocationUrlChanged, this, [this] {
        Q_EMIT urlChanged(currentLocationUrl());
    });
    connect(this, &KCoreUrlNavigator::currentUrlAboutToChange, this, &LocationHistory::urlAboutToBeChanged);
}

void LocationHistory::setLocationUrl(const QUrl &url)
{
    setCurrentLocationUrl(url);
}

void LocationHistory::saveLocationState(const QByteArray &state)
{
    KCoreUrlNavigator::saveLocationState(state);
}

QByteArray LocationHistory::locationState(int historyIndex) const
{
    return KCoreUrlNavigator::locationState(historyIndex).toByteArray();
}

/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "dolphin_export.h"

#include <QColor>
#include <QList>
#include <QString>
#include <QUrl>

class QMenu;
class QWidget;

// "Folder color ›": a folder in a colour of its own. raye-icons draws the
// icon of that colour in the person's icon folder and says its name; the
// folder keeps the name in its .directory file, as every KDE program reads it.
namespace Raye::Menu
{

DOLPHIN_EXPORT bool folderColorsAvailable();

// The colour in an icon name of raye-icons; invalid for any other name.
DOLPHIN_EXPORT QColor folderColorOf(const QString &iconName);

// Writes the icon of a folder; an empty name gives the normal icon back.
DOLPHIN_EXPORT bool writeFolderIcon(const QString &folder, const QString &iconName);

// An invalid colour gives the normal icon back.
DOLPHIN_EXPORT void setFolderColor(const QList<QUrl> &folders, const QColor &color, QWidget *window);

// current: the icon name of the folder, for the mark on its colour.
DOLPHIN_EXPORT QMenu *folderColorMenu(QMenu *parent, const QList<QUrl> &folders, const QString &current, QWidget *window);

}

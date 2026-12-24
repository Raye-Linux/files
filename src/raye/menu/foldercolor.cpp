/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "foldercolor.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KDirNotify>
#include <KIconLoader>
#include <KLocalizedString>
#include <KMessageBox>

#include <QActionGroup>
#include <QApplication>
#include <QColorDialog>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace Raye::Menu
{
namespace
{
constexpr int swatchSize = 16;

QString iconTool()
{
    return QStandardPaths::findExecutable(QStringLiteral("raye-icons"), {QStringLiteral("/usr/libexec")});
}

QIcon swatch(const QColor &color)
{
    QIcon icon;
    for (const int scale : {1, 2, 3}) {
        QPixmap pixmap(swatchSize * scale, swatchSize * scale);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(scale, scale);
        p.setPen(QPen(color.darker(125), 1));
        p.setBrush(color);
        p.drawEllipse(QRectF(1.5, 1.5, swatchSize - 3, swatchSize - 3));
        p.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

void writeAll(const KFileItemList &folders, const QString &iconName, QWidget *window)
{
    QList<QUrl> changed;
    qsizetype written = 0;
    for (const KFileItem &folder : folders) {
        // the desktop names its folders desktop:/Work: the file is at the local path
        const QString path = folder.localPath();
        if (path.isEmpty() || !writeFolderIcon(path, iconName)) {
            continue;
        }
        ++written;
        changed.append(folder.url());
        if (const QUrl local = QUrl::fromLocalFile(path); local != folder.url()) {
            changed.append(local);
        }
    }
    if (!changed.isEmpty()) {
        org::kde::KDirNotify::emitFilesChanged(changed);
    }
    if (written != folders.size()) {
        KMessageBox::error(window, i18nc("@info", "The color of the folder could not be changed. You may not have permission to change this folder."));
    }
}
}

bool folderColorsAvailable()
{
    return !iconTool().isEmpty();
}

QColor folderColorOf(const QString &iconName)
{
    static const QRegularExpression ours(QStringLiteral("\\Afolder-raye-([0-9a-f]{6})\\z"));
    const QRegularExpressionMatch match = ours.match(iconName);
    return match.hasMatch() ? QColor(QLatin1Char('#') + match.captured(1)) : QColor();
}

bool writeFolderIcon(const QString &folder, const QString &iconName)
{
    const QString path = folder + QStringLiteral("/.directory");
    const QFileInfo info(path);
    // a link in a folder from somewhere else could lead to any file
    if (!QFileInfo(folder).isDir() || info.isSymLink() || (info.exists() && !info.isFile())) {
        return false;
    }
    if (iconName.isEmpty() && !info.exists()) {
        return true;
    }
    KDesktopFile file(path);
    KConfigGroup group = file.desktopGroup();
    if (!iconName.isEmpty()) {
        group.writeEntry(QStringLiteral("Icon"), iconName);
        return file.sync();
    }
    group.deleteEntry(QStringLiteral("Icon"));
    if (!file.sync()) {
        return false;
    }
    // nothing else in it: no file is left behind
    const QStringList groups = file.groupList();
    for (const QString &name : groups) {
        if (!file.group(name).keyList().isEmpty()) {
            return true;
        }
    }
    return !QFileInfo::exists(path) || QFile::remove(path);
}

void setFolderColor(const KFileItemList &folders, const QColor &color, QWidget *window)
{
    if (!color.isValid()) {
        writeAll(folders, QString(), window);
        return;
    }
    auto *process = new QProcess(window);
    const QPointer<QWidget> guard(window);
    const auto done = [process, folders, guard](bool ok) {
        const QString name = ok ? QString::fromLatin1(process->readAllStandardOutput()).trimmed() : QString();
        process->deleteLater();
        if (folderColorOf(name).isValid()) {
            // the drawing is new: programs that run look at the icon folders again
            KIconLoader::emitChange(KIconLoader::Desktop);
            writeAll(folders, name, guard);
        } else {
            KMessageBox::error(guard, i18nc("@info", "The folder icon could not be drawn in this color."));
        }
    };
    QObject::connect(process, &QProcess::finished, process, [done](int code, QProcess::ExitStatus status) {
        done(status == QProcess::NormalExit && code == 0);
    });
    QObject::connect(process, &QProcess::errorOccurred, process, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            done(false);
        }
    });
    process->start(iconTool(), {QStringLiteral("folder"), color.name(QColor::HexRgb)});
}

QMenu *folderColorMenu(QMenu *parent, const KFileItemList &folders, const QString &current, QWidget *window)
{
    struct Ready {
        QString name;
        QRgb color;
    };
    const Ready ready[] = {
        {i18nc("@action:inmenu a color of a folder", "Red"), 0xd13438},
        {i18nc("@action:inmenu a color of a folder", "Orange"), 0xe8751a},
        {i18nc("@action:inmenu a color of a folder", "Yellow"), 0xe5b200},
        {i18nc("@action:inmenu a color of a folder", "Green"), 0x2e9e4f},
        {i18nc("@action:inmenu a color of a folder", "Teal"), 0x0f9d9d},
        {i18nc("@action:inmenu a color of a folder", "Blue"), 0x2672d9},
        {i18nc("@action:inmenu a color of a folder", "Purple"), 0x7b3cff},
        {i18nc("@action:inmenu a color of a folder", "Pink"), 0xd6336c},
        {i18nc("@action:inmenu a color of a folder", "Gray"), 0x7a7f87},
    };

    auto *menu = new QMenu(parent);
    // the desktop has no window to give; the menu may be gone before the answer
    QObject *context = window ? static_cast<QObject *>(window) : qApp;
    const QPointer<QWidget> guard(window);
    auto *group = new QActionGroup(menu);
    const QColor now = folderColorOf(current);
    const auto add = [&](const QString &text, const QColor &color) {
        QAction *action = menu->addAction(color.isValid() ? swatch(color) : QIcon(), text);
        action->setCheckable(true);
        action->setChecked(color == now);
        group->addAction(action);
        QObject::connect(action, &QAction::triggered, context, [folders, color, guard] {
            setFolderColor(folders, color, guard);
        });
    };
    add(i18nc("@action:inmenu the normal color of a folder", "Default"), QColor());
    menu->addSeparator();
    bool isReady = !now.isValid();
    for (const Ready &one : ready) {
        const QColor color(one.color);
        isReady = isReady || color == now;
        add(one.name, color);
    }
    if (!isReady) {
        add(i18nc("@action:inmenu the color this folder has now", "Current color"), now);
    }
    menu->addSeparator();
    QAction *other = menu->addAction(i18nc("@action:inmenu", "Another color…"));
    QObject::connect(other, &QAction::triggered, context, [folders, now, guard, context] {
        auto *dialog = new QColorDialog(now.isValid() ? now : QColor(0x2672d9), guard);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(i18nc("@title:window", "Folder color"));
        QObject::connect(dialog, &QColorDialog::colorSelected, context, [folders, guard](const QColor &color) {
            setFolderColor(folders, color, guard);
        });
        dialog->open();
    });
    return menu;
}

}

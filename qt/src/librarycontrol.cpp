// SPDX-License-Identifier: GPL-3.0-or-later
#include "librarycontrol.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

namespace vetro {
namespace {

QString settingsFile()
{
    // The file QML's Settings in Main.qml writes, so all choices live together.
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/vetrolook.ini");
}

}  // namespace

QString LibraryControl::savedRoot()
{
    const QSettings store(settingsFile(), QSettings::IniFormat);
    const QString root = store.value(QStringLiteral("Library/root")).toString();
    return !root.isEmpty() && QDir(root).exists() ? root : QString();
}

void LibraryControl::openLibrary(const QUrl &folder)
{
    const QString path = folder.toLocalFile();
    if (path.isEmpty() || !QDir(path).exists())
        return;
    {
        QSettings store(settingsFile(), QSettings::IniFormat);
        store.setValue(QStringLiteral("Library/root"), QDir::toNativeSeparators(path));
        store.sync();
    }
    if (QProcess::startDetached(QCoreApplication::applicationFilePath(), {QDir::toNativeSeparators(path)}))
        QCoreApplication::quit();
}

void LibraryControl::openFile(const QUrl &file)
{
    const QString path = file.toLocalFile();
    if (QFileInfo(path).isFile() &&
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {QDir::toNativeSeparators(path)}))
        QCoreApplication::quit();
}

}  // namespace vetro

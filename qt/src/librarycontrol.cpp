// SPDX-License-Identifier: GPL-3.0-or-later
#include "librarycontrol.h"
#include "mediaimage.h"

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

bool LibraryControl::quickLookAvailable() const
{
#if defined(Q_OS_WIN) && defined(VETRO_SHELL_WITH_ENGINE)
    return true;
#else
    return false;
#endif
}

void LibraryControl::startQuickLook() const
{
    if (quickLookAvailable())
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("--quicklook-listen")});
}

void LibraryControl::openLibrary(const QUrl &folder)
{
    switchLibrary(folder.toLocalFile(), false);
}

void LibraryControl::browseLibrary(const QString &path)
{
    switchLibrary(path, true);
}

void LibraryControl::switchLibrary(const QString &path, bool keepSidebar)
{
    if (path.isEmpty() || !QDir(path).exists())
        return;
    {
        QSettings store(settingsFile(), QSettings::IniFormat);
        store.setValue(QStringLiteral("Library/root"), QDir::toNativeSeparators(path));
        store.sync();
    }
    QStringList arguments{QStringLiteral("--folder"), QDir::toNativeSeparators(path)};
    if (keepSidebar)
        arguments.append(QStringLiteral("--show-sidebar"));
    if (QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments))
        QCoreApplication::quit();
}

QUrl LibraryControl::folderUrl(const QString &path) const
{
    return path.isEmpty() ? QUrl() : QUrl::fromLocalFile(path);
}

QString LibraryControl::relativeFolder(const QString &root, const QString &path) const
{
    return root.isEmpty() ? path : QDir(root).relativeFilePath(path);
}

QVariantList LibraryControl::locations() const
{
    const struct Place {
        QStandardPaths::StandardLocation location;
        const char *name, *russian, *glyph;
    } places[] = {
        {QStandardPaths::PicturesLocation, "Pictures", "Изображения", "image"},
        {QStandardPaths::DownloadLocation, "Downloads", "Загрузки", "download"},
        {QStandardPaths::DesktopLocation, "Desktop", "Рабочий стол", "desktop"},
        {QStandardPaths::DocumentsLocation, "Documents", "Документы", "document"},
        {QStandardPaths::MoviesLocation, "Videos", "Видео", "play"},
        {QStandardPaths::MusicLocation, "Music", "Музыка", "music"},
    };
    QVariantList rows;
    for (const auto &place : places) {
        const auto path = QStandardPaths::writableLocation(place.location);
        if (!path.isEmpty() && QDir(path).exists())
            rows.append(QVariantMap{{"path", path}, {"name", QString::fromUtf8(place.name)},
                                    {"russian", QString::fromUtf8(place.russian)}, {"glyph", QString::fromLatin1(place.glyph)}});
    }
    for (const auto &drive : QDir::drives()) {
        const QString path = drive.absoluteFilePath();
        rows.append(QVariantMap{{"path", path}, {"name", QDir::toNativeSeparators(path)}, {"glyph", QStringLiteral("drive")}});
    }
    return rows;
}

QVariantList LibraryControl::breadcrumbs(const QString &path) const
{
    QVariantList crumbs;
    for (QDir folder(path); !path.isEmpty();) {
        const auto full = folder.absolutePath();
        const auto name = folder.dirName().isEmpty() ? QDir::toNativeSeparators(full) : folder.dirName();
        crumbs.prepend(QVariantMap{{"path", full}, {"name", name}});
        if (!folder.cdUp() || folder.absolutePath() == full)
            break;
    }
    return crumbs;
}

QString LibraryControl::mediaFileFilter() const
{
    QStringList types = imageSuffixes() + archiveSuffixes();
#ifdef VETRO_QT_HAS_VIDEO
    types += QStringList{"mp4", "mkv", "webm", "mov", "avi", "wmv", "flv", "mpg", "mpeg",
                         "m4v", "3gp", "ts", "m2ts", "vob", "ogv", "mxf", "mts"};
#endif
    return QStringLiteral("(*.") + types.join(QStringLiteral(" *.")) + u')';
}

void LibraryControl::openFile(const QUrl &file)
{
    const QString path = file.toLocalFile();
    if (QFileInfo(path).isFile() &&
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {QDir::toNativeSeparators(path)}))
        QCoreApplication::quit();
}

}  // namespace vetro

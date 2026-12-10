// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QStringList>
#include <QVariantMap>
#include <functional>

namespace vetro {

using DecodeCancelled = std::function<bool()>;
struct MediaPicture {
    QImage image;
    QSize originalSize;
};

const QStringList &imageSuffixes();
const QStringList &archiveSuffixes();
struct ArchivePicture { QString name; qint64 size = 0; };
QList<ArchivePicture> archivePictures(const QString &archive, const DecodeCancelled &cancel = {});
MediaPicture readArchivePicture(const QString &archive, const QString &member, qint64 size,
                                unsigned edge, const DecodeCancelled &cancel);
QString bundledMediaTool(const QString &name);
QByteArray runMediaTool(const QString &tool, const QStringList &arguments, qsizetype maximumOutput,
                        const DecodeCancelled &cancel = {}, const QString &stdinFile = {},
                        const QByteArray &stdinBytes = {});
MediaPicture readMediaPicture(const QString &path, unsigned edge = 0, const DecodeCancelled &cancel = {});
MediaPicture readMediaPicture(const QByteArray &bytes, const QString &suffix, unsigned edge,
                              const DecodeCancelled &cancel = {});
QVariantMap readMediaMetadata(const QString &path, const DecodeCancelled &cancel = {});
struct MotionPicture { QString sidecar; QByteArray embedded; };
MotionPicture readMotionPicture(const QString &path, const DecodeCancelled &cancel = {});

} // namespace vetro

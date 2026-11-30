// SPDX-License-Identifier: GPL-3.0-or-later
#include "thumbcache.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <vector>

namespace vetro {

ThumbCache &ThumbCache::instance()
{
    static ThumbCache cache;
    return cache;
}

ThumbCache::ThumbCache()
{
    const QByteArray custom = qgetenv("VETRO_THUMB_CACHE");
    folder_ = custom.isEmpty()
                  ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/thumbs-v1")
                  : QString::fromLocal8Bit(custom);
}

QString ThumbCache::fileFor(const ThumbKey &key, bool alpha) const
{
    const auto &native = key.path.native();
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArrayView(reinterpret_cast<const char *>(native.data()),
                                qsizetype(native.size() * sizeof(native[0]))));
    hash.addData(QByteArray::number(key.size) + '|' + QByteArray::number(key.modified) + '|' +
                 QByteArray::number(key.edge));
    if (key.rendition)
        hash.addData('|' + QByteArray::number(key.rendition));
    if (!key.member.isEmpty())
        hash.addData(key.member.toUtf8());
    const QString name = QString::fromLatin1(hash.result().toHex());
    return folder_ + QLatin1Char('/') + name.left(2) + QLatin1Char('/') + name +
           (alpha ? QStringLiteral(".png") : QStringLiteral(".jpg"));
}

QImage ThumbCache::load(const ThumbKey &key)
{
    if (folder_.isEmpty() || key.path.empty())
        return {};
    for (bool alpha : {false, true}) {
        const QString file = fileFor(key, alpha);
        if (!QFile::exists(file))
            continue;
        QImageReader reader(file);
        QImage image = reader.read();
        if (!image.isNull())
            return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QFile::remove(file);  // damaged; the caller decodes and writes it again
    }
    return {};
}

void ThumbCache::store(const ThumbKey &key, const QImage &image, bool alpha)
{
    if (folder_.isEmpty() || key.path.empty() || image.isNull())
        return;
    const QString file = fileFor(key, alpha);
    QDir().mkpath(QFileInfo(file).absolutePath());
    // QSaveFile writes beside the target and renames, so a reader never sees
    // half a file and two writers of the same thumbnail cannot interleave.
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly))
        return;
    QImageWriter writer(&out, alpha ? "png" : "jpg");
    if (alpha)
        writer.setCompression(1);
    else
        writer.setQuality(88);
    const QImage pixels = alpha ? image : image.convertToFormat(QImage::Format_RGB32);
    if (writer.write(pixels))
        out.commit();
    else
        out.cancelWriting();
}

void ThumbCache::prune(qint64 limitBytes)
{
    std::lock_guard lock(pruneMutex_);
    struct Entry {
        QString path;
        qint64 size;
        qint64 time;
    };
    // The folder can come from VETRO_THUMB_CACHE, so never prune an empty
    // path or a drive root, and delete only files this cache wrote:
    // <two hex digits>/<40 hex digits>.jpg or .png, never through a link.
    const QDir root(folder_);
    if (folder_.trimmed().isEmpty() || root.isRoot() || !root.exists())
        return;
    static const QRegularExpression entryName(QStringLiteral("^[0-9a-f]{40}\\.(jpg|png)$"));
    static const QRegularExpression shardName(QStringLiteral("^[0-9a-f]{2}$"));
    std::vector<Entry> entries;
    qint64 total = 0;
    const auto shards = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    for (const QFileInfo &shard : shards) {
        if (!shardName.match(shard.fileName()).hasMatch())
            continue;
        const auto files = QDir(shard.filePath()).entryInfoList(QDir::Files | QDir::NoSymLinks);
        for (const QFileInfo &info : files) {
            if (info.isSymLink() || !entryName.match(info.fileName()).hasMatch() ||
                !info.fileName().startsWith(shard.fileName()))
                continue;
            entries.push_back({info.filePath(), info.size(), info.lastModified().toMSecsSinceEpoch()});
            total += info.size();
        }
    }
    if (total <= limitBytes)
        return;
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.time < b.time; });
    // Down to three quarters, so pruning is not repeated on every start.
    for (const Entry &entry : entries) {
        if (total <= limitBytes * 3 / 4)
            break;
        if (QFile::remove(entry.path))
            total -= entry.size;
    }
}

}  // namespace vetro

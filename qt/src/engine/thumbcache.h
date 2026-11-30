// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QString>
#include <filesystem>
#include <mutex>

namespace vetro {

// What identifies a thumbnail: a changed file or another edge is another entry.
struct ThumbKey {
    std::filesystem::path path;
    qint64 size = 0;
    qint64 modified = 0;
    int edge = 0;
    int rendition = 0;
    QString member;
};

// Thumbnails on disk, in the user's cache folder, so a library opens without
// decoding every photo again. Safe to call from any thread.
class ThumbCache {
public:
    static ThumbCache &instance();

    QImage load(const ThumbKey &key);
    // JPEG for opaque photos, PNG when transparency has to survive.
    void store(const ThumbKey &key, const QImage &image, bool alpha);
    // Deletes the oldest entries once the folder is above its limit.
    void prune(qint64 limitBytes = 1LL << 30);
    QString folder() const { return folder_; }

private:
    ThumbCache();
    QString fileFor(const ThumbKey &key, bool alpha) const;

    QString folder_;
    std::mutex pruneMutex_;
};

}  // namespace vetro

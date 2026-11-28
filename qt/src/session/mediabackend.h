// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QUrl>

class QQmlEngine;

namespace vetro {

// Smart Gallery classes, in the order of the TinyNeXt model outputs.
enum class SmartClass : int { Unknown = -1, Photo, Screenshot, Document, Icon, Artwork, Other };

struct AssetInfo {
    QString id;      // Stable while the asset exists. It is never a row number.
    QString name;
    QUrl thumbnail;  // Any URL a QML Image can load, e.g. an image provider.
    QString folder;  // Absolute folder that holds the file, '/' separators.
    QString extension;  // Lower case, without the dot.
    qint64 size = 0;      // Bytes.
    qint64 modified = 0;  // Milliseconds since the epoch, UTC.
    QString videoPath;    // Native local file, only for catalogued videos.
    QString filePath;     // Native local file, empty for synthetic assets.
};

// Interface shared by the synthetic gallery and the real file backend.
//
// Threading: methods are called on the object's thread. frameReady and
// frameFailed may be emitted from any thread, and from inside requestFrame().
// The catalog and category signals must be emitted on the object's thread.
//
// The catalog only grows while a library scan runs: rows that exist keep their
// asset, so a reset never moves what the viewer shows.
class MediaBackend : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    // Catalog, in the library's natural order.
    virtual int assetCount() const = 0;
    virtual AssetInfo assetAt(int index) const = 0;
    virtual int indexOf(const QString &id) const = 0;  // -1 when unknown

    // The folder the library was opened on; empty for the synthetic gallery.
    virtual QString rootFolder() const { return {}; }
    virtual bool scanning() const { return false; }

    // Smart Gallery decision for an asset. Unknown until it has been classified.
    virtual SmartClass smartClass(int index) const { Q_UNUSED(index) return SmartClass::Unknown; }
    virtual bool smartAvailable() const { return false; }
    virtual QString smartStatus() const { return {}; }

    // Decoding. `request` is unique and increasing. Answer with frameReady or
    // frameFailed carrying the same number. A late answer is harmless: the
    // session ignores every number except the latest.
    virtual void requestFrame(quint64 request, const QString &id) = 0;
    // A hint that the answer is no longer wanted, so work can stop early.
    virtual void cancelFrame(quint64 request) { Q_UNUSED(request) }

    // Drops caches that can be rebuilt; called when the window is hidden or
    // the system runs short of memory.
    virtual void trimMemory() {}

    // Hook for registering thumbnail image providers.
    virtual void install(QQmlEngine &engine) { Q_UNUSED(engine) }

signals:
    void frameReady(quint64 request, const QImage &frame);
    void frameFailed(quint64 request, const QString &message);
    // Emit as a pair around any change to the catalog.
    void assetsAboutToChange();
    void assetsChanged();
    void scanningChanged();
    // Some smart classes became known or changed.
    void smartChanged();
};

}  // namespace vetro

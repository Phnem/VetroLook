// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QUrl>

class QQmlEngine;

namespace vetro {

struct AssetInfo {
    QString id;      // Stable while the asset exists. It is never a row number.
    QString name;
    QUrl thumbnail;  // Any URL a QML Image can load, e.g. an image provider.
};

// The one seam between the shell and whatever supplies media. The synthetic
// DemoBackend implements it today; the engine adapter implements it later.
//
// Threading: methods are called on the object's thread. frameReady and
// frameFailed may be emitted from any thread, and from inside requestFrame().
// The two catalog signals must be emitted on the object's thread.
class MediaBackend : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    // Catalog, in the library's natural order.
    virtual int assetCount() const = 0;
    virtual AssetInfo assetAt(int index) const = 0;
    virtual int indexOf(const QString &id) const = 0;  // -1 when unknown

    // Decoding. `request` is unique and increasing. Answer with frameReady or
    // frameFailed carrying the same number. A late answer is harmless: the
    // session ignores every number except the latest.
    virtual void requestFrame(quint64 request, const QString &id) = 0;
    // A hint that the answer is no longer wanted, so work can stop early.
    virtual void cancelFrame(quint64 request) { Q_UNUSED(request) }

    // Hook for registering thumbnail image providers.
    virtual void install(QQmlEngine &engine) { Q_UNUSED(engine) }

signals:
    void frameReady(quint64 request, const QImage &frame);
    void frameFailed(quint64 request, const QString &message);
    // Emit as a pair around any change to the catalog.
    void assetsAboutToChange();
    void assetsChanged();
};

}  // namespace vetro

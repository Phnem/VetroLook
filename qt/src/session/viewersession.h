// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QObject>
#include <QSize>
#include <QTemporaryFile>
#include <QThreadPool>
#include <atomic>
#include <memory>
#include <QVariantMap>
#include <QUrl>
#include <qqmlintegration.h>

#include "gallerymodel.h"
#include "mediabackend.h"

namespace vetro {

// What the interface knows about the open file. It owns the request numbering,
// so a stale decode result can never reach the screen, whatever the backend does.
class ViewerSession final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the application")
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY selectionChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY selectionChanged)
    Q_PROPERTY(QString title READ title NOTIFY selectionChanged)
    Q_PROPERTY(QUrl thumbnail READ thumbnail NOTIFY selectionChanged)
    Q_PROPERTY(QString videoPath READ videoPath NOTIFY selectionChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY selectionChanged)
    Q_PROPERTY(QUrl animationUrl READ animationUrl NOTIFY selectionChanged)
    Q_PROPERTY(QString motionPath READ motionPath NOTIFY motionChanged)
    Q_PROPERTY(bool favourite READ favourite NOTIFY favouriteChanged)
    Q_PROPERTY(QImage frame READ frame NOTIFY frameChanged)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY frameChanged)

public:
    enum State { Closed, Loading, Ready, Failed };
    Q_ENUM(State)

    ViewerSession(MediaBackend &backend, GalleryModel &gallery, QObject *parent = nullptr);
    ~ViewerSession() override;

    State state() const { return state_; }
    QString errorText() const { return errorText_; }
    QString currentId() const { return currentId_; }
    int currentRow() const { return gallery_.rowOf(currentId_); }
    QString title() const { return asset_.name; }
    QUrl thumbnail() const { return asset_.thumbnail; }
    QString videoPath() const { return asset_.videoPath; }
    QString filePath() const { return asset_.filePath; }
    QUrl animationUrl() const {
        return !asset_.filePath.isEmpty() && (asset_.extension == "gif" || asset_.extension == "webp")
            ? QUrl::fromLocalFile(asset_.filePath) : QUrl{};
    }
    QString motionPath() const { return motionPath_; }
    bool favourite() const { return gallery_.isFavourite(currentId_); }
    QImage frame() const { return frame_; }
    QSize frameSize() const { return frame_.size(); }

    Q_INVOKABLE void open(const QString &id);
    Q_INVOKABLE bool openVideoAddress(const QString &address);
    Q_INVOKABLE void openRow(int row);  // A row of the gallery model.
    Q_INVOKABLE void step(int offset);  // Neighbour in the gallery's order.
    Q_INVOKABLE void retry();
    Q_INVOKABLE void close();
    Q_INVOKABLE void toggleFavourite() { gallery_.toggleFavourite(currentId_); }
    Q_INVOKABLE QVariantMap details() const;
    Q_INVOKABLE void loadMetadata();

signals:
    void stateChanged();
    void selectionChanged();
    void frameChanged();
    void favouriteChanged();
    void metadataChanged();
    void motionChanged();

private:
    void request();
    void resetMediaDetails();
    void findMotion();
    void cancelPending();
    void setState(State state, const QString &errorText = {});
    void setFrame(const QImage &frame);
    void acceptFrame(quint64 request, const QImage &frame);
    void acceptFailure(quint64 request, const QString &message);
    void revalidate();

    MediaBackend &backend_;
    GalleryModel &gallery_;
    State state_ = Closed;
    QString errorText_;
    QString currentId_;
    AssetInfo asset_;
    QImage frame_;
    quint64 lastRequest_ = 0;
    quint64 pending_ = 0;  // 0 means no answer is expected.
    bool networkVideo_ = false;
    QThreadPool detailWorkers_;
    std::shared_ptr<std::atomic<bool>> detailsCancelled_ = std::make_shared<std::atomic<bool>>(false);
    QVariantMap metadata_;
    bool metadataRequested_ = false;
    QString motionPath_;
    std::unique_ptr<QTemporaryFile> motionFile_;
};

}  // namespace vetro

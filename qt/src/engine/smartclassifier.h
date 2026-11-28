// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "mediabackend.h"

#include <QList>
#include <QObject>
#include <QString>
#include <filesystem>
#include <memory>

namespace vetro {

// Smart Gallery: sorts the library into photos, screenshots, documents, icons,
// artwork and other images on one background core, with the 2.4.1 model and
// its conservative policy. Decisions are kept on disk per file version.
//
// Only confident decisions name a class; everything uncertain is a photo, so a
// filter that hides screenshots never hides a picture by guesswork.
class SmartClassifier : public QObject {
    Q_OBJECT
public:
    explicit SmartClassifier(QObject *parent = nullptr);
    ~SmartClassifier() override;

    bool available() const;
    QString status() const;
    // A remembered decision for this exact file version, or Unknown.
    SmartClass cached(const std::filesystem::path &path, qint64 size, qint64 modified) const;
    // Queues a file; its decision arrives through classified().
    void enqueue(int row, const std::filesystem::path &path, qint64 size, qint64 modified);

signals:
    // Delivered on this object's thread in batches, to keep grid resets rare.
    void classified(const QList<int> &rows, const QList<int> &classes);
    void statusChanged();

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace vetro

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "mediabackend.h"

#include <QThreadPool>
#include <atomic>
#include <filesystem>
#include <memory>
#include <thread>
#include <vector>

namespace vetro {

class SmartClassifier;
struct ScanEntry;

class EngineBackend : public MediaBackend {
public:
    // A folder opens as the library root. A file opens its folder, and
    // initialId() names the file so the caller can show it at once.
    enum class Scope { Library, Preview };
    explicit EngineBackend(const std::filesystem::path &folderOrFile, Scope scope = Scope::Library);
    static bool canPreview(const std::filesystem::path &file);
    ~EngineBackend() override;

    QString initialId() const { return initialId_; }

    int assetCount() const override;
    AssetInfo assetAt(int index) const override;
    int indexOf(const QString &id) const override;
    QString rootFolder() const override { return root_; }
    bool scanning() const override { return scanning_; }
    SmartClass smartClass(int index) const override;
    bool smartAvailable() const override;
    QString smartStatus() const override;
    void requestFrame(quint64 request, const QString &id) override;
    void cancelFrame(quint64 request) override;
    void trimMemory() override;
    void install(QQmlEngine &engine) override;

    // Waits for the library walk; used by tests and benchmarks.
    bool waitForScan(int milliseconds);

private:
    struct Catalog;
    struct Frames;
    struct Result;
    struct Pending;
    class PathIndex;
    class Thumbnails;

    void startLoad(int row, bool urgent);
    void finished(int row, quint64 token, const Result &result);
    void prefetchAround(int row);
    void keepNear(int row);
    void touch(int row);
    void flushPending();
    void appendAssets(std::vector<ScanEntry> entries);

    QString root_;
    QString initialId_;
    bool scanning_ = false;
    std::unique_ptr<Catalog> catalog_;
    std::shared_ptr<PathIndex> paths_;
    std::unique_ptr<Frames> frames_;
    std::shared_ptr<Pending> pending_;
    std::thread scanner_;
    std::unique_ptr<SmartClassifier> smart_;
    std::vector<qint8> classes_;
    QThreadPool pool_;      // the photo on screen; never queued behind neighbours
    QThreadPool prefetch_;  // neighbours
};

}  // namespace vetro

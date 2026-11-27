// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "mediabackend.h"

#include <QThreadPool>
#include <atomic>
#include <filesystem>
#include <memory>

namespace vetro {

class EngineBackend : public MediaBackend {
public:
    explicit EngineBackend(const std::filesystem::path &folder);
    ~EngineBackend() override;

    int assetCount() const override;
    AssetInfo assetAt(int index) const override;
    int indexOf(const QString &id) const override;
    void requestFrame(quint64 request, const QString &id) override;
    void cancelFrame(quint64 request) override;
    void install(QQmlEngine &engine) override;

private:
    struct Catalog;
    class Thumbnails;

    std::shared_ptr<Catalog> catalog_;
    QThreadPool pool_;
    quint64 activeRequest_ = 0;
    std::shared_ptr<std::atomic<bool>> cancelled_;
};

}  // namespace vetro

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QThreadPool>
#include <atomic>

#include "mediabackend.h"

namespace vetro {

// Synthetic media: no files are read. Names, thumbnails and frames are derived
// from the index, so every run shows the same library.
class DemoBackend final : public MediaBackend {
    Q_OBJECT
public:
    static constexpr int defaultCount = 50000;
    enum class Frames { Landscapes, Checkerboard };

    explicit DemoBackend(int count = defaultCount, QObject *parent = nullptr);
    ~DemoBackend() override;

    // Simulated decode time, so the loading state is observable.
    void setLatency(int milliseconds) { latency_ = milliseconds; }
    // A hard-edged pattern makes blur under the glass measurable.
    void setFrames(Frames frames) { frames_ = frames; }
    // Every thousandth item is "damaged", to exercise the error state.
    static bool isDamaged(int index) { return index % 1000 == 999; }

    int assetCount() const override { return count_; }
    AssetInfo assetAt(int index) const override;
    int indexOf(const QString &id) const override;
    void requestFrame(quint64 request, const QString &id) override;
    void cancelFrame(quint64 request) override;
    void install(QQmlEngine &engine) override;

private:
    const int count_;
    int latency_ = 90;
    Frames frames_ = Frames::Landscapes;
    std::atomic<quint64> obsolete_{0};  // Requests up to this number are unwanted.
    QThreadPool pool_;
};

}  // namespace vetro

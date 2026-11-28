// SPDX-License-Identifier: GPL-3.0-or-later
#include "demobackend.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QThread>
#include <cmath>
#include <limits>

namespace vetro {
namespace {

const auto idPrefix = QLatin1String("demo-");

QSize frameSizeOf(int index)
{
    return index % 7 == 3 ? QSize(1600, 2400) : QSize(2400, 1600);
}

QImage landscape(int seed, const QSize &size)
{
    QImage image(size, QImage::Format_RGB32);
    QPainter painter(&image);
    // A uniform scale keeps shapes round; portrait frames show the middle part.
    const double scale = std::max(size.width() / 1000.0, size.height() / 660.0);
    painter.translate((size.width() - 1000 * scale) / 2, (size.height() - 660 * scale) / 2);
    painter.scale(scale, scale);
    painter.setRenderHint(QPainter::Antialiasing);
    const int hue = (seed * 27 + 190) % 360;
    QLinearGradient sky(0, 0, 0, 470);
    sky.setColorAt(0, QColor::fromHsv(hue, 165, 114));
    sky.setColorAt(1, QColor::fromHsv((hue + 35) % 360, 55, 237));
    painter.fillRect(QRectF(0, 0, 1000, 660), sky);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(252, 228, 175, 210));
    painter.drawEllipse(QPointF(250 + (seed * 127) % 620, 110 + seed % 6 * 25), 47, 47);

    for (int layer = 0; layer < 5; ++layer) {
        const auto ridge = [seed, layer](double x) {
            return 300.0 + layer * 62 + 48 * std::sin(x / 186 + seed + layer)
                   + 35 * std::cos(x / 79 + seed * .6 + layer)
                   + 9 * std::cos(x / 13 + layer) + 6 * std::sin(x / 7.0);
        };
        QPainterPath profile(QPointF(0, ridge(0)));
        for (int x = 4; x <= 1000; x += 4)
            profile.lineTo(x, ridge(x));
        profile.lineTo(1000, 660);
        profile.lineTo(0, 660);
        profile.closeSubpath();
        QLinearGradient slope(0, 220, 200, 660);
        slope.setColorAt(0, QColor::fromHsv((hue + 38 + layer * 9) % 360, 80 + layer * 20, 215 - layer * 24));
        slope.setColorAt(1, QColor::fromHsv((hue + layer * 5) % 360, 110, 143 - layer * 23));
        painter.fillPath(profile, slope);
    }

    // Fine foreground features make a real blur easy to see.
    painter.setBrush(QColor(13, 25, 25, 164));
    for (int tree = 0; tree < 52; ++tree) {
        const int x = (tree * 97 + seed * 23) % 1000;
        const double y = 619 + 14 * std::sin(x / 95.0 + seed);
        const int h = 9 + (tree * 11) % 25;
        painter.drawPolygon(QPolygonF{{x - h * .23, y}, {double(x), y - h}, {x + h * .23, y}});
    }
    return image;
}

QImage checkerboard(const QSize &size)
{
    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::black);
    QPainter painter(&image);
    constexpr int cell = 24;
    for (int y = 0; y < size.height(); y += cell) {
        for (int x = (y / cell % 2) * cell; x < size.width(); x += cell * 2)
            painter.fillRect(x, y, cell, cell, Qt::white);
    }
    return image;
}

class ThumbnailProvider final : public QQuickImageProvider {
public:
    ThumbnailProvider() : QQuickImageProvider(Image, ForceAsynchronousImageLoading) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override
    {
        bool valid = false;
        const int index = id.toInt(&valid);
        if (!valid || index < 0)
            return {};
        const QSize natural = frameSizeOf(index);
        if (size)
            *size = natural;
        const QSize bounds = requestedSize.isEmpty() ? QSize(384, 384) : requestedSize;
        return landscape(index, natural.scaled(bounds, Qt::KeepAspectRatioByExpanding));
    }
};

}  // namespace

DemoBackend::DemoBackend(int count, QObject *parent)
    : MediaBackend(parent), count_(qMax(0, count))
{
    pool_.setMaxThreadCount(2);
}

DemoBackend::~DemoBackend()
{
    obsolete_ = std::numeric_limits<quint64>::max();
    pool_.waitForDone();
}

AssetInfo DemoBackend::assetAt(int index) const
{
    if (index < 0 || index >= count_)
        return {};
    const QString number = QStringLiteral("%1").arg(index + 1, 5, 10, QLatin1Char('0'));
    // Deterministic metadata, so sorting and filtering can be exercised offline.
    AssetInfo asset;
    asset.id = idPrefix + number;
    asset.name = (isDamaged(index) ? QStringLiteral("Damaged %1.jpg") : QStringLiteral("Landscape %1.jpg"))
                     .arg(number);
    asset.thumbnail = QUrl(QStringLiteral("image://demo/%1").arg(index));
    asset.folder = QStringLiteral("/Demo/Album %1").arg(index / 500 + 1, 3, 10, QLatin1Char('0'));
    asset.extension = QStringLiteral("jpg");
    asset.size = 200000 + qint64((index * 7919) % 9000) * 1000;
    // One photo every 37 minutes back from 1 Nov 2026.
    asset.modified = 1793491200000LL - qint64(index) * 37 * 60 * 1000;
    return asset;
}

int DemoBackend::indexOf(const QString &id) const
{
    if (!id.startsWith(idPrefix))
        return -1;
    bool valid = false;
    const int index = id.mid(idPrefix.size()).toInt(&valid) - 1;
    return valid && index >= 0 && index < count_ ? index : -1;
}

void DemoBackend::requestFrame(quint64 request, const QString &id)
{
    const int index = indexOf(id);
    pool_.start([this, request, index, latency = latency_, frames = frames_] {
        QThread::msleep(static_cast<unsigned long>(latency));
        if (request <= obsolete_)
            return;
        if (index < 0 || isDamaged(index)) {
            emit frameFailed(request, tr("The file is damaged or unsupported."));
            return;
        }
        const QSize size = frameSizeOf(index);
        emit frameReady(request, frames == Frames::Checkerboard ? checkerboard(size)
                                                                : landscape(index, size));
    });
}

void DemoBackend::cancelFrame(quint64 request)
{
    obsolete_ = request;
}

void DemoBackend::install(QQmlEngine &engine)
{
    engine.addImageProvider(QStringLiteral("demo"), new ThumbnailProvider);
}

}  // namespace vetro

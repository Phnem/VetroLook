#include "previewmodel.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace {
constexpr int sceneCount = 16;
constexpr auto frameWidth = 1440;
constexpr auto frameHeight = 960;

QString nameOf(int asset)
{
    return QObject::tr("Landscape %1.jpg").arg(asset + 1, 5, 10, QLatin1Char('0'));
}

QUrl sourceFor(int asset)
{
    return QUrl(QStringLiteral("image://landscapes/%1").arg(asset % sceneCount));
}

QImage landscape(int scene, const QSize &size)
{
    QImage image(size, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.scale(size.width() / 1000.0, size.height() / 660.0);
    painter.setRenderHint(QPainter::Antialiasing);
    const int hue = (scene * 27 + 190) % 360;
    QLinearGradient sky(0, 0, 0, 470);
    sky.setColorAt(0, QColor::fromHsv(hue, 165, 114));
    sky.setColorAt(1, QColor::fromHsv((hue + 35) % 360, 55, 237));
    painter.fillRect(QRectF(0, 0, 1000, 660), sky);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(252, 228, 175, 210));
    painter.drawEllipse(QPointF(250 + (scene * 127) % 620, 110 + scene % 6 * 25), 47, 47);

    for (int layer = 0; layer < 5; ++layer) {
        const auto ridge = [scene, layer](double x) {
            return 300.0 + layer * 62 + 48 * std::sin(x / 186 + scene + layer)
                   + 35 * std::cos(x / 79 + scene * .6 + layer)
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

    // Fine foreground features make changes from a real blur easy to spot.
    painter.setBrush(QColor(13, 25, 25, 164));
    for (int tree = 0; tree < 52; ++tree) {
        const int x = (tree * 97 + scene * 23) % 1000;
        const double y = 619 + 14 * std::sin(x / 95.0 + scene);
        const int h = 9 + (tree * 11) % 25;
        painter.drawPolygon(QPolygonF{{x - h * .23, y}, {double(x), y - h}, {x + h * .23, y}});
    }
    return image;
}
}

int PreviewModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : filtered_ ? static_cast<int>(matches_.size()) : assetCount;
}

int PreviewModel::assetAt(int row) const
{
    return filtered_ ? matches_[row] : row;
}

QVariant PreviewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count())
        return {};
    const int asset = assetAt(index.row());
    switch (role) {
    case AssetId: return QString::number(asset);
    case Qt::DisplayRole:
    case DisplayName: return nameOf(asset);
    case ThumbnailSource: return sourceFor(asset);
    default: return {};
    }
}

QHash<int, QByteArray> PreviewModel::roleNames() const
{
    return {{AssetId, "assetId"}, {DisplayName, "displayName"}, {ThumbnailSource, "thumbnailSource"}};
}

QString PreviewModel::currentId() const
{
    return currentRow_ < 0 ? QString() : QString::number(assetAt(currentRow_));
}

QString PreviewModel::title() const
{
    return currentRow_ < 0 ? QString() : nameOf(assetAt(currentRow_));
}

QUrl PreviewModel::frameSource() const
{
    return currentRow_ < 0 ? QUrl() : sourceFor(assetAt(currentRow_));
}

void PreviewModel::openRow(int row)
{
    if (row < 0 || row >= count()) {
        error_ = tr("This photo is unavailable.");
        emit statusChanged();
        return;
    }
    if (!error_.isEmpty()) {
        error_.clear();
        emit statusChanged();
    }
    if (currentRow_ == row)
        return;
    currentRow_ = row;
    emit selectionChanged();
}

void PreviewModel::step(int offset)
{
    if (currentRow_ >= 0)
        openRow(std::clamp(currentRow_ + offset, 0, count() - 1));
}

void PreviewModel::closePhoto()
{
    if (!error_.isEmpty()) {
        error_.clear();
        emit statusChanged();
    }
    if (currentRow_ < 0)
        return;
    currentRow_ = -1;
    emit selectionChanged();
}

void PreviewModel::search(const QString &text)
{
    closePhoto();
    beginResetModel();
    matches_.clear();
    filtered_ = !text.trimmed().isEmpty();
    if (filtered_) {
        const auto query = text.trimmed();
        for (int i = 0; i < assetCount; ++i) {
            if (nameOf(i).contains(query, Qt::CaseInsensitive))
                matches_.push_back(i);
        }
    }
    endResetModel();
    emit countChanged();
}

PreviewImages::PreviewImages()
    : QQuickImageProvider(Image, QQmlImageProviderBase::ForceAsynchronousImageLoading)
{
}

QImage PreviewImages::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    bool valid = false;
    const int scene = id.toInt(&valid);
    if (!valid || scene < 0 || scene >= sceneCount)
        return {};
    const QSize naturalSize(frameWidth, frameHeight);
    if (size)
        *size = naturalSize;
    const QSize renderSize = requestedSize.isValid()
        ? requestedSize.boundedTo(naturalSize) : naturalSize;
    return landscape(scene, renderSize);
}

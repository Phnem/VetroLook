// SPDX-License-Identifier: GPL-3.0-or-later
#include "enginebackend.h"
#include "image-files.h"

#include <QCryptographicHash>
#include <QFile>
#include <QHash>
#include <QQmlEngine>
#include <QQuickImageProvider>

#include <algorithm>
#include <stdexcept>

namespace vetro {
namespace {

QString idForPath(const std::filesystem::path &path)
{
    const auto &native = path.native();
    const QByteArray bytes = QByteArray::fromRawData(
        reinterpret_cast<const char *>(native.data()),
        qsizetype(native.size() * sizeof(std::filesystem::path::value_type)));
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString displayName(const std::filesystem::path &path)
{
    const auto name = path.filename().native();
#ifdef _WIN32
    return QString::fromStdWString(name);
#else
    return QFile::decodeName(QByteArray(name.data(), qsizetype(name.size())));
#endif
}

QImage toImage(std::shared_ptr<Image> frame)
{
    if (!frame)
        return {};
    auto *retained = new std::shared_ptr<Image>(std::move(frame));
    const auto &image = **retained;
    // The engine supplies premultiplied BGRA. On the supported little-endian
    // targets Qt can upload the same bytes while this shared owner stays alive.
    return QImage(image.pixels.data(), int(image.w), int(image.h), qsizetype(image.w) * 4,
                  QImage::Format_ARGB32_Premultiplied,
                  [](void *owner) { delete static_cast<std::shared_ptr<Image> *>(owner); }, retained);
}

QString messageFor(ImageOpenError error)
{
    if (error == ImageOpenError::Unavailable)
        return QObject::tr("This photo could not be read.");
    if (error == ImageOpenError::Unsupported)
        return QObject::tr("This image format is unavailable in this preview.");
    return QObject::tr("This photo could not be decoded.");
}

}  // namespace

struct EngineBackend::Catalog {
    std::vector<std::filesystem::path> paths;
    std::vector<AssetInfo> assets;
    QHash<QString, int> rows;
};

class EngineBackend::Thumbnails : public QQuickImageProvider {
public:
    explicit Thumbnails(std::shared_ptr<const Catalog> catalog)
        : QQuickImageProvider(Image, QQmlImageProviderBase::ForceAsynchronousImageLoading)
        , catalog_(std::move(catalog))
    {}

    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override
    {
        const int row = catalog_->rows.value(id, -1);
        if (row < 0)
            return {};
        const int edge = std::clamp(std::max(requested.width(), requested.height()), 256, 512);
        QImage image = toImage(OpenImagePreview(catalog_->paths[row], unsigned(edge)).frame);
        if (image.isNull()) {
            // Keep the existing tile background for an unavailable thumbnail.
            // Opening the photo still reports the underlying decode failure.
            image = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
        }
        if (size)
            *size = image.size();
        return image;
    }

private:
    std::shared_ptr<const Catalog> catalog_;
};

EngineBackend::EngineBackend(const std::filesystem::path &folder)
    : catalog_(std::make_shared<Catalog>())
{
    std::error_code error;
    catalog_->paths = ListImageFiles(folder, error);
    if (error)
        throw std::runtime_error("Could not scan the photo folder.");
    catalog_->assets.reserve(catalog_->paths.size());
    for (const auto &path : catalog_->paths) {
        const QString id = idForPath(path);
        catalog_->rows.insert(id, int(catalog_->assets.size()));
        catalog_->assets.push_back({id, displayName(path),
                                   QUrl(QStringLiteral("image://vetro-engine/") + id)});
    }
    pool_.setMaxThreadCount(2);
}

EngineBackend::~EngineBackend()
{
    cancelFrame(activeRequest_);
    pool_.waitForDone();
}

int EngineBackend::assetCount() const
{
    return int(catalog_->assets.size());
}

AssetInfo EngineBackend::assetAt(int index) const
{
    return index >= 0 && index < assetCount() ? catalog_->assets[index] : AssetInfo{};
}

int EngineBackend::indexOf(const QString &id) const
{
    return catalog_->rows.value(id, -1);
}

void EngineBackend::requestFrame(quint64 request, const QString &id)
{
    cancelFrame(activeRequest_);
    const int row = indexOf(id);
    if (row < 0) {
        emit frameFailed(request, tr("This photo is unavailable."));
        return;
    }
    activeRequest_ = request;
    cancelled_ = std::make_shared<std::atomic<bool>>(false);
    pool_.start([this, request, path = catalog_->paths[row], cancelled = cancelled_] {
        auto result = OpenImagePreview(path, ScreenEdgeFor(1920), [cancelled] { return cancelled->load(); });
        if (!cancelled->load()) {
            QMetaObject::invokeMethod(this, [this, request, result = std::move(result)] {
                if (activeRequest_ != request)
                    return;
                activeRequest_ = 0;
                cancelled_.reset();
                if (result.frame)
                    emit frameReady(request, toImage(result.frame));
                else
                    emit frameFailed(request, messageFor(result.error));
            }, Qt::QueuedConnection);
        }
    });
}

void EngineBackend::cancelFrame(quint64 request)
{
    if (request != activeRequest_ || !cancelled_)
        return;
    cancelled_->store(true);
    cancelled_.reset();
    activeRequest_ = 0;
    pool_.clear();
}

void EngineBackend::install(QQmlEngine &engine)
{
    engine.addImageProvider(QStringLiteral("vetro-engine"), new Thumbnails(catalog_));
}

}  // namespace vetro

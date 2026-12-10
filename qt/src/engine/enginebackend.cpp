// SPDX-License-Identifier: GPL-3.0-or-later
#include "enginebackend.h"
#include "image-files.h"
#include "media.h"
#include "media-file.h"
#include "mediaimage.h"
#include "smartclassifier.h"
#include "thumbcache.h"
#ifdef VETRO_QT_HAS_VIDEO
#include "video-preview.h"
#endif

#include <QColorSpace>
#include <QCoreApplication>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QReadWriteLock>
#include <QRunnable>
#include <QThread>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace vetro {

struct ScanEntry {
    std::filesystem::path path;
    qint64 size = 0;
    qint64 modified = 0;
    QString member;
    qint64 memberSize = 0;
};

namespace {

QString idForPath(const std::filesystem::path &path)
{
    const auto &native = path.native();
    const QByteArray bytes = QByteArray::fromRawData(
        reinterpret_cast<const char *>(native.data()),
        qsizetype(native.size() * sizeof(std::filesystem::path::value_type)));
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString toQString(const std::filesystem::path::string_type &native)
{
#ifdef _WIN32
    return QString::fromStdWString(native);
#else
    return QFile::decodeName(QByteArray(native.data(), qsizetype(native.size())));
#endif
}

QString folderOf(const std::filesystem::path &path)
{
    return QDir::fromNativeSeparators(toQString(path.parent_path().native()));
}

qint64 millisecondsOf(std::filesystem::file_time_type time)
{
    const auto system = std::chrono::clock_cast<std::chrono::system_clock>(time);
    return std::chrono::duration_cast<std::chrono::milliseconds>(system.time_since_epoch()).count();
}

ScanEntry entryFor(const std::filesystem::path &path)
{
    ScanEntry entry{path};
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (!error)
        entry.size = qint64(size);
    const auto time = std::filesystem::last_write_time(path, error);
    if (!error)
        entry.modified = millisecondsOf(time);
    return entry;
}

bool videoFile(const std::filesystem::path &path)
{
#ifdef VETRO_QT_HAS_VIDEO
    return KindFromExtension(path) == MediaKind::Video;
#else
    (void)path;
    return false;
#endif
}

QString entryId(const ScanEntry &entry)
{
    const QString fileId = idForPath(entry.path);
    if (entry.member.isEmpty())
        return fileId;
    return QString::fromLatin1(QCryptographicHash::hash(fileId.toLatin1() + entry.member.toUtf8(),
                                                       QCryptographicHash::Sha256).toHex());
}

bool catalogVideo(const std::filesystem::path &path)
{
    if (!videoFile(path))
        return false;
    if (toQString(path.extension().native()).compare(QLatin1String(".ts"), Qt::CaseInsensitive) != 0)
        return true;
    // TypeScript and MPEG transport streams share an extension.
    uint8_t header[HeaderProbeBytes];
    const auto length = ReadMediaHeader(path, header);
    return length && RouteForBytes(header, length).IsVideo();
}

bool catalogImage(const std::filesystem::path &path)
{
    return imageSuffixes().contains(toQString(path.extension().native()).mid(1).toLower());
}

std::vector<std::filesystem::path> listAssets(const std::filesystem::path &folder, std::error_code &error)
{
    std::vector<std::filesystem::path> paths;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        std::error_code entryError;
        if (it->is_regular_file(entryError) && (catalogImage(it->path()) || catalogVideo(it->path())))
            paths.push_back(it->path());
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

// Folders nobody keeps photos in, and that are large enough to slow the walk.
bool skipFolder(const std::filesystem::path &folder)
{
    const auto name = folder.filename().native();
    if (name.empty())
        return false;
    if (name[0] == '.' || name[0] == '$')
        return true;
    const QString text = toQString(name).toLower();
    static const QStringList skipped{QStringLiteral("node_modules"), QStringLiteral("appdata"),
                                     QStringLiteral("__pycache__"), QStringLiteral("system volume information")};
    return skipped.contains(text);
}

ImageOpenResult decodePicture(const ScanEntry &entry, unsigned edge, const DecodeCancelled &cancelled)
{
    const auto path = toQString(entry.path.native());
    const auto picture = entry.member.isEmpty()
        ? readMediaPicture(path, edge, cancelled)
        : readArchivePicture(path, entry.member, entry.memberSize, edge, cancelled);
    if (cancelled())
        return {{}, ImageOpenError::Cancelled};
    if (picture.image.isNull())
        return {{}, ImageOpenError::DecodeFailed};
    const auto pixels = picture.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    auto frame = std::make_shared<Image>();
    frame->w = unsigned(pixels.width());
    frame->h = unsigned(pixels.height());
    frame->sourceW = unsigned(picture.originalSize.width());
    frame->sourceH = unsigned(picture.originalSize.height());
    frame->hasAlpha = picture.image.hasAlphaChannel();
    frame->pixels.resize(size_t(pixels.sizeInBytes()));
    std::memcpy(frame->pixels.data(), pixels.constBits(), frame->pixels.size());
    return {std::move(frame), ImageOpenError::None};
}

QImage toImage(std::shared_ptr<Image> frame)
{
    if (!frame)
        return {};
    auto *retained = new std::shared_ptr<Image>(std::move(frame));
    const auto &image = **retained;
    // The engine supplies premultiplied BGRA. On the supported little-endian
    // targets Qt can upload the same bytes while this shared owner stays alive.
    QImage result(image.pixels.data(), int(image.w), int(image.h), qsizetype(image.w) * 4,
                  QImage::Format_ARGB32_Premultiplied,
                  [](void *owner) { delete static_cast<std::shared_ptr<Image> *>(owner); }, retained);
    result.setColorSpace(QColorSpace::SRgb);
    result.setText(QStringLiteral("VetroSourceWidth"), QString::number(image.SourceW()));
    result.setText(QStringLiteral("VetroSourceHeight"), QString::number(image.SourceH()));
    return result;
}

QString messageFor(ImageOpenError error)
{
    if (error == ImageOpenError::Unavailable)
        return QObject::tr("This photo could not be read.");
    if (error == ImageOpenError::Unsupported)
        return QObject::tr("This image format is unavailable in this preview.");
    return QObject::tr("This photo could not be decoded.");
}

// Memory the frame cache may use: a slice of what is free now, so a machine
// that is short of memory keeps fewer decoded photos.
int frameBudget()
{
    qint64 available = 0;
#ifdef _WIN32
    MEMORYSTATUSEX status{sizeof(status)};
    if (GlobalMemoryStatusEx(&status))
        available = qint64(status.ullAvailPhys);
#else
    const long pages = sysconf(_SC_AVPHYS_PAGES), page = sysconf(_SC_PAGESIZE);
    if (pages > 0 && page > 0)
        available = qint64(pages) * page;
#endif
    constexpr qint64 frameBytes = 2560LL * 1707 * 4;
    const qint64 budget = std::clamp<qint64>(available / 24, 96LL << 20, 480LL << 20);
    return int(std::clamp<qint64>(budget / frameBytes, 5, 24));
}

}  // namespace

// Ids to files, readable from the thumbnail workers while the scan appends.
class EngineBackend::PathIndex {
public:
    using Entry = ScanEntry;
    void insert(const QString &id, Entry entry)
    {
        QWriteLocker lock(&lock_);
        entries_.insert(id, std::move(entry));
    }
    bool find(const QString &id, Entry &entry) const
    {
        QReadLocker lock(&lock_);
        const auto found = entries_.constFind(id);
        if (found == entries_.cend())
            return false;
        entry = *found;
        return true;
    }

private:
    mutable QReadWriteLock lock_;
    QHash<QString, Entry> entries_;
};

struct EngineBackend::Catalog {
    std::vector<ScanEntry> entries;
    std::vector<AssetInfo> assets;
    QHash<QString, int> rows;
};

// Files found by the walk and not yet in the catalog.
struct EngineBackend::Pending {
    std::mutex mutex;
    std::condition_variable done;
    std::vector<ScanEntry> entries;
    bool finished = false;
    bool flushQueued = false;
    std::atomic<bool> stop{false};
};

namespace {

// One thumbnail: from the disk cache when it is there, otherwise decoded by
// the engine and written back. Runs on the provider's pool.
class ThumbnailResponse final : public QQuickImageResponse, public QRunnable {
public:
    ThumbnailResponse(ScanEntry entry, int edge, std::filesystem::path videoDirectory)
        : entry_(std::move(entry)), videoDirectory_(std::move(videoDirectory)), edge_(edge)
    {
        setAutoDelete(false);
    }

    void run() override
    {
        if (!cancelled_.load() && !entry_.path.empty()) {
            const ThumbKey key{entry_.path, entry_.size, entry_.modified, edge_,
                               videoDirectory_.empty() ? 3 : 2, entry_.member};
            image_ = ThumbCache::instance().load(key);
            if (image_.isNull() && !cancelled_.load()) {
                const auto cancelled = [this] { return cancelled_.load(); };
                std::shared_ptr<Image> frame;
                if (videoDirectory_.empty())
                    frame = decodePicture(entry_, unsigned(edge_), cancelled).frame;
#ifdef VETRO_QT_HAS_VIDEO
                else
                    frame = VideoPreview::cover(videoDirectory_, entry_.path, unsigned(edge_), cancelled);
#endif
                if (frame && !cancelled()) {
                    const bool alpha = frame->hasAlpha;
                    image_ = toImage(std::move(frame));
                    ThumbCache::instance().store(key, image_, alpha);
                }
            }
        }
        if (image_.isNull()) {
            // Keep the tile background for an unavailable thumbnail. Opening
            // the photo still reports the underlying decode failure.
            image_ = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
            image_.fill(Qt::transparent);
        }
        emit finished();
    }

    QQuickTextureFactory *textureFactory() const override
    {
        return QQuickTextureFactory::textureFactoryForImage(image_);
    }
    void cancel() override { cancelled_.store(true); }

private:
    ScanEntry entry_;
    std::filesystem::path videoDirectory_;
    int edge_;
    QImage image_;
    std::atomic<bool> cancelled_{false};
};

}  // namespace

// Every core but one decodes thumbnails, below the priority of the interface.
class EngineBackend::Thumbnails final : public QQuickAsyncImageProvider {
public:
    explicit Thumbnails(std::shared_ptr<const PathIndex> paths) : paths_(std::move(paths))
    {
        pool_.setMaxThreadCount(std::max(2, QThread::idealThreadCount() - 1));
        pool_.setThreadPriority(QThread::LowPriority);
        pool_.setExpiryTimeout(4000);
        videoPool_.setMaxThreadCount(2);
        videoPool_.setThreadPriority(QThread::LowPriority);
        videoPool_.setExpiryTimeout(4000);
    }
    ~Thumbnails() override
    {
        pool_.waitForDone();
        videoPool_.waitForDone();
    }

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requested) override
    {
        constexpr QLatin1StringView videoPrefix("video/");
        const bool video = id.startsWith(videoPrefix);
        PathIndex::Entry entry;
        paths_->find(video ? id.mid(videoPrefix.size()) : id, entry);
        const int edge = video ? 384 : std::clamp(std::max(requested.width(), requested.height()), 256, 512);
        auto *response = new ThumbnailResponse(std::move(entry), edge,
                                               video ? videoDirectory_ : std::filesystem::path{});
        (video ? videoPool_ : pool_).start(response);
        return response;
    }

private:
    std::shared_ptr<const PathIndex> paths_;
    QThreadPool pool_;
    QThreadPool videoPool_;
    const std::filesystem::path videoDirectory_{QCoreApplication::applicationDirPath().toStdU16String()};
};

// Frames decoded for the viewer, keyed by catalog row. Only the GUI thread
// touches this; workers decode and post their result back. Rows never move:
// the catalog only grows.
struct EngineBackend::Frames {
    struct Slot {
        std::shared_ptr<Image> frame;
        quint64 loading = 0;  // token of the decode in flight, 0 when idle
        std::shared_ptr<std::atomic<bool>> cancelled, started;
    };
    QHash<int, Slot> entries;
    QList<int> recent;  // rows holding a frame, most recently shown first
    quint64 activeRequest = 0;
    quint64 nextToken = 0;
    int activeRow = -1;
    int lastRow = -1;
    int direction = 1;
    int capacity = 6;
};

struct EngineBackend::Result : ImageOpenResult {};

namespace {
// Rows within Reach of the open photo are never evicted or cancelled.
constexpr int Reach = 2;
}

bool EngineBackend::canPreview(const std::filesystem::path &file)
{
    std::error_code error;
    return !file.empty() && std::filesystem::is_regular_file(file, error) &&
           (catalogImage(file) || archiveSuffixes().contains(toQString(file.extension().native()).mid(1).toLower())
            || catalogVideo(file));
}

EngineBackend::EngineBackend(const std::filesystem::path &folderOrFile, Scope scope)
    : catalog_(std::make_unique<Catalog>()), paths_(std::make_shared<PathIndex>()),
      frames_(std::make_unique<Frames>()), pending_(std::make_shared<Pending>())
{
    std::error_code error;
    auto target = std::filesystem::absolute(folderOrFile, error).lexically_normal();
    if (error)
        throw std::runtime_error("Could not open the photo folder.");
    std::filesystem::path file;
    if (std::filesystem::is_regular_file(target, error)) {
        file = target;
        target = target.parent_path();
    }
    if (!target.has_filename() && target.has_parent_path() && target != target.root_path())
        target = target.parent_path();
    pool_.setMaxThreadCount(2);
    prefetch_.setMaxThreadCount(2);
    prefetch_.setThreadPriority(QThread::LowPriority);
    frames_->capacity = frameBudget();

    const bool archiveFile = !file.empty() &&
        archiveSuffixes().contains(toQString(file.extension().native()).mid(1).toLower());
    const auto readArchive = [file](const DecodeCancelled &cancel = {}) {
        const auto archive = entryFor(file);
        std::vector<ScanEntry> entries;
        for (const auto &picture : archivePictures(toQString(file.native()), cancel)) {
            auto entry = archive;
            entry.member = picture.name;
            entry.memberSize = picture.size;
            entries.push_back(std::move(entry));
        }
        return entries;
    };

    if (scope == Scope::Preview) {
        if (file.empty() || (!archiveFile && !catalogImage(file) && !catalogVideo(file)))
            throw std::runtime_error("The selected file is not supported.");
        if (archiveFile) {
            scanning_ = true;
            scanner_ = std::thread([this, readArchive] {
                auto entries = readArchive([this] { return pending_->stop.load(); });
                QMetaObject::invokeMethod(this, [this, entries = std::move(entries)]() mutable {
                    if (!entries.empty()) {
                        initialId_ = entryId(entries.front());
                        emit assetsAboutToChange();
                        appendAssets(std::move(entries));
                        emit assetsChanged();
                    }
                    scanning_ = false;
                    emit scanningChanged();
                }, Qt::QueuedConnection);
            });
        } else {
            initialId_ = idForPath(file);
            appendAssets({entryFor(file)});
            pending_->finished = true;
        }
        return;
    }

    smart_ = std::make_unique<SmartClassifier>();
    if (archiveFile) {
        root_ = folderOf(file);
        auto entries = readArchive();
        if (entries.empty())
            throw std::runtime_error("The archive does not contain any readable images.");
        initialId_ = entryId(entries.front());
        appendAssets(std::move(entries));
        pending_->finished = true;
        return;
    }

    // The folder itself is listed at once, so the first window is never empty.
    const auto first = listAssets(target, error);
    if (error)
        throw std::runtime_error("Could not scan the photo folder.");
    root_ = QDir::fromNativeSeparators(toQString(target.native()));
    std::vector<ScanEntry> entries;
    entries.reserve(first.size());
    for (const auto &path : first)
        entries.push_back(entryFor(path));
    appendAssets(std::move(entries));
    if (!file.empty()) {
        initialId_ = idForPath(file);
        if (indexOf(initialId_) < 0)
            initialId_.clear();
    }

    connect(smart_.get(), &SmartClassifier::classified, this,
            [this](const QList<int> &rows, const QList<int> &classes) {
        bool changed = false;
        for (qsizetype i = 0; i < rows.size() && i < classes.size(); ++i) {
            const int row = rows[i];
            if (row >= 0 && size_t(row) < classes_.size() && classes_[size_t(row)] != classes[i]) {
                classes_[size_t(row)] = qint8(classes[i]);
                changed = true;
            }
        }
        if (changed)
            emit smartChanged();
    });
    connect(smart_.get(), &SmartClassifier::statusChanged, this, &MediaBackend::smartChanged);

    // Subfolders are walked in the background and arrive in batches.
    scanning_ = true;
    scanner_ = std::thread([this, pending = pending_, target] {
#ifdef _WIN32
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
#endif
        std::error_code walkError;
        auto lastFlush = std::chrono::steady_clock::now();
        std::filesystem::recursive_directory_iterator it(
            target, std::filesystem::directory_options::skip_permission_denied, walkError);
        for (std::filesystem::recursive_directory_iterator end; !walkError && it != end && !pending->stop.load();
             it.increment(walkError)) {
            std::error_code entryError;
            if (!it->is_directory(entryError))
                continue;
            if (it->is_symlink(entryError) || skipFolder(it->path())) {
                it.disable_recursion_pending();
                continue;
            }
            std::error_code listError;
            const auto files = listAssets(it->path(), listError);
            if (listError || files.empty())
                continue;
            std::vector<ScanEntry> found;
            found.reserve(files.size());
            for (const auto &path : files)
                found.push_back(entryFor(path));
            const auto now = std::chrono::steady_clock::now();
            std::lock_guard lock(pending->mutex);
            pending->entries.insert(pending->entries.end(), std::make_move_iterator(found.begin()),
                                    std::make_move_iterator(found.end()));
            // Batches keep a reset of a 50 000 photo grid rare.
            if (!pending->flushQueued && now - lastFlush > std::chrono::milliseconds(400)) {
                pending->flushQueued = true;
                lastFlush = now;
                QMetaObject::invokeMethod(this, [this] { flushPending(); }, Qt::QueuedConnection);
            }
        }
        if (!pending->stop.load())
            ThumbCache::instance().prune();
        std::lock_guard lock(pending->mutex);
        pending->finished = true;
        pending->done.notify_all();
        if (!pending->stop.load())
            QMetaObject::invokeMethod(this, [this] { flushPending(); }, Qt::QueuedConnection);
    });
}

EngineBackend::~EngineBackend()
{
    pending_->stop.store(true);
    if (scanner_.joinable())
        scanner_.join();
    smart_.reset();
    for (auto &slot : frames_->entries) {
        if (slot.cancelled)
            slot.cancelled->store(true);
    }
    pool_.clear();
    prefetch_.clear();
    pool_.waitForDone();
    prefetch_.waitForDone();
}

bool EngineBackend::waitForScan(int milliseconds)
{
    {
        std::unique_lock lock(pending_->mutex);
        if (!pending_->done.wait_for(lock, std::chrono::milliseconds(milliseconds),
                                     [this] { return pending_->finished; }))
            return false;
    }
    flushPending();
    return true;
}

void EngineBackend::flushPending()
{
    std::vector<ScanEntry> entries;
    bool finished = false;
    {
        std::lock_guard lock(pending_->mutex);
        entries.swap(pending_->entries);
        pending_->flushQueued = false;
        finished = pending_->finished;
    }
    if (!entries.empty()) {
        emit assetsAboutToChange();
        appendAssets(std::move(entries));
        emit assetsChanged();
    }
    if (finished && scanning_) {
        scanning_ = false;
        emit scanningChanged();
    }
}

void EngineBackend::appendAssets(std::vector<ScanEntry> entries)
{
    auto &c = *catalog_;
    c.entries.reserve(c.entries.size() + entries.size());
    c.assets.reserve(c.assets.size() + entries.size());
    for (auto &entry : entries) {
        const QString id = entryId(entry);
        if (c.rows.contains(id))
            continue;
        const int row = int(c.assets.size());
        AssetInfo asset;
        asset.id = id;
        const bool archived = !entry.member.isEmpty();
        asset.name = archived ? entry.member : toQString(entry.path.filename().native());
        if (!archived)
            asset.filePath = toQString(entry.path.native());
        const bool photo = archived || !videoFile(entry.path);
        if (!photo) {
            asset.videoPath = asset.filePath;
#ifdef VETRO_QT_HAS_VIDEO
            asset.thumbnail = QUrl(QStringLiteral("image://vetro-engine/video/") + id);
#endif
        } else {
            asset.thumbnail = QUrl(QStringLiteral("image://vetro-engine/") + id);
        }
        asset.folder = folderOf(entry.path);
        asset.extension = QFileInfo(asset.name).suffix().toLower();
        if (asset.extension == QLatin1String("jpeg") || asset.extension == QLatin1String("jfif"))
            asset.extension = QStringLiteral("jpg");
        asset.size = archived ? entry.memberSize : entry.size;
        asset.modified = entry.modified;
        c.rows.insert(id, row);
        c.assets.push_back(asset);
        c.entries.push_back(entry);
        if (!asset.thumbnail.isEmpty())
            paths_->insert(id, entry);
        const bool classify = smart_ && photo && !archived && PreviewExtension(entry.path);
        const SmartClass known = classify ? smart_->cached(entry.path, entry.size, entry.modified) : SmartClass::Unknown;
        classes_.push_back(qint8(known));
        if (classify && known == SmartClass::Unknown)
            smart_->enqueue(row, entry.path, entry.size, entry.modified);
    }
}

int EngineBackend::assetCount() const
{
    return int(catalog_->assets.size());
}

AssetInfo EngineBackend::assetAt(int index) const
{
    return index >= 0 && index < assetCount() ? catalog_->assets[size_t(index)] : AssetInfo{};
}

int EngineBackend::indexOf(const QString &id) const
{
    return catalog_->rows.value(id, -1);
}

SmartClass EngineBackend::smartClass(int index) const
{
    return index >= 0 && size_t(index) < classes_.size() ? SmartClass(classes_[size_t(index)])
                                                         : SmartClass::Unknown;
}

bool EngineBackend::smartAvailable() const
{
    return smart_ && smart_->available();
}

QString EngineBackend::smartStatus() const
{
    return smart_ ? smart_->status() : QString{};
}

void EngineBackend::requestFrame(quint64 request, const QString &id)
{
    auto &f = *frames_;
    const int row = indexOf(id);
    if (row < 0) {
        emit frameFailed(request, tr("This photo is unavailable."));
        return;
    }
    if (f.lastRow >= 0 && row != f.lastRow)
        f.direction = row < f.lastRow ? -1 : 1;
    f.lastRow = row;
    f.activeRow = row;
    keepNear(row);

    auto found = f.entries.find(row);
    if (found != f.entries.end() && found->frame) {
        // touch() may evict other rows, and a QHash erase can move entries.
        auto frame = found->frame;
        f.activeRequest = 0;
        touch(row);
        emit frameReady(request, toImage(std::move(frame)));
        prefetchAround(row);
        return;
    }
    f.activeRequest = request;
    // A neighbour's decode that has not left the queue would wait behind the
    // other neighbours; restart it at the front instead.
    if (found == f.entries.end() || !found->loading || !found->started->load()) {
        if (found != f.entries.end() && found->cancelled)
            found->cancelled->store(true);
        startLoad(row, true);
    }
}

void EngineBackend::cancelFrame(quint64 request)
{
    auto &f = *frames_;
    if (!request || request != f.activeRequest)
        return;
    f.activeRequest = 0;
    auto found = f.entries.find(f.activeRow);
    if (found != f.entries.end() && found->cancelled)
        found->cancelled->store(true);
}

void EngineBackend::startLoad(int row, bool urgent)
{
    auto &slot = frames_->entries[row];
    const quint64 token = ++frames_->nextToken;
    slot.loading = token;
    slot.cancelled = std::make_shared<std::atomic<bool>>(false);
    slot.started = std::make_shared<std::atomic<bool>>(false);
    (urgent ? pool_ : prefetch_).start([this, row, token, entry = catalog_->entries[size_t(row)],
                                        cancelled = slot.cancelled, started = slot.started] {
        started->store(true);
        Result result;
        if (cancelled->load())
            result.error = ImageOpenError::Cancelled;
        else
            static_cast<ImageOpenResult &>(result) =
                decodePicture(entry, ScreenEdgeFor(1920), [cancelled] { return cancelled->load(); });
        QMetaObject::invokeMethod(this, [this, row, token, result = std::move(result)] {
            finished(row, token, result);
        }, Qt::QueuedConnection);
    });
}

void EngineBackend::finished(int row, quint64 token, const Result &result)
{
    auto &f = *frames_;
    auto found = f.entries.find(row);
    if (found == f.entries.end() || found->loading != token)
        return;  // superseded by a newer decode of the same row
    found->loading = 0;
    found->cancelled.reset();
    found->started.reset();
    if (result.frame) {
        found->frame = result.frame;
        touch(row);
    } else if (!found->frame) {
        // Failures are not remembered, so Retry decodes the file again.
        f.entries.erase(found);
    }
    if (row != f.activeRow || !f.activeRequest)
        return;
    if (result.error == ImageOpenError::Cancelled && !result.frame) {
        // Cancelled as a neighbour that was not yet wanted; decode it now.
        startLoad(row, true);
        return;
    }
    const quint64 request = std::exchange(f.activeRequest, 0);
    if (result.frame)
        emit frameReady(request, toImage(result.frame));
    else
        emit frameFailed(request, messageFor(result.error));
    prefetchAround(row);
}

void EngineBackend::prefetchAround(int row)
{
    auto &f = *frames_;
    // Two ahead in the direction of travel and one behind.
    for (int offset : {f.direction, -f.direction, 2 * f.direction}) {
        const int next = row + offset;
        if (next < 0 || next >= assetCount() || !catalog_->assets[size_t(next)].videoPath.isEmpty())
            continue;
        auto found = f.entries.find(next);
        if (found == f.entries.end() || (!found->frame && !found->loading))
            startLoad(next, false);
    }
}

void EngineBackend::keepNear(int row)
{
    auto &f = *frames_;
    for (auto it = f.entries.begin(); it != f.entries.end(); ++it) {
        if (it->loading && std::abs(it.key() - row) > Reach)
            it->cancelled->store(true);
    }
}

void EngineBackend::touch(int row)
{
    auto &f = *frames_;
    f.recent.removeOne(row);
    f.recent.prepend(row);
    for (int i = int(f.recent.size()) - 1; i >= 0 && f.recent.size() > f.capacity; --i) {
        const int old = f.recent[i];
        if (std::abs(old - f.activeRow) <= Reach)
            continue;
        f.recent.removeAt(i);
        auto found = f.entries.find(old);
        if (found != f.entries.end()) {
            found->frame.reset();
            if (!found->loading)
                f.entries.erase(found);
        }
    }
}

// Keeps only the photo on screen; neighbours are decoded again when wanted.
void EngineBackend::trimMemory()
{
    auto &f = *frames_;
    for (int i = int(f.recent.size()) - 1; i >= 0; --i) {
        const int old = f.recent[i];
        if (old == f.activeRow)
            continue;
        f.recent.removeAt(i);
        auto found = f.entries.find(old);
        if (found != f.entries.end()) {
            found->frame.reset();
            if (!found->loading)
                f.entries.erase(found);
        }
    }
    f.capacity = frameBudget();
}

void EngineBackend::install(QQmlEngine &engine)
{
    engine.addImageProvider(QStringLiteral("vetro-engine"), new Thumbnails(paths_));
}

}  // namespace vetro

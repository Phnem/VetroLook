// SPDX-License-Identifier: GPL-3.0-or-later
#include "smartclassifier.h"
#include "image-files.h"
#include "smartmodel.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

namespace vetro {

#ifndef _WIN32
// Windows ML is the only runtime wired up so far; other systems keep every
// image visible, as 2.4.1 did without a model.
std::unique_ptr<SmartModel> SmartModel::open(const std::filesystem::path &, std::string &error)
{
    error = "Smart Gallery needs Windows ML in this build";
    return nullptr;
}
#endif

namespace {

constexpr quint32 CacheMagic = 0x56534731;  // "VSG1"

quint64 keyFor(const std::filesystem::path &path)
{
    const auto &native = path.native();
    const QByteArray digest = QCryptographicHash::hash(
        QByteArrayView(reinterpret_cast<const char *>(native.data()), qsizetype(native.size() * sizeof(native[0]))),
        QCryptographicHash::Sha1);
    quint64 key = 0;
    for (int i = 0; i < 8; ++i)
        key = key << 8 | quint8(digest[i]);
    return key;
}

QString lowerPath(const std::filesystem::path &path)
{
#ifdef _WIN32
    return QDir::fromNativeSeparators(QString::fromStdWString(path.native())).toLower();
#else
    return QFile::decodeName(QByteArray::fromStdString(path.native())).toLower();
#endif
}

bool containsAny(const QString &text, std::initializer_list<const char16_t *> keys)
{
    for (const char16_t *key : keys) {
        if (text.contains(QString::fromUtf16(key)))
            return true;
    }
    return false;
}

// The 2.4.1 path evidence: a model decision is only trusted where the path
// does not contradict it.
bool technicalPath(const QString &p)
{
    return containsAny(p, {u"/icons/", u"/assets/", u"/resources/", u"/appdata/", u"/cache/", u"/temp/",
                           u"/node_modules/", u"/render/", u"/renders/", u"/final_frames/", u"/playblast_frames/"});
}
bool screenshotPath(const QString &p)
{
    return containsAny(p, {u"/screenshots/", u"screenshot", u"снимок экрана", u"screen_shot", u"screen shot",
                           u"скриншот"});
}
bool documentPath(const QString &p)
{
    return containsAny(p, {u"/scans/", u"/documents/", u"/receipts/"});
}

QString modelFolder()
{
    const QByteArray custom = qgetenv("VETRO_MODELS");
    if (!custom.isEmpty())
        return QString::fromLocal8Bit(custom);
    return QCoreApplication::applicationDirPath() + QStringLiteral("/models");
}

}  // namespace

struct SmartClassifier::State {
    struct Job {
        int row = -1;
        std::filesystem::path path;
        qint64 size = 0, modified = 0;
    };
    struct Record {
        qint64 size = 0, modified = 0;
        qint32 smartClass = -1;
    };

    mutable std::mutex mutex;
    std::condition_variable wake;
    std::deque<Job> queue;
    QHash<quint64, Record> records;
    std::atomic<bool> stop{false};
    std::atomic<bool> ready{false}, failed{false};
    quint32 version = 0;
    QString error;
    int done = 0, total = 0;
    bool dirty = false;
    QList<int> rows, classes;  // decided, not yet delivered
    bool deliveryQueued = false;
    std::thread worker;

    QString cacheFile() const
    {
        return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
               QStringLiteral("/smart-gallery-qt.bin");
    }

    void load(quint32 modelVersion)
    {
        QFile file(cacheFile());
        if (!file.open(QIODevice::ReadOnly))
            return;
        QDataStream in(&file);
        quint32 magic = 0, stored = 0, count = 0;
        in >> magic >> stored >> count;
        // Another model or policy means other decisions; start afresh.
        if (magic != CacheMagic || stored != modelVersion || count > 5000000)
            return;
        std::lock_guard lock(mutex);
        for (quint32 i = 0; i < count && in.status() == QDataStream::Ok; ++i) {
            quint64 key = 0;
            Record record;
            in >> key >> record.size >> record.modified >> record.smartClass;
            if (record.smartClass >= 0 && record.smartClass < 6)
                records.insert(key, record);
        }
    }

    void save()
    {
        QByteArray bytes;
        {
            std::lock_guard lock(mutex);
            if (!dirty)
                return;
            dirty = false;
            QDataStream out(&bytes, QIODevice::WriteOnly);
            out << CacheMagic << version << quint32(records.size());
            for (auto it = records.cbegin(); it != records.cend(); ++it)
                out << it.key() << it->size << it->modified << it->smartClass;
        }
        QDir().mkpath(QFileInfo(cacheFile()).absolutePath());
        QSaveFile file(cacheFile());
        if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size())
            file.commit();
    }
};

SmartClassifier::SmartClassifier(QObject *parent) : QObject(parent), state_(std::make_shared<State>())
{
    auto state = state_;
    const QString folder = modelFolder();
    state->worker = std::thread([this, state, folder] {
#ifdef _WIN32
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
        const std::filesystem::path location(folder.toStdWString());
#else
        const std::filesystem::path location(QFile::encodeName(folder).toStdString());
#endif
        std::string error;
        auto model = SmartModel::open(location, error);
        if (model) {
            {
                std::lock_guard lock(state->mutex);
                state->version = model->version;
            }
            state->load(model->version);
            state->ready.store(true);
        } else {
            std::lock_guard lock(state->mutex);
            state->error = QString::fromStdString(error);
            state->queue.clear();
            state->failed.store(true);
        }
        QMetaObject::invokeMethod(this, [this] { emit statusChanged(); }, Qt::QueuedConnection);
        if (!model)
            return;

        auto deliver = [this, state] {
            QList<int> rows, classes;
            {
                std::lock_guard lock(state->mutex);
                rows.swap(state->rows);
                classes.swap(state->classes);
                state->deliveryQueued = false;
            }
            if (!rows.isEmpty())
                emit classified(rows, classes);
            emit statusChanged();
        };
        auto lastSave = std::chrono::steady_clock::now();
        auto lastDelivery = lastSave;
        for (;;) {
            State::Job job;
            int remembered = -1;
            {
                std::unique_lock lock(state->mutex);
                state->wake.wait_for(lock, std::chrono::seconds(5),
                                     [&] { return state->stop.load() || !state->queue.empty(); });
                if (state->stop.load())
                    break;
                if (state->queue.empty()) {
                    lock.unlock();
                    state->save();
                    continue;
                }
                job = std::move(state->queue.front());
                state->queue.pop_front();
                // Files queued before the cache was read may be decided already.
                const auto found = state->records.constFind(keyFor(job.path));
                if (found != state->records.cend() && found->size == job.size && found->modified == job.modified)
                    remembered = found->smartClass;
            }

            SmartClass decision = SmartClass::Photo;
            const QString path = lowerPath(job.path);
            const bool technical = technicalPath(path), screenshot = screenshotPath(path);
            std::shared_ptr<Image> thumbnail;
            if (remembered >= 0)
                decision = SmartClass(remembered);
            else
                thumbnail = OpenImagePreview(job.path, 320, [state] { return state->stop.load(); }).frame;
            std::array<float, 6> p{};
            if (thumbnail && model->run(*thumbnail, p)) {
                const auto best = std::max_element(p.begin(), p.end());
                const int category = int(best - p.begin());
                const float confidence = *best, photoScore = p[0];
                if (category != 0) {
                    const bool document = documentPath(path), neutral = !(technical || screenshot || document);
                    const bool supported = (category == 1 && (screenshot || neutral)) ||
                                           (category == 2 && (document || neutral)) ||
                                           (category >= 3 && (technical || neutral));
                    float second = 0;
                    for (int i = 0; i < 6; ++i) {
                        if (i != category)
                            second = std::max(second, p[size_t(i)]);
                    }
                    if (supported && confidence >= model->thresholds[size_t(category)] &&
                        photoScore <= model->photoCeiling && double(confidence) - second >= model->minimumMargin)
                        decision = SmartClass(category);
                }
            }

            bool notify = false;
            {
                std::lock_guard lock(state->mutex);
                if (remembered < 0) {
                    state->records.insert(keyFor(job.path), {job.size, job.modified, qint32(decision)});
                    state->dirty = true;
                }
                ++state->done;
                state->rows << job.row;
                state->classes << int(decision);
                // Results of the next second travel together.
                const auto now = std::chrono::steady_clock::now();
                if (!state->deliveryQueued &&
                    (now - lastDelivery > std::chrono::seconds(1) || state->queue.empty())) {
                    state->deliveryQueued = true;
                    lastDelivery = now;
                    notify = true;
                }
            }
            if (notify)
                QMetaObject::invokeMethod(this, deliver, Qt::QueuedConnection);
            if (std::chrono::steady_clock::now() - lastSave > std::chrono::seconds(20)) {
                state->save();
                lastSave = std::chrono::steady_clock::now();
            }
        }
        state->save();
    });
}

SmartClassifier::~SmartClassifier()
{
    state_->stop.store(true);
    state_->wake.notify_all();
    if (state_->worker.joinable())
        state_->worker.join();
}

bool SmartClassifier::available() const
{
    return state_->ready.load();
}

QString SmartClassifier::status() const
{
    std::lock_guard lock(state_->mutex);
    if (state_->failed.load())
        return tr("Smart Gallery is off: %1").arg(state_->error);
    if (!state_->ready.load())
        return tr("Smart Gallery is starting");
    if (state_->done >= state_->total)
        return tr("Smart Gallery has sorted %L1 images").arg(state_->records.size());
    return tr("Smart Gallery: %L1 of %L2 sorted").arg(state_->done).arg(state_->total);
}

SmartClass SmartClassifier::cached(const std::filesystem::path &path, qint64 size, qint64 modified) const
{
    if (!state_->ready.load())
        return SmartClass::Unknown;
    std::lock_guard lock(state_->mutex);
    const auto found = state_->records.constFind(keyFor(path));
    if (found == state_->records.cend() || found->size != size || found->modified != modified)
        return SmartClass::Unknown;
    return SmartClass(found->smartClass);
}

void SmartClassifier::enqueue(int row, const std::filesystem::path &path, qint64 size, qint64 modified)
{
    if (state_->failed.load())
        return;
    {
        std::lock_guard lock(state_->mutex);
        state_->queue.push_back({row, path, size, modified});
        ++state_->total;
    }
    state_->wake.notify_one();
}

}  // namespace vetro

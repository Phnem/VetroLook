// SPDX-License-Identifier: GPL-3.0-or-later
#include "gallerymodel.h"
#include <QSettings>

#include <QCollator>
#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QSet>

#include <algorithm>
#include <array>

namespace vetro {
namespace {

// Words that find a Smart Gallery class, in English and Russian.
const std::array<QStringList, 6> &classWords()
{
    static const std::array<QStringList, 6> words{{
        {QStringLiteral("photo"), QStringLiteral("фото"), QStringLiteral("camera"), QStringLiteral("камера")},
        {QStringLiteral("screenshot"), QStringLiteral("screen"), QStringLiteral("скриншот"),
         QStringLiteral("скрин"), QStringLiteral("снимок экрана")},
        {QStringLiteral("document"), QStringLiteral("scan"), QStringLiteral("документ"), QStringLiteral("скан"),
         QStringLiteral("чек")},
        {QStringLiteral("icon"), QStringLiteral("иконка"), QStringLiteral("значок")},
        {QStringLiteral("artwork"), QStringLiteral("art"), QStringLiteral("illustration"), QStringLiteral("арт"),
         QStringLiteral("рисунок"), QStringLiteral("иллюстрация")},
        {QStringLiteral("other"), QStringLiteral("другое")},
    }};
    return words;
}

// Month names in both languages and both grammatical forms, index 0 is January.
const std::array<QStringList, 12> &monthWords()
{
    static const std::array<QStringList, 12> months = [] {
        std::array<QStringList, 12> result;
        const QLocale locales[] = {QLocale(QLocale::English), QLocale(QLocale::Russian)};
        for (int month = 0; month < 12; ++month) {
            for (const QLocale &locale : locales) {
                result[size_t(month)] << locale.monthName(month + 1, QLocale::LongFormat).toLower()
                                      << locale.standaloneMonthName(month + 1, QLocale::LongFormat).toLower();
            }
            result[size_t(month)].removeDuplicates();
        }
        return result;
    }();
    return months;
}

bool startsAny(const QStringList &candidates, const QString &word)
{
    for (const QString &candidate : candidates) {
        if (candidate.startsWith(word))
            return true;
    }
    return false;
}

QString lastComponent(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    const QString name = slash >= 0 ? path.mid(slash + 1) : path;
    return name.isEmpty() ? path : name;
}

QCollator naturalCollator()
{
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    return collator;
}

}  // namespace

GalleryModel::GalleryModel(MediaBackend &backend, QObject *parent)
    : QAbstractListModel(parent), backend_(backend)
{
    connect(&backend_, &MediaBackend::assetsAboutToChange, this, [this] { beginResetModel(); });
    connect(&backend_, &MediaBackend::assetsChanged, this, [this] {
        scanCatalog();
        rebuild();
        endResetModel();
        emit countChanged();
        emit catalogChanged();
        emit rebuilt();
    });
    connect(&backend_, &MediaBackend::scanningChanged, this, &GalleryModel::scanningChanged);
    connect(&backend_, &MediaBackend::smartChanged, this, [this] {
        // Classes only move rows when they hide something or answer a search.
        if (hiddenClasses_ || !words_.isEmpty())
            refresh();
        emit smartChanged();
    });
    scanCatalog();
    rebuild();
}

int GalleryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(rows_.size());
}

QVariant GalleryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const int source = rows_[size_t(index.row())];
    const AssetInfo asset = backend_.assetAt(source);
    switch (role) {
    case AssetIdRole: return asset.id;
    case Qt::DisplayRole:
    case NameRole: return asset.name;
    case ThumbnailRole: return asset.thumbnail;
    case FolderRole: return asset.folder;
    case SizeRole: return asset.size;
    case ModifiedRole: return QDateTime::fromMSecsSinceEpoch(asset.modified);
    case TypeRole: return asset.extension;
    case SmartClassRole: return int(backend_.smartClass(source));
    default: return {};
    }
}

QHash<int, QByteArray> GalleryModel::roleNames() const
{
    return {{AssetIdRole, "assetId"}, {NameRole, "name"}, {ThumbnailRole, "thumbnail"},
            {FolderRole, "folder"}, {SizeRole, "size"}, {ModifiedRole, "modified"},
            {TypeRole, "type"}, {SmartClassRole, "smartClass"}};
}

void GalleryModel::setFilter(const QString &filter)
{
    const QString trimmed = filter.trimmed();
    if (trimmed == filter_)
        return;
    filter_ = trimmed;
    words_ = filter_.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (QString &word : words_) {
        if (word.size() > 1 && word.startsWith(QLatin1Char('.')))
            word.remove(0, 1);
    }
    refresh();
    emit filterChanged();
}

void GalleryModel::setSortField(SortField field)
{
    if (field == sortField_)
        return;
    sortField_ = field;
    refresh();
    emit orderChanged();
}

void GalleryModel::setSortDescending(bool descending)
{
    if (descending == descending_)
        return;
    descending_ = descending;
    refresh();
    emit orderChanged();
}

void GalleryModel::sortBy(SortField field)
{
    if (field == sortField_) {
        descending_ = !descending_;
    } else {
        sortField_ = field;
        descending_ = field != ByName;
    }
    refresh();
    emit orderChanged();
}

void GalleryModel::setTypes(const QStringList &types)
{
    QStringList normal;
    for (const QString &type : types)
        normal << type.toLower();
    normal.removeDuplicates();
    normal.sort();
    if (normal == types_)
        return;
    types_ = normal;
    refresh();
    emit filtersChanged();
}

void GalleryModel::toggleType(const QString &type)
{
    QStringList next = types_;
    const QString normal = type.toLower();
    if (!next.removeOne(normal))
        next << normal;
    setTypes(next);
}

void GalleryModel::setMinimumSize(qint64 bytes)
{
    bytes = std::max<qint64>(0, bytes);
    if (bytes == minimumSize_)
        return;
    minimumSize_ = bytes;
    refresh();
    emit filtersChanged();
}

void GalleryModel::setMaximumSize(qint64 bytes)
{
    if (bytes < 0)
        bytes = -1;
    if (bytes == maximumSize_)
        return;
    maximumSize_ = bytes;
    refresh();
    emit filtersChanged();
}

void GalleryModel::setHiddenClasses(int mask)
{
    mask &= 0x3f;
    if (mask == hiddenClasses_)
        return;
    hiddenClasses_ = mask;
    refresh();
    emit filtersChanged();
}

void GalleryModel::toggleClass(int smartClass)
{
    if (smartClass >= 0 && smartClass < 6)
        setHiddenClasses(hiddenClasses_ ^ (1 << smartClass));
}

void GalleryModel::clearFilters()
{
    types_.clear();
    minimumSize_ = 0;
    maximumSize_ = -1;
    hiddenClasses_ = 0;
    refresh();
    emit filtersChanged();
}

bool GalleryModel::filtersActive() const
{
    return !types_.isEmpty() || minimumSize_ > 0 || maximumSize_ >= 0 || hiddenClasses_ != 0;
}

void GalleryModel::setFavouritesFile(const QString &file)
{
    favouritesFile_ = file;
    const QSettings settings(file, QSettings::IniFormat);
    const auto saved = settings.value(QStringLiteral("Viewer/favourites")).toStringList();
    favourites_ = QSet<QString>(saved.cbegin(), saved.cend());
    emit favouritesChanged();
}

void GalleryModel::setFavouritesOnly(bool enabled)
{
    if (favouritesOnly_ == enabled)
        return;
    favouritesOnly_ = enabled;
    refresh();
    emit favouritesChanged();
}

void GalleryModel::toggleFavourite(const QString &id)
{
    if (id.isEmpty())
        return;
    if (!favourites_.remove(id))
        favourites_.insert(id);
    if (!favouritesFile_.isEmpty()) {
        QSettings settings(favouritesFile_, QSettings::IniFormat);
        auto ids = favourites_.values();
        ids.sort();
        settings.setValue(QStringLiteral("Viewer/favourites"), ids);
    }
    if (favouritesOnly_)
        refresh();
    emit favouritesChanged();
}

void GalleryModel::setFolder(const QString &folder)
{
    if (folder == folder_)
        return;
    folder_ = folder;
    refresh();
    emit folderChanged();
}

QString GalleryModel::folderName() const
{
    return folder_.isEmpty() ? QString() : lastComponent(folder_);
}

void GalleryModel::setScope(Scope scope)
{
    if (scope == scope_)
        return;
    scope_ = scope;
    refresh();
    emit folderChanged();
}

bool GalleryModel::matchesSearch(const AssetInfo &asset, SmartClass smart) const
{
    if (words_.isEmpty())
        return true;
    const QString text = (asset.name + QLatin1Char(' ') + asset.folder).toLower();
    QString year;
    int month = -1;
    if (asset.modified > 0) {
        const QDate date = QDateTime::fromMSecsSinceEpoch(asset.modified).date();
        year = QString::number(date.year());
        month = date.month() - 1;
    }
    for (const QString &word : words_) {
        if (text.contains(word) || word == asset.extension || word == year)
            continue;
        // Short words would match half the months; meta words need three letters.
        if (word.size() >= 3) {
            if (month >= 0 && startsAny(monthWords()[size_t(month)], word))
                continue;
            if (smart != SmartClass::Unknown && startsAny(classWords()[size_t(smart)], word))
                continue;
        }
        return false;
    }
    return true;
}

bool GalleryModel::passes(const AssetInfo &asset, SmartClass smart) const
{
    if (favouritesOnly_ && !isFavourite(asset.id))
        return false;
    if (!folder_.isEmpty()) {
        const bool searchingEverywhere = scope_ == Everywhere && !words_.isEmpty();
        if (!searchingEverywhere) {
            const bool inside = asset.folder == folder_;
            const bool below = asset.folder.startsWith(folder_)
                               && asset.folder.size() > folder_.size()
                               && asset.folder.at(folder_.size()) == QLatin1Char('/');
            if (!inside && !(scope_ != FolderOnly && below))
                return false;
        }
    }
    if (!types_.isEmpty() && !types_.contains(asset.extension))
        return false;
    return passesSizeAndClass(asset, smart) && matchesSearch(asset, smart);
}

bool GalleryModel::passesSizeAndClass(const AssetInfo &asset, SmartClass smart) const
{
    if (asset.size < minimumSize_ || (maximumSize_ >= 0 && asset.size > maximumSize_))
        return false;
    return smart == SmartClass::Unknown || !(hiddenClasses_ & (1 << int(smart)));
}

void GalleryModel::scanCatalog()
{
    QStringList types;
    qint64 largest = 0;
    const int total = backend_.assetCount();
    QSet<QString> seen;
    for (int i = 0; i < total; ++i) {
        const AssetInfo asset = backend_.assetAt(i);
        largest = std::max(largest, asset.size);
        if (!asset.extension.isEmpty() && !seen.contains(asset.extension)) {
            seen.insert(asset.extension);
            types << asset.extension;
        }
    }
    types.sort();
    availableTypes_ = types;
    largestSize_ = largest;
}

void GalleryModel::rebuild()
{
    const int total = backend_.assetCount();
    struct Item {
        int source;
        qint64 key;
        QString name;
    };
    std::vector<Item> items;
    items.reserve(size_t(total));
    for (int i = 0; i < total; ++i) {
        const AssetInfo asset = backend_.assetAt(i);
        if (!passes(asset, backend_.smartClass(i)))
            continue;
        const qint64 key = sortField_ == ByDate ? asset.modified : sortField_ == BySize ? asset.size : 0;
        items.push_back({i, key, sortField_ == ByName ? asset.name : QString()});
    }
    // Stable, so equal keys keep the library's natural order in both directions.
    const bool descending = descending_;
    if (sortField_ == ByName) {
        const QCollator collator = naturalCollator();
        std::vector<QCollatorSortKey> keys;
        keys.reserve(items.size());
        for (const Item &item : items)
            keys.push_back(collator.sortKey(item.name));
        std::vector<int> order(items.size());
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = int(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const int result = keys[size_t(a)].compare(keys[size_t(b)]);
            return descending ? result > 0 : result < 0;
        });
        std::vector<Item> sorted;
        sorted.reserve(items.size());
        for (int i : order)
            sorted.push_back(std::move(items[size_t(i)]));
        items = std::move(sorted);
    } else {
        std::stable_sort(items.begin(), items.end(), [descending](const Item &a, const Item &b) {
            return descending ? a.key > b.key : a.key < b.key;
        });
    }
    rows_.clear();
    rows_.reserve(items.size());
    rowOfSource_.assign(size_t(total), -1);
    for (const Item &item : items) {
        rowOfSource_[size_t(item.source)] = int(rows_.size());
        rows_.push_back(item.source);
    }
}

void GalleryModel::refresh()
{
    beginResetModel();
    rebuild();
    endResetModel();
    emit countChanged();
    emit rebuilt();
}

int GalleryModel::rowOf(const QString &id) const
{
    const int source = id.isEmpty() ? -1 : backend_.indexOf(id);
    return source < 0 || size_t(source) >= rowOfSource_.size() ? -1 : rowOfSource_[size_t(source)];
}

QString GalleryModel::idAt(int row) const
{
    return row < 0 || row >= rowCount() ? QString() : backend_.assetAt(rows_[size_t(row)]).id;
}

int GalleryModel::nextVideoRow(int row) const
{
    if (row < 0 || row >= rowCount())
        return -1;
    const auto folder = backend_.assetAt(rows_[size_t(row)]).folder;
    for (int i = row + 1; i < rowCount(); ++i) {
        const auto candidate = backend_.assetAt(rows_[size_t(i)]);
        if (candidate.folder == folder && !candidate.videoPath.isEmpty())
            return i;
    }
    return -1;
}

// ---------------------------------------------------------------- folders --

FolderModel::FolderModel(GalleryModel &gallery, QObject *parent)
    : QAbstractListModel(parent), gallery_(gallery)
{
    connect(&gallery_, &GalleryModel::rebuilt, this, [this] {
        beginResetModel();
        rebuild();
        endResetModel();
        emit countChanged();
    });
    rebuild();
}

int FolderModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(folders_.size());
}

QVariant FolderModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const Folder &folder = folders_[size_t(index.row())];
    switch (role) {
    case PathRole: return folder.path;
    case Qt::DisplayRole:
    case NameRole: return folder.name;
    case ParentRole: return folder.parent;
    case CountRole: return folder.count;
    case CoverRole: return folder.papers.isEmpty() ? QUrl() : folder.papers.first().thumbnail;
    case CoversRole: {
        QVariantList covers;
        for (const AssetInfo &asset : folder.papers)
            covers << asset.thumbnail;
        return covers;
    }
    case PapersRole: {
        QVariantList papers;
        for (const AssetInfo &asset : folder.papers)
            papers << QVariantMap{{QStringLiteral("id"), asset.id}, {QStringLiteral("thumbnail"), asset.thumbnail}};
        return papers;
    }
    default: return {};
    }
}

QHash<int, QByteArray> FolderModel::roleNames() const
{
    return {{PathRole, "path"}, {NameRole, "name"}, {ParentRole, "parentPath"}, {CountRole, "photoCount"},
            {CoverRole, "cover"}, {CoversRole, "covers"}, {PapersRole, "papers"}};
}

int FolderModel::rowOf(const QString &path) const
{
    const auto found = std::find_if(folders_.begin(), folders_.end(), [&](const Folder &folder) {
        return folder.path == path;
    });
    return found == folders_.end() ? -1 : int(found - folders_.begin());
}

// Groups the whole library by folder. The search narrows folders by their name
// or by the photos they hold; the type filter applies as well.
void FolderModel::rebuild()
{
    MediaBackend &backend = gallery_.backend();
    const QString root = backend.rootFolder();
    QHash<QString, int> index;
    std::vector<Folder> folders;
    const int total = backend.assetCount();
    const QStringList types = gallery_.types();
    const QCollator collator = naturalCollator();
    const auto field = gallery_.sortField();
    const bool descending = gallery_.sortDescending();
    const auto paperBefore = [&](const AssetInfo &a, const AssetInfo &b) {
        if (field == GalleryModel::ByName) {
            const int order = collator.compare(a.name, b.name);
            return descending ? order > 0 : order < 0;
        }
        const qint64 ka = field == GalleryModel::ByDate ? a.modified : a.size;
        const qint64 kb = field == GalleryModel::ByDate ? b.modified : b.size;
        return descending ? ka > kb : ka < kb;
    };
    for (int i = 0; i < total; ++i) {
        const AssetInfo asset = backend.assetAt(i);
        if (!types.isEmpty() && !types.contains(asset.extension))
            continue;
        const SmartClass smart = backend.smartClass(i);
        if (!gallery_.matchesSearch(asset, smart))
            continue;
        auto found = index.find(asset.folder);
        if (found == index.end()) {
            Folder folder;
            folder.path = asset.folder;
            folder.name = lastComponent(asset.folder);
            QString relative = asset.folder;
            if (!root.isEmpty() && relative.startsWith(root))
                relative = relative.mid(root.size());
            while (relative.startsWith(QLatin1Char('/')))
                relative.remove(0, 1);
            const qsizetype slash = relative.lastIndexOf(QLatin1Char('/'));
            folder.parent = slash > 0 ? relative.left(slash) : QString();
            found = index.insert(asset.folder, int(folders.size()));
            folders.push_back(std::move(folder));
        }
        Folder &folder = folders[size_t(*found)];
        ++folder.count;
        folder.size += asset.size;
        folder.modified = std::max(folder.modified, asset.modified);
        if (gallery_.passesSizeAndClass(asset, smart)) {
            // Keep the first three direct members in the gallery's sort order.
            // Equal keys keep their scan order, just as they do in the grid.
            auto &papers = folder.papers;
            const auto pos = std::upper_bound(papers.cbegin(), papers.cend(), asset, paperBefore);
            if (papers.size() < 3 || pos != papers.cend()) {
                papers.insert(pos, asset);
                if (papers.size() > 3)
                    papers.removeLast();
            }
        }
    }
    std::stable_sort(folders.begin(), folders.end(), [&](const Folder &a, const Folder &b) {
        if (field == GalleryModel::ByName) {
            const int order = collator.compare(a.name, b.name);
            return descending ? order > 0 : order < 0;
        }
        const qint64 ka = field == GalleryModel::ByDate ? a.modified : a.size;
        const qint64 kb = field == GalleryModel::ByDate ? b.modified : b.size;
        return descending ? ka > kb : ka < kb;
    });
    folders_ = std::move(folders);
}

}  // namespace vetro

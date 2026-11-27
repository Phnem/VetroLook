// SPDX-License-Identifier: GPL-3.0-or-later
#include "gallerymodel.h"

#include <algorithm>

namespace vetro {

GalleryModel::GalleryModel(MediaBackend &backend, QObject *parent)
    : QAbstractListModel(parent), backend_(backend)
{
    connect(&backend_, &MediaBackend::assetsAboutToChange, this, [this] { beginResetModel(); });
    connect(&backend_, &MediaBackend::assetsChanged, this, [this] {
        rebuild();
        endResetModel();
        emit countChanged();
    });
}

int GalleryModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return filter_.isEmpty() ? backend_.assetCount() : static_cast<int>(matches_.size());
}

int GalleryModel::sourceIndex(int row) const
{
    return filter_.isEmpty() ? row : matches_[static_cast<size_t>(row)];
}

QVariant GalleryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const AssetInfo asset = backend_.assetAt(sourceIndex(index.row()));
    switch (role) {
    case AssetIdRole: return asset.id;
    case Qt::DisplayRole:
    case NameRole: return asset.name;
    case ThumbnailRole: return asset.thumbnail;
    default: return {};
    }
}

QHash<int, QByteArray> GalleryModel::roleNames() const
{
    return {{AssetIdRole, "assetId"}, {NameRole, "name"}, {ThumbnailRole, "thumbnail"}};
}

void GalleryModel::setFilter(const QString &filter)
{
    const QString trimmed = filter.trimmed();
    if (trimmed == filter_)
        return;
    beginResetModel();
    filter_ = trimmed;
    rebuild();
    endResetModel();
    emit filterChanged();
    emit countChanged();
}

// A linear scan. The engine adapter can replace this with an indexed search.
void GalleryModel::rebuild()
{
    matches_.clear();
    if (filter_.isEmpty())
        return;
    const int total = backend_.assetCount();
    for (int i = 0; i < total; ++i) {
        if (backend_.assetAt(i).name.contains(filter_, Qt::CaseInsensitive))
            matches_.push_back(i);
    }
}

int GalleryModel::rowOf(const QString &id) const
{
    const int source = id.isEmpty() ? -1 : backend_.indexOf(id);
    if (source < 0 || filter_.isEmpty())
        return source;
    const auto found = std::lower_bound(matches_.begin(), matches_.end(), source);
    return found != matches_.end() && *found == source
               ? static_cast<int>(found - matches_.begin())
               : -1;
}

QString GalleryModel::idAt(int row) const
{
    return row < 0 || row >= rowCount() ? QString() : backend_.assetAt(sourceIndex(row)).id;
}

}  // namespace vetro

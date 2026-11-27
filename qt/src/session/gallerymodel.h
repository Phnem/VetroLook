// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <qqmlintegration.h>
#include <vector>

#include "mediabackend.h"

namespace vetro {

// The visible, filtered view of the backend catalog. Rows move when the filter
// or the catalog changes, so everything that remembers an item keeps its id.
class GalleryModel final : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the application")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)

public:
    enum Role { AssetIdRole = Qt::UserRole + 1, NameRole, ThumbnailRole };

    explicit GalleryModel(MediaBackend &backend, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }
    QString filter() const { return filter_; }
    void setFilter(const QString &filter);

    Q_INVOKABLE int rowOf(const QString &id) const;  // -1 when not visible
    Q_INVOKABLE QString idAt(int row) const;         // empty when out of range

signals:
    void countChanged();
    void filterChanged();

private:
    void rebuild();
    int sourceIndex(int row) const;

    MediaBackend &backend_;
    QString filter_;
    std::vector<int> matches_;  // Ascending backend indices while filtering.
};

}  // namespace vetro

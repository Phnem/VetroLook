// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QStringList>
#include <qqmlintegration.h>
#include <vector>

#include "mediabackend.h"

namespace vetro {

// The visible, sorted and filtered view of the backend catalog. Rows move when
// the filter, the order or the catalog changes, so everything that remembers an
// item keeps its id.
class GalleryModel final : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the application")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int total READ total NOTIFY countChanged)
    // Smart search: every word must match the name, the folder path, the type,
    // the year, the month or the Smart Gallery class.
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(SortField sortField READ sortField WRITE setSortField NOTIFY orderChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY orderChanged)
    // Shown types, lower case without the dot. Empty shows every type.
    Q_PROPERTY(QStringList types READ types WRITE setTypes NOTIFY filtersChanged)
    Q_PROPERTY(QStringList availableTypes READ availableTypes NOTIFY catalogChanged)
    // Size bounds in bytes; a negative upper bound means no bound.
    Q_PROPERTY(qint64 minimumSize READ minimumSize WRITE setMinimumSize NOTIFY filtersChanged)
    Q_PROPERTY(qint64 maximumSize READ maximumSize WRITE setMaximumSize NOTIFY filtersChanged)
    Q_PROPERTY(qint64 largestSize READ largestSize NOTIFY catalogChanged)
    // Bit n hides SmartClass n. Assets not yet classified always stay visible.
    Q_PROPERTY(int hiddenClasses READ hiddenClasses WRITE setHiddenClasses NOTIFY filtersChanged)
    Q_PROPERTY(bool filtersActive READ filtersActive NOTIFY filtersChanged)
    // Folder the grid is limited to; empty is the whole library.
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(QString folderName READ folderName NOTIFY folderChanged)
    Q_PROPERTY(Scope scope READ scope WRITE setScope NOTIFY folderChanged)
    Q_PROPERTY(QString rootFolder READ rootFolder CONSTANT)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool smartAvailable READ smartAvailable NOTIFY smartChanged)
    Q_PROPERTY(QString smartStatus READ smartStatus NOTIFY smartChanged)
    Q_PROPERTY(bool favouritesOnly READ favouritesOnly WRITE setFavouritesOnly NOTIFY favouritesChanged)

public:
    enum Role {
        AssetIdRole = Qt::UserRole + 1, NameRole, ThumbnailRole, FolderRole, SizeRole, ModifiedRole,
        TypeRole, SmartClassRole
    };
    enum SortField { ByName, ByDate, BySize };
    Q_ENUM(SortField)
    enum Scope { FolderOnly, Subfolders, Everywhere };
    Q_ENUM(Scope)

    explicit GalleryModel(MediaBackend &backend, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }
    int total() const { return backend_.assetCount(); }
    QString filter() const { return filter_; }
    void setFilter(const QString &filter);
    SortField sortField() const { return sortField_; }
    void setSortField(SortField field);
    bool sortDescending() const { return descending_; }
    void setSortDescending(bool descending);
    QStringList types() const { return types_; }
    void setTypes(const QStringList &types);
    QStringList availableTypes() const { return availableTypes_; }
    qint64 minimumSize() const { return minimumSize_; }
    void setMinimumSize(qint64 bytes);
    qint64 maximumSize() const { return maximumSize_; }
    void setMaximumSize(qint64 bytes);
    qint64 largestSize() const { return largestSize_; }
    int hiddenClasses() const { return hiddenClasses_; }
    void setHiddenClasses(int mask);
    bool filtersActive() const;
    QString folder() const { return folder_; }
    void setFolder(const QString &folder);
    QString folderName() const;
    Scope scope() const { return scope_; }
    void setScope(Scope scope);
    QString rootFolder() const { return backend_.rootFolder(); }
    bool scanning() const { return backend_.scanning(); }
    bool smartAvailable() const { return backend_.smartAvailable(); }
    QString smartStatus() const { return backend_.smartStatus(); }
    MediaBackend &backend() const { return backend_; }
    bool favouritesOnly() const { return favouritesOnly_; }
    bool isFavourite(const QString &id) const { return favourites_.contains(id); }
    void setFavouritesFile(const QString &file);
    void setFavouritesOnly(bool enabled);
    void toggleFavourite(const QString &id);

    Q_INVOKABLE int rowOf(const QString &id) const;  // -1 when not visible
    Q_INVOKABLE QString idAt(int row) const;         // empty when out of range
    Q_INVOKABLE int nextVideoRow(int row) const;     // next visible video in the same folder
    // Clicking the active field reverses it; another field starts in its
    // natural direction (names A to Z, newest and largest first).
    Q_INVOKABLE void sortBy(SortField field);
    Q_INVOKABLE void toggleType(const QString &type);
    Q_INVOKABLE void toggleClass(int smartClass);
    Q_INVOKABLE void clearFilters();
    // True when an asset matches the search words; shared with the folder list.
    bool matchesSearch(const AssetInfo &asset, SmartClass smart) const;

signals:
    void countChanged();
    void filterChanged();
    void orderChanged();
    void filtersChanged();
    void catalogChanged();
    void folderChanged();
    void scanningChanged();
    void smartChanged();
    // Rows were rebuilt; the folder list listens to stay in step.
    void rebuilt();
    void favouritesChanged();

private:
    friend class FolderModel;
    bool passesSizeAndClass(const AssetInfo &asset, SmartClass smart) const;
    void rebuild();
    void refresh();
    void scanCatalog();
    bool passes(const AssetInfo &asset, SmartClass smart) const;

    MediaBackend &backend_;
    QString filter_;
    QStringList words_;
    SortField sortField_ = ByDate;
    bool descending_ = true;
    QStringList types_;
    QStringList availableTypes_;
    qint64 minimumSize_ = 0;
    qint64 maximumSize_ = -1;
    qint64 largestSize_ = 0;
    int hiddenClasses_ = 0;
    QString folder_;
    Scope scope_ = Subfolders;
    std::vector<int> rows_;     // Backend index of each visible row.
    std::vector<int> rowOfSource_;  // Visible row of each backend index, or -1.
    QSet<QString> favourites_;
    QString favouritesFile_;
    bool favouritesOnly_ = false;
};

// Folders that hold photos, built from the same catalog and search as the grid.
class FolderModel final : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the application")
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { PathRole = Qt::UserRole + 1, NameRole, ParentRole, CountRole, CoverRole, CoversRole, PapersRole };

    explicit FolderModel(GalleryModel &gallery, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return rowCount(); }
    Q_INVOKABLE int rowOf(const QString &path) const;

signals:
    void countChanged();

private:
    struct Folder {
        QString path, name, parent;
        int count = 0;
        qint64 modified = 0, size = 0;
        QList<AssetInfo> papers;
    };
    void rebuild();

    GalleryModel &gallery_;
    std::vector<Folder> folders_;
};

}  // namespace vetro

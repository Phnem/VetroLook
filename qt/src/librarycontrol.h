// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>

namespace vetro {

// Which folder the library opens on. The choice is remembered beside the
// interface settings; switching restarts the viewer on the new folder, which
// keeps the engine's catalog append-only and its rows stable.
class LibraryControl final : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    // The remembered library folder, or empty when none was chosen yet.
    static QString savedRoot();

    Q_INVOKABLE bool quickLookAvailable() const;
    Q_INVOKABLE void startQuickLook() const;
    Q_INVOKABLE void openLibrary(const QUrl &folder);
    Q_INVOKABLE void browseLibrary(const QString &path);
    Q_INVOKABLE QString mediaFileFilter() const;
    Q_INVOKABLE void openFile(const QUrl &file);
    Q_INVOKABLE QUrl folderUrl(const QString &path) const;
    Q_INVOKABLE QString relativeFolder(const QString &root, const QString &path) const;
    Q_INVOKABLE QVariantList locations() const;
    Q_INVOKABLE QVariantList breadcrumbs(const QString &path) const;

private:
    void switchLibrary(const QString &path, bool keepSidebar);
};

}  // namespace vetro

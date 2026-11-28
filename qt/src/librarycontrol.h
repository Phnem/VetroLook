// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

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

    Q_INVOKABLE void openLibrary(const QUrl &folder);
    Q_INVOKABLE void openFile(const QUrl &file);
};

}  // namespace vetro

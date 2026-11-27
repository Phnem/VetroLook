// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

class QQmlApplicationEngine;

namespace vetro {

class DemoBackend;
class GalleryModel;
class ViewerSession;

// Drives the real window with synthetic keys and mouse clicks and checks what
// happens. Loads the QML itself. Returns 0 when every check passes.
int runSmoke(QQmlApplicationEngine &engine, DemoBackend &backend, GalleryModel &gallery,
             ViewerSession &session, const QString &screenshotDirectory);

}  // namespace vetro

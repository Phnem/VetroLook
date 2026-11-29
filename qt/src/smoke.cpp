// SPDX-License-Identifier: GPL-3.0-or-later
#include "smoke.h"

#include <QDir>
#include <QClipboard>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QKeyEvent>
#include <QMimeData>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>
#include <QWheelEvent>
#include <cmath>
#include <memory>

#include "demobackend.h"
#include "gallerymodel.h"
#include "photoedits.h"
#include "viewersession.h"

namespace vetro {
namespace {

QStringList qmlWarnings;
QtMessageHandler previousHandler = nullptr;

void collectWarnings(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const bool fromQml = message.contains(QLatin1String("qrc:"))
                         || message.contains(QLatin1String(".qml"))
                         || message.contains(QLatin1String("ShaderEffect"));
    if (type != QtDebugMsg && type != QtInfoMsg && fromQml)
        qmlWarnings.append(message);
    previousHandler(type, context, message);
}

// Recent input and selection changes, printed under a failed check. A key that
// the test did not send means somebody typed into the window during the run.
class Trail : public QObject {
public:
    void add(const QString &entry)
    {
        entries_.append(entry);
        if (entries_.size() > 24)
            entries_.removeFirst();
    }
    QString text() const { return entries_.join(QLatin1String(", ")); }

    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress)
            add(QStringLiteral("got key 0x%1").arg(static_cast<QKeyEvent *>(event)->key(), 0, 16));
        else if (event->type() == QEvent::MouseButtonPress)
            add(QStringLiteral("got click"));
        else if (event->type() == QEvent::FocusOut)
            add(QStringLiteral("window lost focus"));
        return false;
    }

private:
    QStringList entries_;
};

class Smoke {
public:
    Smoke(QQmlApplicationEngine &engine, DemoBackend &backend, GalleryModel &gallery,
          ViewerSession &session, const QString &shots)
        : engine_(engine), backend_(backend), gallery_(gallery), session_(session), shots_(shots)
    {
        QObject::connect(&session_, &ViewerSession::selectionChanged, &trail_,
                         [this] { trail_.add("open " + session_.currentId()); });
    }

    int run()
    {
        previousHandler = qInstallMessageHandler(collectWarnings);
        if (load()) {
            virtualisation();
            galleryKeyboard();
            viewerKeyboard();
            viewerTools();
            fullScreen();
            staleResults();
            errorState();
            search();
            folderMotion();
            themes();
            resizing();
            blur();
        }
        check(qmlWarnings.isEmpty(), "no QML warnings: " + qmlWarnings.join(QLatin1String(" | ")));
        qInstallMessageHandler(previousHandler);
        if (interruptions_ > 0) {
            out_ << "NOTE  another window took the focus " << interruptions_
                 << " time(s); run on an idle or virtual display if checks failed" << Qt::endl;
        }
        out_ << "smoke: " << passed_ << " passed, " << failed_ << " failed, " << skipped_
             << " skipped" << Qt::endl;
        return failed_ == 0 ? 0 : 1;
    }

private:
    void check(bool condition, const QString &what)
    {
        condition ? ++passed_ : ++failed_;
        out_ << (condition ? "PASS  " : "FAIL  ") << what << Qt::endl;
    }
    void skip(const QString &what)
    {
        ++skipped_;
        out_ << "SKIP  " << what << Qt::endl;
    }

    template <typename Predicate>
    bool waitFor(Predicate predicate, int timeout = 5000)
    {
        return QTest::qWaitFor(predicate, timeout);
    }

    // Another program can take the focus for a moment on a desktop in use, and
    // input sent meanwhile would be lost. Wait for the window to be active.
    void ensureActive()
    {
        if (window_->isActive())
            return;
        ++interruptions_;
        window_->requestActivate();
        // If it never comes back, the check that follows reports it.
        static_cast<void>(QTest::qWaitForWindowActive(window_, 5000));
        QTest::qWait(50);
    }
    void press(Qt::Key code, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        ensureActive();
        QTest::keyClick(window_, code, modifiers);
    }
    void key(Qt::Key code, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        press(code, modifiers);
        QTest::qWait(20);
    }
    void type(const char *text)
    {
        ensureActive();
        for (const char *c = text; *c; ++c)
            QTest::keyClick(window_, *c);
    }

    QQuickItem *item(const char *name, QQuickItem *within = nullptr) const
    {
        QObject *root = within ? static_cast<QObject *>(within) : window_;
        return root->findChild<QQuickItem *>(QLatin1String(name));
    }
    int gridIndex() const { return grid_->property("currentIndex").toInt(); }
    int columns() const { return grid_->property("columns").toInt(); }
    static QRectF sceneRect(QQuickItem *item)
    {
        return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
    }

    QImage grab(const QString &name = {})
    {
        QTest::qWait(450);  // Thumbnails and fades settle.
        const QImage image = window_->grabWindow();
        if (!shots_.isEmpty() && !name.isEmpty()) {
            QDir().mkpath(shots_);
            if (!image.save(shots_ + QLatin1Char('/') + name + QLatin1String(".png")))
                check(false, "save screenshot " + name);
        }
        return image;
    }

    bool load()
    {
        engine_.loadFromModule("VetroLook.Shell", "Main");
        if (!engine_.rootObjects().isEmpty())
            window_ = qobject_cast<QQuickWindow *>(engine_.rootObjects().first());
        check(window_ != nullptr, "the QML module loads a window");
        if (!window_)
            return false;
        window_->installEventFilter(&trail_);
        check(QTest::qWaitForWindowExposed(window_), "the window is exposed");
        window_->requestActivate();
        check(QTest::qWaitForWindowActive(window_), "the window is active");

        out_ << "platform " << QGuiApplication::platformName() << ", Qt " << qVersion()
             << ", graphics API " << int(window_->rendererInterface()->graphicsApi())
             << ", device pixel ratio " << window_->devicePixelRatio() << Qt::endl;

        library_ = item("library");
        viewer_ = item("viewer");
        grid_ = library_ ? item("galleryGrid", library_) : nullptr;
        check(library_ && viewer_ && grid_, "library, viewer and grid exist");
        return grid_ != nullptr;
    }

    bool delegatesBounded()
    {
        const int live = library_->property("liveDelegates").toInt();
        return live > 0 && live <= 200;
    }

    void virtualisation()
    {
        check(gallery_.count() == 50000, "the gallery holds 50 000 items");
        check(grid_->property("count").toInt() == 50000, "the grid sees all of them");
        check(waitFor([this] { return delegatesBounded(); }),
              QStringLiteral("only visible delegates exist (%1)").arg(library_->property("liveDelegates").toInt()));
    }

    bool currentBelowHeader()
    {
        auto *current = grid_->property("currentItem").value<QQuickItem *>();
        if (!current)
            return false;
        const QRectF rect = sceneRect(current);
        // Between the top controls and the dock.
        const int top = library_->property("topInset").toInt();
        const int bottom = library_->property("bottomInset").toInt();
        return rect.top() >= top - 1 && rect.top() + 168 <= window_->height() - bottom + 1;
    }

    void galleryKeyboard()
    {
        check(waitFor([this] { return grid_->hasActiveFocus(); }), "the grid has keyboard focus");
        grid_->setProperty("currentIndex", 0);
        key(Qt::Key_Right);
        check(gridIndex() == 1, "Right moves to the next photo");
        key(Qt::Key_Down);
        check(gridIndex() == 1 + columns(), "Down moves one row");
        key(Qt::Key_Up);
        key(Qt::Key_Left);
        check(gridIndex() == 0, "Up and Left return");
        key(Qt::Key_End);
        check(gridIndex() == 49999, "End jumps to the last photo");
        check(waitFor([this] { return currentBelowHeader(); }), "the last photo is on screen");
        check(delegatesBounded(),
              QStringLiteral("delegates stay bounded after the jump (%1)").arg(library_->property("liveDelegates").toInt()));
        key(Qt::Key_PageUp);
        check(gridIndex() < 49999 && currentBelowHeader(), "Page Up scrolls and keeps the selection visible");
        key(Qt::Key_Home);
        check(gridIndex() == 0 && waitFor([this] { return currentBelowHeader(); }), "Home returns to the start");
        const int page = columns() * grid_->property("rowsPerPage").toInt();
        key(Qt::Key_PageDown);
        check(gridIndex() == page && currentBelowHeader(), "Page Down moves one screen");
        key(Qt::Key_PageDown);
        grid_->setProperty("contentY", grid_->property("contentY").toReal() + 90);
        grab("library-scrolled");  // Tiles pass under the glass header.
        key(Qt::Key_Home);
    }

    bool ready(const QString &id)
    {
        const bool done =
            waitFor([&] { return session_.state() == ViewerSession::Ready && session_.currentId() == id; });
        if (!done)
            describe("expected " + id);
        return done;
    }

    // Extra context under a failed check.
    void describe(const QString &what)
    {
        out_ << "      " << what << "; state " << int(session_.state()) << ", open '"
             << session_.currentId() << "', grid row " << gridIndex() << ", grid focus "
             << grid_->hasActiveFocus() << ", window active " << window_->isActive() << Qt::endl;
        out_ << "      trail: " << trail_.text() << Qt::endl;
    }

    // The thumbnail of the open photo is fully inside the filmstrip.
    void checkFilmstrip(const QString &when)
    {
        auto *strip = item("filmstripList", viewer_);
        if (!strip) {
            check(false, "the filmstrip exists");
            return;
        }
        QRectF found;
        const bool shown = waitFor([&] {
            auto *content = strip->property("contentItem").value<QQuickItem *>();
            for (QQuickItem *slide : content->childItems()) {
                if (!slide->isVisible() || !slide->property("current").toBool())
                    continue;
                found = sceneRect(slide);
                return sceneRect(strip).adjusted(-1, -1, 1, 1).contains(found);
            }
            return false;
        }, 2000);
        check(shown, "the filmstrip shows the open photo " + when);
        if (!shown) {
            out_ << "      row " << session_.currentRow() << ", strip count " << strip->property("count").toInt()
                 << ", contentX " << strip->property("contentX").toReal() << ", originX "
                 << strip->property("originX").toReal() << ", slide x " << found.x()
                 << ", strip visible " << strip->isVisible() << ", chrome " << viewer_->property("chromeShown").toBool()
                 << ", current index " << strip->property("currentIndex").toInt() << Qt::endl;
        }
    }

    void viewerKeyboard()
    {
        key(Qt::Key_Right);
        press(Qt::Key_Return);  // No wait: the decode must still be pending.
        check(session_.state() == ViewerSession::Loading, "Enter opens and reports loading");
        check(ready("demo-00002"), "the frame arrives");
        auto *morph = item("photoMorph");
        const bool opening = morph && waitFor([&] { return morph->property("showFrame").toBool(); });
        check(opening, "opening animates the photo from its tile");
        check(waitFor([&] { return viewer_->isVisible() && !library_->isVisible(); }),
              "the viewer replaces the library after the transition");
        check(session_.frameSize() == QSize(2400, 1600), "the frame has the decoded size");
        checkFilmstrip("after opening");
        key(Qt::Key_End);  // The very last item is one of the damaged ones.
        check(waitFor([this] { return session_.currentId() == "demo-50000"; }), "End opens the last photo");
        key(Qt::Key_Left);
        check(ready("demo-49999"), "Left from the end opens its neighbour");
        checkFilmstrip("at the end of 50 000");
        key(Qt::Key_Home);
        check(ready("demo-00001"), "Home opens the first photo");
        checkFilmstrip("back at the start");
        key(Qt::Key_Right);
        check(ready("demo-00002"), "Right opens the second photo");

        key(Qt::Key_Right);
        check(ready("demo-00003"), "Right opens the next photo");
        key(Qt::Key_Left);
        check(ready("demo-00002"), "Left opens the previous photo");

        key(Qt::Key_Plus, Qt::ShiftModifier);
        check(waitFor([&] { return viewer_->property("zoom").toReal() > 1.3; }), "+ zooms in");
        key(Qt::Key_0);
        check(waitFor([&] { return std::abs(viewer_->property("zoom").toReal() - 1) < .001; }),
              "0 fits the photo inside the window");
        key(Qt::Key_1);
        const auto expectedCover = std::max(window_->width() / qreal(session_.frameSize().width()),
                                            window_->height() / qreal(session_.frameSize().height()));
        check(waitFor([&] { return std::abs(viewer_->property("pixelScale").toReal() - expectedCover) < .001; }),
              "1 fills the window at the smallest scale that removes borders");
        key(Qt::Key_R);
        check(waitFor([&] { return viewer_->property("rotationInProgress").toBool(); })
              && waitFor([&] { return viewer_->property("turns").toInt() == 1; }), "R animates a quarter-turn");
        key(Qt::Key_R, Qt::ShiftModifier);
        check(waitFor([&] { return viewer_->property("turns").toInt() == 0; }), "Shift+R animates the turn back");

        auto *next = item("nextPanel", viewer_);
        check(next != nullptr, "the next button exists");
        if (next) {
            ensureActive();
            QTest::mouseClick(window_, Qt::LeftButton, Qt::NoModifier, sceneRect(next).center().toPoint());
            check(ready("demo-00003"), "a click on the glass button navigates");
        }

        key(Qt::Key_Escape);
        const bool closing = morph && waitFor([&] { return morph->property("phase").toString() == "closing"; });
        check(closing && morph->property("showFrame").toBool(), "closing returns the photo to its current tile");
        check(waitFor([&] { return session_.state() == ViewerSession::Closed; }), "Escape closes the viewer");
        check(waitFor([this] { return grid_->hasActiveFocus(); }), "focus returns to the grid");
        check(gridIndex() == 2, "the grid selects the photo that was open");
    }

    void staleResults()
    {
        backend_.setLatency(150);
        session_.open("demo-00001");
        key(Qt::Key_Right);
        key(Qt::Key_Right);
        key(Qt::Key_Right);  // demo-00004 is the portrait one.
        check(ready("demo-00004"), "the last of several quick requests wins");
        QTest::qWait(500);
        check(session_.currentId() == "demo-00004" && session_.frameSize() == QSize(1600, 2400),
              "no earlier result replaces it");
        key(Qt::Key_Escape);
        backend_.setLatency(90);
    }

    void viewerTools()
    {
        session_.open("demo-00001");
        if (!ready("demo-00001"))
            return;
        const auto click = [this](QQuickItem *control) {
            if (!control)
                return;
            ensureActive();
            QTest::mouseClick(window_, Qt::LeftButton, Qt::NoModifier, sceneRect(control).center().toPoint());
        };
        const auto wheelAt = [this](QQuickItem *control, int delta) {
            const QPointF point = sceneRect(control).center();
            QWheelEvent event(point, window_->mapToGlobal(point.toPoint()), QPoint(), QPoint(0, delta),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window_, &event);
        };
        auto *info = item("informationButton", viewer_);
        auto *panel = item("informationPanel", viewer_);
        auto *theme = engine_.singletonInstance<QObject *>("VetroLook.Shell", "Theme");
        auto *photoTitle = item("photoTitle", viewer_);
        if (photoTitle && theme) {
            const bool light = theme->property("light").toBool();
            theme->setProperty("light", true);
            check(photoTitle->property("color").value<QColor>() == Qt::white,
                  "the viewer title stays white in the light theme");
            theme->setProperty("light", light);
        }
        if (info && theme) {
            const bool russian = theme->property("russian").toBool();
            theme->setProperty("russian", true);
            auto *hint = info->findChild<QObject *>("glassHint");
            QTest::mouseMove(window_, sceneRect(info).center().toPoint(), 20);
            check(hint && waitFor([&] { return hint->property("visible").toBool(); })
                       && hint->property("text").toString() == QString::fromUtf8("Информация"),
                  "the glass tooltip follows the selected language");
            theme->setProperty("russian", russian);
        }
        click(info);
        check(panel && waitFor([&] { return panel->isVisible(); }), "Information opens the photo details");
        check(panel && panel->width() > 60 && panel->width() < 394,
              "short photo details determine the information panel width");
        if (!shots_.isEmpty())
            grab("viewer-information");
        key(Qt::Key_Escape);
        check(session_.state() == ViewerSession::Ready, "Escape dismisses details and leaves the photo open");

        auto *copy = item("copyButton", viewer_);
        auto *clipboard = QGuiApplication::clipboard();
        auto original = std::make_unique<QMimeData>();
        if (const auto *mime = clipboard->mimeData()) {
            for (const auto &format : mime->formats())
                original->setData(format, mime->data(format));
        }
        click(copy);
        check(copy && waitFor([&] { return clipboard->image().size() == session_.frameSize(); }),
              "Copy puts the photo on the system clipboard");
        clipboard->setMimeData(original.release());
        auto *favourite = item("favouriteButton", viewer_);
        click(favourite);
        check(session_.favourite(), "the heart adds the current photo to favourites");
        gallery_.setFavouritesOnly(true);
        check(gallery_.count() == 1 && gallery_.idAt(0) == session_.currentId(), "the library can show favourites only");
        gallery_.setFavouritesOnly(false);
        click(favourite);
        check(!session_.favourite(), "clicking the heart again removes the favourite");

        auto *edit = item("editButton", viewer_);
        if (edit && theme) {
            const bool russian = theme->property("russian").toBool();
            theme->setProperty("russian", true);
            check(edit->property("text").toString() == QLatin1String("Edit"), "the edit button is titled Edit in Russian");
            theme->setProperty("russian", russian);
        }
        click(edit);
        auto *edits = viewer_->findChild<PhotoEdits *>("photoEdits");
        if (edits && viewer_->property("editing").toBool()) {
            auto *tools = item("editorTools", viewer_);
            auto *filmstrip = item("filmstrip", viewer_);
            check(tools && filmstrip && waitFor([&] { return tools->isVisible() && filmstrip->isVisible(); })
                  && tools->width() == 350 && tools->x() > window_->width() / 2,
                  "Edit opens a right-hand panel and keeps the viewer filmstrip");
            if (!shots_.isEmpty())
                grab("viewer-edit");
            auto *editor = item("photoEditor", viewer_);
            auto *miniDock = item("editorMiniDock", viewer_);
            auto *normalChrome = item("viewerNormalChrome", viewer_);
            auto *cancel = item("editorCancelTool", viewer_);
            auto *confirm = item("editorConfirmTool", viewer_);
            const auto visibleItem = [](auto &&find, QQuickItem *parent, const QString &name) -> QQuickItem * {
                if (!parent || !parent->isVisible())
                    return nullptr;
                if (parent->objectName() == name)
                    return parent;
                for (auto *child : parent->childItems()) {
                    if (auto *result = find(find, child, name))
                        return result;
                }
                return nullptr;
            };
            const auto openTool = [&](const char *name) {
                click(item(name, viewer_));
                return miniDock && normalChrome && waitFor([&] {
                    return miniDock->isVisible() && miniDock->isEnabled() && !normalChrome->isVisible()
                           && tools->property("progress").toReal() > .998;
                });
            };
            const auto expanded = [&] {
                return waitFor([&] { return tools->width() == 350 && normalChrome->isVisible(); });
            };
            const QSize source = session_.frameSize();
            check(openTool("editorCrop"), "Crop morphs Edit into the top dock and hides normal controls");
            auto *overlay = item("editorCropOverlay", viewer_);
            check(overlay && overlay->isVisible() && editor
                  && editor->property("selection").toRectF() == QRectF(0, 0, 1, 1),
                  "Crop initially covers the whole photo");
            if (!shots_.isEmpty())
                grab("viewer-edit-crop");
            const auto pick = [&](const char *button, const char *choice) {
                click(item(button, viewer_));
                auto *options = item("editorToolOptions", viewer_);
                if (!options || !waitFor([&] { return options->opacity() > .99; }))
                    return false;
                auto *target = visibleItem(visibleItem, options, QLatin1String(choice));
                if (!target)
                    return false;
                click(target);
                return true;
            };
            check(pick("editorOptions", "editorOption-portrait") && editor
                  && editor->property("pickedLabel").toString() == QLatin1String("4:5"),
                  "the crop menu switches to the chosen 4:5 aspect");
            click(cancel);
            check(normalChrome && expanded() && !edits->dirty(), "cancelling Crop restores Edit without a draft change");
            check(openTool("editorCrop") && pick("editorOptions", "editorOption-portrait"),
                  "Crop can reopen and select an aspect");
            click(confirm);
            check(expanded() && edits->dirty() && std::abs(edits->size().width() / qreal(edits->size().height()) - .8) < .005,
                  "confirming Crop applies the selected aspect to the draft");
            edits->undo();
            check(openTool("editorRotate"), "Rotate morphs Edit into the top dock");
            auto *ruler = item("editorAngleRuler", viewer_);
            check(ruler && waitFor([&] { return ruler->isVisible(); }) && ruler->property("minimum").toInt() == -180
                  && ruler->property("maximum").toInt() == 180, "Rotate shows the signed ruler in the lower dock");
            if (ruler && ruler->isVisible()) {
                QTest::mouseMove(window_, sceneRect(ruler).center().toPoint(), 20);
                key(Qt::Key_Up);
                check(!ruler->hasActiveFocus() && waitFor([&] { return ruler->property("value").toInt() == 1; }),
                      "an arrow adjusts the hovered rotation ruler without assigning focus");
                wheelAt(ruler, -120);
                check(waitFor([&] { return ruler->property("value").toInt() == 0; }),
                      "the wheel returns the rotation ruler by one tick");
                QTest::mouseMove(window_, QPoint(20, window_->height() / 2), 20);
                key(Qt::Key_Right);
                check(ruler->property("value").toInt() == 0, "the rotation ruler releases keyboard arrows outside its bounds");
            }
            if (!shots_.isEmpty())
                grab("viewer-edit-rotate");
            check(pick("editorOptions", "editorOption-left") && waitFor([&] {
                return std::abs(viewer_->property("visibleAngle").toReal() + 90) < .001;
            }), "the left-turn preset animates a preview");
            click(confirm);
            check(normalChrome && expanded() && waitFor([&] { return edits->size() == source.transposed(); }),
                  "confirming the preview applies the quarter-turn to the draft");
            edits->undo();
            const auto openPalette = [&] {
                click(item("editorColour", viewer_));
                auto *options = item("editorToolOptions", viewer_);
                auto *palette = item("editorPalette", viewer_);
                return options && palette && waitFor([&] { return options->opacity() > .99 && palette->isVisible(); })
                    ? palette : nullptr;
            };
            const auto inkIs = [editor](const QColor &colour) {
                return editor && editor->property("ink").value<QColor>() == colour;
            };
            check(openTool("editorDraw"), "Draw morphs Edit into the top dock");
            const auto windowCount = QGuiApplication::topLevelWindows().size();
            auto *palette = openPalette();
            check(palette && QGuiApplication::topLevelWindows().size() == windowCount,
                  "the colour palette opens inside the viewer without a dialog window");
            if (palette) {
                click(visibleItem(visibleItem, palette, QStringLiteral("editorSwatch-5")));
                check(inkIs(QColor("#39cf83")), "a colour swatch updates the drawing ink");
                click(item("editorColourPlane", viewer_));
                check(!inkIs(QColor("#39cf83")), "the gradient updates the drawing ink");
                const auto beforeHue = editor->property("ink").value<QColor>();
                click(item("editorHue", viewer_));
                check(!inkIs(beforeHue), "the hue slider updates the drawing ink");
                click(item("editorInkHex", viewer_));
                key(Qt::Key_A, Qt::ControlModifier);
                type("1297e6");
                key(Qt::Key_Return);
                check(inkIs(QColor("#1297e6")), "the Hex field accepts and applies a custom colour");
                if (!shots_.isEmpty())
                    grab("viewer-edit-palette");
                key(Qt::Key_Escape);
                check(waitFor([&] { return !palette->isVisible(); })
                      && editor->property("tool").toString() == QLatin1String("draw"),
                      "Escape dismisses the colour palette without leaving Draw");
            }
            click(cancel);
            check(expanded(), "cancelling Draw restores the Edit panel");
            check(openTool("editorSelect"), "Select morphs Edit into the top dock");
            check(openPalette() && inkIs(QColor("#1297e6")), "Select shares the drawing palette and chosen ink");
            click(item("editorColour", viewer_));
            auto *toolOptions = item("editorToolOptions", viewer_);
            check(toolOptions && waitFor([&] { return !toolOptions->isVisible(); }),
                  "the eyedropper button also closes the palette");
            check(pick("editorShapeChoice", "editorOption-dashed") && editor
                  && editor->property("shape").toInt() == PhotoEdits::DashedRectangle,
                  "the shape menu offers a dashed rectangle");
            if (toolOptions)
                waitFor([&] { return !toolOptions->isVisible(); });
            click(item("editorBrushSize", viewer_));
            auto *brush = item("editorBrushRuler", viewer_);
            check(brush && waitFor([&] { return brush->isVisible(); })
                  && brush->property("minimum").toInt() == 1 && brush->property("maximum").toInt() == 20,
                  "the brush ruler spans sizes 1 through 20");
            if (brush && toolOptions && waitFor([&] { return toolOptions->property("progress").toDouble() > .998; })) {
                const int size = brush->property("value").toInt();
                QTest::mouseMove(window_, sceneRect(brush).center().toPoint(), 20);
                check(waitFor([&] { return brush->property("hovered").toBool(); }), "the pointer enters the open brush ruler");
                wheelAt(brush, 240);
                check(waitFor([&] { return brush->property("value").toInt() == size + 2; }),
                      "two wheel notches add two ticks on the brush ruler");
                key(Qt::Key_Left);
                check(waitFor([&] { return brush->property("value").toInt() == size + 1; }),
                      "the arrow adjusts the hovered brush ruler after editing a Hex colour");
            }
            edits->mark(PhotoEdits::DashedRectangle, {QPointF(.1, .1), QPointF(.9, .9)}, Qt::red, .02);
            click(cancel);
            check(normalChrome && expanded() && !edits->dirty(), "cancelling Select removes its provisional marks");
            edits->rotate(1);
            check(edits->size() == source.transposed(), "the real editor rotates the draft");
            edits->crop(QRectF(.25, .25, .5, .5));
            const QSize cropped = edits->size();
            edits->mark(PhotoEdits::Arrow, {QPointF(.1, .1), QPointF(.9, .9)}, Qt::red, .02);
            const QImage annotated = edits->image();
            QTemporaryDir output;
            const QString file = output.filePath("edited.png");
            QSignalSpy save(edits, &PhotoEdits::saved);
            edits->saveCopy(QUrl::fromLocalFile(file));
            check(waitFor([&] { return !save.isEmpty(); }) && save.first().first().toBool()
                  && QImage(file).convertToFormat(annotated.format()) == annotated,
                  "the editor exports its cropped and annotated draft to a new PNG");
            edits->undo();
            check(edits->size() == cropped && edits->image() != annotated, "Undo removes the last annotation");
            key(Qt::Key_Escape);
            check(viewer_->property("openPanel").toString().isEmpty() && edits->dirty(),
                  "closing Edit leaves the applied changes on the current photo");
        } else {
            check(false, "Edit opens the photo editor");
        }
        QTest::qWait(220);
        key(Qt::Key_Right);
        check(viewer_->property("waitingForSlide").toBool() || viewer_->property("sliding").toBool(),
              "normal navigation animates to the next photo");
        key(Qt::Key_Right);
        check(!viewer_->property("waitingForSlide").toBool() && !viewer_->property("sliding").toBool(),
              "rapid navigation skips the slide animation");
        check(ready("demo-00003"), "rapid navigation lands on the most recent photo");
        key(Qt::Key_Escape);
        waitFor([&] { return session_.state() == ViewerSession::Closed && grid_->hasActiveFocus(); });
    }

    void fullScreen()
    {
        const QRect start = window_->geometry();
        QSignalSpy transitions(window_, SIGNAL(windowAnimatingChanged()));
        press(Qt::Key_F11);
        check(waitFor([&] { return window_->visibility() == QWindow::FullScreen
                                  && !window_->property("windowAnimating").toBool(); }),
              "the transition finishes in native full screen");
        check(transitions.count() >= 2, "F11 starts and completes an animated window transition");
        press(Qt::Key_F11);
        check(waitFor([&] { return window_->visibility() == QWindow::Windowed
                                  && !window_->property("windowAnimating").toBool() && window_->geometry() == start; }),
              "leaving full screen restores the window geometry");
        check(transitions.count() >= 4, "leaving full screen also animates the window");
    }

    void errorState()
    {
        waitFor([this] { return grid_->hasActiveFocus(); });
        grid_->setProperty("currentIndex", 999);
        QTest::qWait(50);
        const bool focused = grid_->hasActiveFocus();
        key(Qt::Key_Return);
        const bool failed = waitFor([this] { return session_.state() == ViewerSession::Failed; });
        check(failed, "a damaged file reports an error");
        if (!failed)
            describe(QStringLiteral("grid focus before Enter %1").arg(focused));
        auto *panel = item("errorPanel", viewer_);
        check(panel && panel->isVisible() && !session_.errorText().isEmpty(), "the error is on screen");
        grab("viewer-error");
        key(Qt::Key_Escape);
        check(session_.state() == ViewerSession::Closed, "Escape leaves the error");
    }

    void search()
    {
        waitFor([this] { return grid_->hasActiveFocus(); });
        grid_->setProperty("currentIndex", 0);
        auto *input = item("searchInput", library_);
        check(input != nullptr, "the search field exists");
        if (!input)
            return;
        key(Qt::Key_F, Qt::ControlModifier);
        check(waitFor([&] { return input->hasActiveFocus(); }), "Ctrl+F focuses search");
        auto *pill = item("searchPill", library_);
        auto *cross = item("closeSearchButton", library_);
        check(pill && cross && waitFor([&] { return cross->isVisible() && pill->property("expanded").toBool(); }),
              "the expanded empty search has a close button");
        if (cross && item("libraryDock", library_)) {
            QTest::qWait(360);
            ensureActive();
            QTest::mouseClick(window_, Qt::LeftButton, Qt::NoModifier, sceneRect(cross).center().toPoint());
            check(waitFor([&] { return grid_->hasActiveFocus() && !pill->property("expanded").toBool(); }),
                  "clicking the search cross collapses the empty search and restores focus");
        }
        key(Qt::Key_F, Qt::ControlModifier);
        type("00042");
        check(waitFor([this] { return gallery_.count() == 1; }), "typing filters the gallery");
        key(Qt::Key_Down);
        check(waitFor([this] { return grid_->hasActiveFocus(); }), "Down leaves the field for the grid");
        key(Qt::Key_Return);
        check(ready("demo-00042"), "the filtered result opens by its stable id");
        key(Qt::Key_Escape);
        waitFor([this] { return grid_->hasActiveFocus(); });
        key(Qt::Key_F, Qt::ControlModifier);
        key(Qt::Key_Escape);
        check(waitFor([this] { return gallery_.count() == 50000; }), "Escape clears the search");
        check(waitFor([this] { return gridIndex() == 41; }), "the same photo stays selected after the reset");
        key(Qt::Key_Escape);
        check(waitFor([this] { return grid_->hasActiveFocus(); }), "a second Escape returns to the grid");
        key(Qt::Key_Home);
    }

    void folderMotion()
    {
        auto *folders = item("folderGrid", library_);
        auto *morph = item("folderMorph", library_);
        if (!folders || !morph) {
            check(false, "folder grid and morph exist");
            return;
        }
        const auto phase = [morph] { return morph->property("phase").toString(); };
        const auto progress = [morph] { return morph->property("progress").toDouble(); };
        QMetaObject::invokeMethod(library_, "setViewMode", Q_ARG(QVariant, 1));
        check(waitFor([&] { return folders->hasActiveFocus() &&
                                  folders->property("currentItem").value<QQuickItem *>(); }),
              "folders have a keyboard selection");
        grab("folders-vap");
        key(Qt::Key_Return);
        check(waitFor([&] { return phase() == "opening" && progress() > .05; }),
              "opening a folder starts the paper flight");
        const auto flights = morph->property("flights").value<QJSValue>().toVariant().toList();
        check(flights.size() == 3, "three papers fly from the selected folder into its photo tiles");
        for (const auto &flight : flights)
            check(gallery_.rowOf(flight.toMap().value("id").toString()) >= 0, "paper lands on its own photo");
        if (!shots_.isEmpty() && phase() == "opening")
            check(window_->grabWindow().save(shots_ + "/folders-flight.png"), "save folder flight screenshot");
        check(waitFor([&] { return phase() == "open" && grid_->hasActiveFocus(); }),
              "folder finishes opening and focuses its photo grid");
        const QString opened = gallery_.folder();
        check(!opened.isEmpty() && gallery_.count() == 500, "selection opens the correct album");

        QMetaObject::invokeMethod(morph, "beginScrub");
        QMetaObject::invokeMethod(morph, "scrub", Q_ARG(QVariant, .9), Q_ARG(QVariant, 1000.0));
        check(phase() == "scrubbing" && std::abs(progress() - .852) < .001,
              "pinch maps the 0.9 scale to VAP's 0.852 progress");
        QMetaObject::invokeMethod(morph, "endScrub", Q_ARG(QVariant, true));
        check(waitFor([&] { return phase() == "open" && gallery_.folder() == opened; }),
              "a cancelled pinch returns to the open album");

        key(Qt::Key_Backspace);
        check(waitFor([&] { return phase() == "returning" && progress() < .95; }),
              "Backspace flies the papers back into the folder");
        check(morph->property("plateProgress").toDouble() > .999,
              "the front plate stays open until the papers return");
        check(waitFor([&] { return phase() == "settling"; }),
              "the front plate closes after the paper flight");
        check(waitFor([&] { return phase() == "closed" && gallery_.folder().isEmpty() &&
                                  folders->hasActiveFocus(); }),
              "closing restores focus to the folder grid");
        QMetaObject::invokeMethod(library_, "setViewMode", Q_ARG(QVariant, 0));
    }

    static bool close(const QColor &a, const QColor &b)
    {
        return std::abs(a.red() - b.red()) < 12 && std::abs(a.green() - b.green()) < 12
               && std::abs(a.blue() - b.blue()) < 12;
    }
    QColor headerGapColor(const QImage &image) const
    {
        // In the empty top band between the menu button and the window buttons.
        const qreal ratio = window_->devicePixelRatio();
        return image.pixelColor(int((window_->width() - 260) * ratio), int(40 * ratio));
    }

    void themes()
    {
        const QImage dark = grab("library-dark");
        check(close(headerGapColor(dark), QColor("#0e0d0b")),
              "dark background is #0e0d0b (got " + headerGapColor(dark).name() + ")");
        key(Qt::Key_T, Qt::ControlModifier);
        const QImage light = grab("library-light");
        check(close(headerGapColor(light), QColor("#f3ecdc")),
              "light background is #f3ecdc (got " + headerGapColor(light).name() + ")");
        key(Qt::Key_Return);
        check(ready("demo-00001"), "the viewer opens in the light theme");
        checkFilmstrip("after reopening");
        grab("viewer-light");
        key(Qt::Key_Escape);
        waitFor([this] { return grid_->hasActiveFocus(); });
        key(Qt::Key_T, Qt::ControlModifier);
        key(Qt::Key_Return);
        check(ready("demo-00001"), "the viewer opens in the dark theme");
        grab("viewer-dark");
        key(Qt::Key_Escape);
    }

    // Every named panel is inside the window and none overlaps another.
    void checkLayout(QQuickItem *view, const QStringList &names, const QString &what)
    {
        QStringList problems;
        QList<std::pair<QString, QRectF>> rects;
        for (const QString &name : names) {
            QQuickItem *panel = view->findChild<QQuickItem *>(name);
            if (!panel) {
                problems << name + " is missing";
                continue;
            }
            if (!panel->isVisible())
                continue;
            const QRectF rect = sceneRect(panel);
            if (!QRectF(0, 0, window_->width(), window_->height()).contains(rect))
                problems << name + " leaves the window";
            for (const auto &[other, otherRect] : rects) {
                if (rect.intersects(otherRect))
                    problems << name + " overlaps " + other;
            }
            rects.append({name, rect});
        }
        check(problems.isEmpty(), what + (problems.isEmpty() ? QString() : ": " + problems.join(", ")));
    }

    bool resizeTo(int width, int height)
    {
        window_->resize(width, height);
        const bool done = waitFor([&] {
            return window_->width() == width && window_->height() == height
                   && int(library_->width()) == width && int(viewer_->width()) == width;
        });
        QTest::qWait(250);
        return done;
    }

    void resizing()
    {
        const QStringList libraryPanels{"menuButton", "windowActions", "libraryDock"};
        const QStringList viewerPanels{"backPanel", "windowActions", "previousPanel", "nextPanel",
                                       "zoomPanel", "actionDock", "editPanel", "filmstrip"};
        for (const QSize size : {QSize(800, 560), QSize(1500, 940)}) {
            const QString label = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
            check(resizeTo(size.width(), size.height()), "resize to " + label);
            const int expected = (size.width() - 48 + 16) / 200;
            check(columns() == expected, QStringLiteral("%1 columns at %2").arg(expected).arg(label));
            check(delegatesBounded(), "delegates stay bounded at " + label);
            checkLayout(library_, libraryPanels, "library chrome fits at " + label);
            grab("library-" + label);

            key(Qt::Key_Return);
            check(waitFor([this] { return session_.state() == ViewerSession::Ready; }), "photo opens at " + label);
            QTest::qWait(250);
            checkLayout(viewer_, viewerPanels, "viewer chrome fits at " + label);
            grab("viewer-" + label);
            key(Qt::Key_Escape);
            waitFor([this] { return grid_->hasActiveFocus(); });
        }
        resizeTo(1280, 800);
    }

    // Standard deviation of luminance over a logical-pixel rectangle.
    double contrast(const QImage &image, const QRectF &logical) const
    {
        const qreal ratio = window_->devicePixelRatio();
        const QRect area = QRectF(logical.topLeft() * ratio, logical.size() * ratio).toAlignedRect()
                           & image.rect();
        double sum = 0, squares = 0;
        for (int y = area.top(); y <= area.bottom(); ++y) {
            for (int x = area.left(); x <= area.right(); ++x) {
                const double value = qGray(image.pixel(x, y));
                sum += value;
                squares += value * value;
            }
        }
        const double count = std::max(1, area.width() * area.height());
        return std::sqrt(std::max(0.0, squares / count - (sum / count) * (sum / count)));
    }

    void blur()
    {
        if (window_->rendererInterface()->graphicsApi() == QSGRendererInterface::Software) {
            skip("blur: the software scene graph draws the solid fallback");
            return;
        }
        backend_.setFrames(DemoBackend::Frames::Checkerboard);
        session_.open("demo-00001");
        check(ready("demo-00001"), "a test pattern opens");
        auto *dock = item("actionDock", viewer_);
        auto *frost = item("viewerFrost", viewer_);
        auto *chrome = item("viewerChrome", viewer_);
        check(dock && frost && chrome, "dock, backdrop and chrome exist");
        if (!dock || !frost || !chrome)
            return;
        viewer_->setProperty("chromeShown", true);
        const QImage image = grab("viewer-blur-pattern");

        // Strips of equal size: inside the dock above its icons, and just above it.
        const QRectF panel = sceneRect(dock);
        const QRectF under(panel.left() + 30, panel.top() + 4, panel.width() - 60, 7);
        const QRectF beside = under.translated(0, -24);
        const double blurred = contrast(image, under);
        const double sharp = contrast(image, beside);
        check(sharp > 60, QStringLiteral("the pattern is sharp outside glass (%1)").arg(sharp, 0, 'f', 1));
        check(blurred < sharp * .25, QStringLiteral("and blurred under the panel (%1)").arg(blurred, 0, 'f', 1));

        check(frost->property("running").toBool(), "blur runs while chrome shows");
        viewer_->setProperty("chromeShown", false);
        const bool released =
            waitFor([&] { return !chrome->isVisible() && !frost->property("running").toBool(); });
        check(released, QStringLiteral("blur is released when chrome hides (shown %1, visible %2, running %3)")
                            .arg(viewer_->property("chromeShown").toBool())
                            .arg(chrome->isVisible())
                            .arg(frost->property("running").toBool()));
        viewer_->setProperty("chromeShown", true);
        session_.close();
        backend_.setFrames(DemoBackend::Frames::Landscapes);
    }

    QQmlApplicationEngine &engine_;
    DemoBackend &backend_;
    GalleryModel &gallery_;
    ViewerSession &session_;
    const QString shots_;
    QQuickWindow *window_ = nullptr;
    QQuickItem *library_ = nullptr;
    QQuickItem *viewer_ = nullptr;
    QQuickItem *grid_ = nullptr;
    QTextStream out_{stdout};
    Trail trail_;
    int passed_ = 0;
    int failed_ = 0;
    int skipped_ = 0;
    int interruptions_ = 0;
};

}  // namespace

int runSmoke(QQmlApplicationEngine &engine, DemoBackend &backend, GalleryModel &gallery,
             ViewerSession &session, const QString &screenshotDirectory)
{
    return Smoke(engine, backend, gallery, session, screenshotDirectory).run();
}

}  // namespace vetro

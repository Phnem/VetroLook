// SPDX-License-Identifier: GPL-3.0-or-later
// Contract tests for the shell side of the media seam. The backend here answers
// only when told to, so the order of decode results is under the test's control.
#include <QBuffer>
#include <QColorSpace>
#include <QSignalSpy>
#include <QTest>
#include <thread>

#include "gallerymodel.h"
#include "mediabackend.h"
#include "mediaimage.h"
#include "viewersession.h"

using vetro::AssetInfo;
using vetro::GalleryModel;
using vetro::MediaBackend;
using vetro::ViewerSession;

class ManualBackend final : public MediaBackend {
    Q_OBJECT
public:
    QStringList names{"alpha", "bravo", "charlie", "delta"};
    QList<quint64> requested;
    QList<quint64> cancelled;
    bool answerImmediately = false;

    int assetCount() const override { return names.size(); }
    AssetInfo assetAt(int index) const override
    {
        return {"id-" + names.at(index), names.at(index), {}};
    }
    int indexOf(const QString &id) const override { return names.indexOf(id.mid(3)); }
    void requestFrame(quint64 request, const QString &) override
    {
        requested.append(request);
        if (answerImmediately)
            answer(request);
    }
    void cancelFrame(quint64 request) override { cancelled.append(request); }

    void answer(quint64 request, int width = 4)
    {
        QImage image(width, 2, QImage::Format_RGB32);
        image.fill(Qt::red);
        emit frameReady(request, image);
    }
    void fail(quint64 request) { emit frameFailed(request, "broken"); }
    void remove(const QString &name)
    {
        emit assetsAboutToChange();
        names.removeAll(name);
        emit assetsChanged();
    }
};

class SessionTest final : public QObject {
    Q_OBJECT
private slots:
    void convertsEmbeddedImageProfiles_data()
    {
        QTest::addColumn<QColorSpace>("profile");
        QTest::newRow("sRGB") << QColorSpace(QColorSpace::SRgb);
        QTest::newRow("Display P3") << QColorSpace(QColorSpace::DisplayP3);
        QTest::newRow("Adobe RGB") << QColorSpace(QColorSpace::AdobeRgb);
    }

    void convertsEmbeddedImageProfiles()
    {
        QFETCH(QColorSpace, profile);
        QImage source(48, 32, QImage::Format_RGB32);
        source.fill(QColor(210, 84, 32));
        source.setColorSpace(profile);
        QByteArray data;
        QBuffer encoded(&data);
        QVERIFY(encoded.open(QIODevice::WriteOnly));
        QVERIFY(source.save(&encoded, "PNG"));

        const auto picture = vetro::readMediaPicture(data, "png", 24);
        QCOMPARE(picture.originalSize, QSize(48, 32));
        QCOMPARE(picture.image.size(), QSize(24, 16));
        QCOMPARE(picture.image.colorSpace(), QColorSpace(QColorSpace::SRgb));
        QCOMPARE(picture.image.pixelColor(0, 0),
                 source.convertedToColorSpace(QColorSpace::SRgb).pixelColor(0, 0));
    }

    void opensAndDeliversAFrame()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);
        QCOMPARE(session.state(), ViewerSession::Closed);

        session.open("id-bravo");
        QCOMPARE(session.state(), ViewerSession::Loading);
        QCOMPARE(session.title(), "bravo");
        QCOMPARE(session.currentRow(), 1);
        backend.answer(backend.requested.last(), 7);
        QCOMPARE(session.state(), ViewerSession::Ready);
        QCOMPARE(session.frameSize(), QSize(7, 2));
    }

    void dropsStaleResults()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);

        session.open("id-alpha");
        const quint64 first = backend.requested.last();
        session.open("id-bravo");
        const quint64 second = backend.requested.last();
        QVERIFY(second > first);
        QCOMPARE(backend.cancelled, QList<quint64>{first});

        backend.answer(first, 100);  // late success
        backend.fail(first);         // late failure
        QCOMPARE(session.state(), ViewerSession::Loading);
        QVERIFY(session.frame().isNull());

        backend.answer(second, 9);
        QCOMPARE(session.frameSize().width(), 9);
        backend.answer(first, 100);  // even after the right one arrived
        QCOMPARE(session.frameSize().width(), 9);
    }

    void reopeningTheSameFileUsesANewNumber()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);

        session.open("id-alpha");
        const quint64 first = backend.requested.last();
        session.close();
        session.open("id-alpha");
        backend.answer(first);
        QCOMPARE(session.state(), ViewerSession::Loading);
        QCOMPARE(backend.requested.size(), 2);
    }

    void ignoresResultsAfterClose()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);

        session.open("id-alpha");
        const quint64 request = backend.requested.last();
        session.close();
        backend.answer(request);
        QCOMPARE(session.state(), ViewerSession::Closed);
        QVERIFY(session.frame().isNull());
        QCOMPARE(backend.cancelled, QList<quint64>{request});
    }

    void reportsFailureAndRetries()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);

        session.open("id-alpha");
        backend.fail(backend.requested.last());
        QCOMPARE(session.state(), ViewerSession::Failed);
        QCOMPARE(session.errorText(), "broken");
        session.retry();
        QCOMPARE(session.state(), ViewerSession::Loading);
        QVERIFY(session.errorText().isEmpty());
        backend.answer(backend.requested.last());
        QCOMPARE(session.state(), ViewerSession::Ready);

        session.open("id-nothing");
        QCOMPARE(session.state(), ViewerSession::Failed);
        QCOMPARE(backend.requested.size(), 2);  // unknown ids are never requested
    }

    void acceptsAnAnswerGivenInsideTheRequest()
    {
        ManualBackend backend;
        backend.answerImmediately = true;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);
        session.open("id-delta");
        QCOMPARE(session.state(), ViewerSession::Ready);
        QVERIFY(backend.cancelled.isEmpty());
    }

    void acceptsAnAnswerFromAnotherThread()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);
        session.open("id-delta");
        const quint64 request = backend.requested.last();
        std::thread worker([&] { backend.answer(request); });
        worker.join();
        QCOMPARE(session.state(), ViewerSession::Loading);  // queued, not yet run
        QTRY_COMPARE(session.state(), ViewerSession::Ready);
    }

    void filterKeepsSelectionByStableId()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);
        session.open("id-delta");
        QCOMPARE(session.currentRow(), 3);

        QSignalSpy moved(&session, &ViewerSession::selectionChanged);
        gallery.setFilter("l");  // alpha, charlie, delta
        QCOMPARE(gallery.count(), 3);
        QCOMPARE(session.currentId(), "id-delta");
        QCOMPARE(session.currentRow(), 2);
        QCOMPARE(moved.size(), 1);

        session.step(-1);
        QCOMPARE(session.currentId(), "id-charlie");
        session.step(-10);
        QCOMPARE(session.currentId(), "id-alpha");

        gallery.setFilter("bravo");  // hides the open file
        QCOMPARE(session.currentRow(), -1);
        const auto requests = backend.requested.size();
        session.step(1);
        QCOMPARE(session.currentId(), "id-alpha");
        QCOMPARE(backend.requested.size(), requests);
    }

    void survivesCatalogChanges()
    {
        ManualBackend backend;
        GalleryModel gallery(backend);
        ViewerSession session(backend, gallery);
        session.open("id-charlie");

        backend.remove("alpha");
        QCOMPARE(session.currentId(), "id-charlie");
        QCOMPARE(session.currentRow(), 1);

        const quint64 request = backend.requested.last();
        backend.remove("charlie");
        QCOMPARE(session.state(), ViewerSession::Closed);
        backend.answer(request);
        QCOMPARE(session.state(), ViewerSession::Closed);
        QCOMPARE(gallery.rowOf("id-charlie"), -1);
    }
};

QTEST_GUILESS_MAIN(SessionTest)
#include "tst_session.moc"

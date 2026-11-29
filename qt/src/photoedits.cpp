// SPDX-License-Identifier: GPL-3.0-or-later
#include "photoedits.h"

#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QImageWriter>
#include <QLineF>
#include <QPainter>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

namespace vetro {
namespace {

QImage oriented(QImage image, int turns)
{
    return turns % 4 == 0 ? image : image.transformed(QTransform().rotate(turns * 90));
}

QImage readPhoto(const QImage &preview, const QString &path)
{
    if (path.isEmpty())
        return preview;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    return reader.read();
}

}  // namespace

PhotoEdits::~PhotoEdits()
{
    worker_.waitForDone();
}

void PhotoEdits::begin(const QImage &preview, const QString &path, int turns)
{
    preview_ = preview;
    path_ = path;
    orientation_ = turns;
    edits_.clear();
    batchStart_.reset();
    draft_ = oriented(preview_, orientation_);
    emit changed();
}

void PhotoEdits::discard()
{
    begin({}, {}, 0);
}

QImage PhotoEdits::apply(QImage image, const Edit &edit)
{
    if (image.isNull())
        return {};
    if (edit.angle != 0) {
        const auto transform = QTransform().rotate(edit.angle);
        return image.transformed(transform, std::fmod(edit.angle, 90) == 0
                                             ? Qt::FastTransformation : Qt::SmoothTransformation);
    }
    if (edit.crop.isValid()) {
        const auto &r = edit.crop;
        const QRectF pixels(r.x() * image.width(), r.y() * image.height(),
                           r.width() * image.width(), r.height() * image.height());
        return image.copy(pixels.toAlignedRect().intersected(image.rect()));
    }

    image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal width = std::max<qreal>(.25, edit.width * std::min(image.width(), image.height()));
    QPen pen(edit.color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (edit.tool == DashedRectangle)
        pen.setDashPattern({3, 2});
    painter.setPen(pen);
    QPolygonF pixels;
    pixels.reserve(edit.points.size());
    for (const auto &point : edit.points)
        pixels.append(QPointF(point.x() * image.width(), point.y() * image.height()));
    const QPointF start = pixels.first(), end = pixels.last();
    const QRectF bounds = QRectF(start, end).normalized();
    switch (edit.tool) {
    case Pen:
        painter.drawPolyline(pixels);
        break;
    case Arrow: {
        const QLineF line(start, end);
        if (line.length() < 1)
            break;
        const QPointF heading = (end - start) / line.length();
        const QPointF normal(-heading.y(), heading.x());
        const qreal head = std::min(line.length() / 2, width * 4);
        painter.drawLine(line);
        painter.drawPolyline(QPolygonF{end - heading * head + normal * (head * .55), end,
                                       end - heading * head - normal * (head * .55)});
        break;
    }
    case Rectangle:
    case DashedRectangle: painter.drawRect(bounds); break;
    case Ellipse: painter.drawEllipse(bounds); break;
    }
    painter.end();
    return image;
}

void PhotoEdits::add(Edit edit)
{
    if (draft_.isNull())
        return;
    draft_ = apply(std::move(draft_), edit);
    edits_.push_back(std::move(edit));
    emit changed();
}

void PhotoEdits::rotate(int turns)
{
    rotateDegrees(qreal(turns) * 90);
}

void PhotoEdits::rotateDegrees(qreal angle)
{
    if (!std::isfinite(angle))
        return;
    Edit edit;
    edit.angle = std::remainder(angle, 360);
    if (edit.angle != 0)
        add(std::move(edit));
}

void PhotoEdits::beginBatch()
{
    if (!batchStart_)
        batchStart_ = edits_.size();
}

void PhotoEdits::finishBatch(bool accepted)
{
    if (!batchStart_)
        return;
    const size_t start = *batchStart_;
    batchStart_.reset();
    if (!accepted && edits_.size() > start) {
        edits_.resize(start);
        rebuild();
    } else {
        emit changed();
    }
}

void PhotoEdits::crop(const QRectF &area)
{
    Edit edit;
    edit.crop = area.normalized().intersected(QRectF(0, 0, 1, 1));
    if (edit.crop != QRectF(0, 0, 1, 1)
        && edit.crop.width() * size().width() >= 2 && edit.crop.height() * size().height() >= 2)
        add(std::move(edit));
}

void PhotoEdits::mark(Tool tool, const QVariantList &points, const QColor &color, qreal width)
{
    if (points.size() < 2)
        return;
    Edit edit;
    edit.tool = tool;
    edit.color = color;
    edit.width = width;
    edit.points.reserve(points.size());
    for (const auto &point : points)
        edit.points.append(point.toPointF());
    add(std::move(edit));
}

void PhotoEdits::undo()
{
    if (!canUndo())
        return;
    edits_.pop_back();
    rebuild();
}

void PhotoEdits::rebuild()
{
    draft_ = composite(preview_, orientation_, edits_);
    emit changed();
}

void PhotoEdits::setBusy(bool busy)
{
    busy_ = busy;
    emit busyChanged();
}

void PhotoEdits::copyText(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

void PhotoEdits::copyPhoto(const QImage &preview, const QString &path, int turns)
{
    if (preview.isNull())
        return;
    copy([preview, path, turns] {
        auto image = readPhoto(preview, path);
        return oriented(image.isNull() ? preview : std::move(image), turns);
    });
}

void PhotoEdits::copyDraft()
{
    if (draft_.isNull())
        return;
    copy([preview = preview_, draft = draft_, path = path_, initial = orientation_, edits = edits_] {
        auto image = readPhoto(preview, path);
        return image.isNull() ? draft : composite(std::move(image), initial, edits);
    });
}

QImage PhotoEdits::composite(QImage image, int turns, const std::vector<Edit> &edits)
{
    image = oriented(std::move(image), turns);
    for (const auto &edit : edits)
        image = apply(std::move(image), edit);
    return image;
}

void PhotoEdits::copy(std::function<QImage()> compose)
{
    if (busy_)
        return;
    setBusy(true);
    worker_.start([this, compose = std::move(compose)] {
        auto image = compose();
        QMetaObject::invokeMethod(this, [this, image = std::move(image)] {
            if (!image.isNull())
                QGuiApplication::clipboard()->setImage(image);
            setBusy(false);
            emit copied(!image.isNull());
        }, Qt::QueuedConnection);
    });
}

void PhotoEdits::saveCopy(const QUrl &url)
{
    if (busy_ || !dirty() || !url.isLocalFile())
        return;
    const QString target = url.toLocalFile();
    const QFileInfo destination(target);
    const QString canonical = destination.canonicalFilePath();
    const QString suffix = destination.suffix().toLower();
    const bool jpeg = suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg");
    if (!jpeg && suffix != QLatin1String("png")) {
        emit saved(false);
        return;
    }
    if (!path_.isEmpty() && !canonical.isEmpty() && canonical == QFileInfo(path_).canonicalFilePath()) {
        emit saved(false);
        return;
    }
    setBusy(true);
    worker_.start([this, preview = preview_, path = path_, initial = orientation_, edits = edits_, target, jpeg] {
        const auto image = composite(readPhoto(preview, path), initial, edits);
        QSaveFile output(target);
        QImageWriter writer(&output, jpeg ? "jpeg" : "png");
        writer.setQuality(95);
        const bool success = !image.isNull() && output.open(QIODevice::WriteOnly)
                          && writer.write(image) && output.commit();
        QMetaObject::invokeMethod(this, [this, success] {
            setBusy(false);
            emit saved(success);
        }, Qt::QueuedConnection);
    });
}

}  // namespace vetro

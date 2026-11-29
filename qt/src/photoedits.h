// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPolygonF>
#include <QThreadPool>
#include <QUrl>
#include <QVariantList>
#include <qqmlintegration.h>
#include <functional>
#include <optional>
#include <vector>

namespace vetro {

class PhotoEdits : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage image READ image NOTIFY changed)
    Q_PROPERTY(QSize size READ size NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    using QObject::QObject;
    ~PhotoEdits() override;
    enum Tool { Pen, Arrow, Rectangle, Ellipse, DashedRectangle };
    Q_ENUM(Tool)
    QImage image() const { return draft_; }
    QSize size() const { return draft_.size(); }
    bool dirty() const { return !edits_.empty(); }
    bool canUndo() const { return edits_.size() > batchStart_.value_or(0); }
    bool busy() const { return busy_; }

    Q_INVOKABLE void begin(const QImage &preview, const QString &path, int turns);
    Q_INVOKABLE void discard();
    Q_INVOKABLE void rotate(int turns);
    Q_INVOKABLE void rotateDegrees(qreal angle);
    Q_INVOKABLE void beginBatch();
    Q_INVOKABLE void finishBatch(bool accepted);
    Q_INVOKABLE void crop(const QRectF &area);
    Q_INVOKABLE void mark(Tool tool, const QVariantList &points, const QColor &color, qreal width);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void copyPhoto(const QImage &preview, const QString &path, int turns);
    Q_INVOKABLE void copyDraft();
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void saveCopy(const QUrl &url);

signals:
    void changed();
    void busyChanged();
    void copied(bool success);
    void saved(bool success);

private:
    // Relative coordinates let the same edits apply to the preview and original.
    struct Edit {
        qreal angle = 0;
        QRectF crop;
        Tool tool = Pen;
        QPolygonF points;
        QColor color;
        qreal width = 0;
    };
    static QImage apply(QImage image, const Edit &edit);
    static QImage composite(QImage image, int turns, const std::vector<Edit> &edits);
    void copy(std::function<QImage()> compose);
    void rebuild();
    void add(Edit edit);
    void setBusy(bool busy);

    QImage preview_, draft_;
    QString path_;
    int orientation_ = 0;
    std::vector<Edit> edits_;
    std::optional<size_t> batchStart_;
    bool busy_ = false;
    QThreadPool worker_;
};

}  // namespace vetro

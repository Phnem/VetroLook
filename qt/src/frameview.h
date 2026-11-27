// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QQuickItem>

namespace vetro {

// The surface a decoded frame is shown on. It stretches the image over its own
// rectangle; fitting, zoom and rotation belong to the QML around it. Video will
// need a different item that wraps the playback engine's texture.
class FrameView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage image READ image WRITE setImage NOTIFY imageChanged)

public:
    explicit FrameView(QQuickItem *parent = nullptr);

    QImage image() const { return image_; }
    void setImage(const QImage &image);

signals:
    void imageChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    QImage image_;
    bool textureDirty_ = true;
};

}  // namespace vetro

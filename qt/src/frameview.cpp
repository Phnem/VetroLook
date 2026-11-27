// SPDX-License-Identifier: GPL-3.0-or-later
#include "frameview.h"

#include <QQuickWindow>
#include <QSGImageNode>

namespace vetro {

FrameView::FrameView(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void FrameView::setImage(const QImage &image)
{
    if (image.cacheKey() == image_.cacheKey())
        return;
    image_ = image;
    textureDirty_ = true;
    update();
    emit imageChanged();
}

QSGNode *FrameView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(oldNode);
    if (image_.isNull() || width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
        node->setMipmapFiltering(QSGTexture::Linear);
        textureDirty_ = true;
    }
    if (textureDirty_) {
        node->setTexture(window()->createTextureFromImage(image_, QQuickWindow::TextureHasMipmaps));
        textureDirty_ = false;
    }
    node->setRect(boundingRect());
    return node;
}

void FrameView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    update();
}

void FrameView::itemChange(ItemChange change, const ItemChangeData &data)
{
    // The texture belongs to the window it was created for.
    if (change == ItemSceneChange)
        textureDirty_ = true;
    QQuickItem::itemChange(change, data);
}

}  // namespace vetro

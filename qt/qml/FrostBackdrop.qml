import QtQuick
import QtQuick.Effects

Item {
    id: frost
    required property Item content
    readonly property Item texture: blurredTexture
    readonly property bool available: GraphicsInfo.api !== GraphicsInfo.Software
                                      && GraphicsInfo.api !== GraphicsInfo.Null
                                      && GraphicsInfo.api !== GraphicsInfo.Unknown
    readonly property size reducedSize: Qt.size(Math.max(1, Math.ceil(width / 4)),
                                                Math.max(1, Math.ceil(height / 4)))

    ShaderEffectSource {
        id: capture
        visible: false
        sourceItem: frost.available ? frost.content : null
        textureSize: frost.reducedSize
        smooth: true
    }

    MultiEffect {
        id: blur
        width: frost.reducedSize.width
        height: frost.reducedSize.height
        visible: false
        source: frost.available ? capture : null
        blurEnabled: true
        blur: 1.0
        blurMax: 24
        autoPaddingEnabled: false
    }

    ShaderEffectSource {
        id: blurredTexture
        visible: false
        sourceItem: frost.available ? blur : null
        textureSize: frost.reducedSize
        smooth: true
    }
}

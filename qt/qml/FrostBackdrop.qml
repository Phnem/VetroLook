import QtQuick
import QtQuick.Effects

// One blurred, quarter-resolution copy of the live content. Glass panels sample
// it only inside their own rounded shape; the screen itself is never blurred.
// The copy updates when the content changes and is dropped while no glass shows.
// Place it over the content with the same geometry.
Item {
    id: frost
    required property Item content
    property bool active: true
    readonly property Item texture: blurred
    readonly property bool available: GraphicsInfo.api !== GraphicsInfo.Software
                                      && GraphicsInfo.api !== GraphicsInfo.Null
                                      && GraphicsInfo.api !== GraphicsInfo.Unknown
    readonly property bool running: available && active && width > 0 && height > 0
    readonly property size reducedSize: Qt.size(Math.max(1, Math.ceil(width / 4)),
                                                Math.max(1, Math.ceil(height / 4)))

    ShaderEffectSource {
        id: capture
        width: frost.reducedSize.width
        height: frost.reducedSize.height
        visible: false
        sourceItem: frost.running ? frost.content : null
        textureSize: frost.reducedSize
        smooth: true
    }

    MultiEffect {
        id: blur
        width: frost.reducedSize.width
        height: frost.reducedSize.height
        visible: frost.running
        source: capture
        blurEnabled: true
        blur: 1.0
        blurMax: 16  // 64 px on screen, a Gaussian sigma of roughly 20 to 30.
        autoPaddingEnabled: false
    }

    ShaderEffectSource {
        id: blurred
        width: frost.reducedSize.width
        height: frost.reducedSize.height
        visible: false
        sourceItem: frost.running ? blur : null
        hideSource: true
        textureSize: frost.reducedSize
        smooth: true
    }
}

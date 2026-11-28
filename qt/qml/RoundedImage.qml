import QtQuick

// A cropped thumbnail with rounded corners. Without shader support it stays square.
Item {
    id: rounded
    property real radius: 10
    property alias source: image.source
    property alias sourceSize: image.sourceSize
    readonly property int status: image.status
    readonly property bool missingVideoCover: source.toString().length === 0
        || (source.toString().startsWith("image://vetro-engine/video/")
            && (status !== Image.Ready || Math.max(image.implicitWidth, image.implicitHeight) <= 1))
    readonly property bool shaded: GraphicsInfo.api !== GraphicsInfo.Software

    Image {
        id: image
        anchors.fill: parent
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        clip: !rounded.shaded
        visible: !rounded.shaded
    }

    ShaderEffect {
        anchors.fill: parent
        visible: rounded.shaded && image.status === Image.Ready
        property var source: image
        property size itemSize: Qt.size(width, height)
        property real cornerRadius: rounded.radius
        // The texture is sampled directly, so crop here as fillMode would.
        readonly property real aspect: image.implicitHeight > 0 && width > 0 && height > 0
            ? (image.implicitWidth / image.implicitHeight) / (width / height) : 1
        property size cropScale: aspect > 1 ? Qt.size(1 / aspect, 1) : Qt.size(1, aspect)
        fragmentShader: "qrc:/shaders/shaders/rounded.frag.qsb"
    }
}

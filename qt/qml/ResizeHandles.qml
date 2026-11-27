import QtQuick

// Edge and corner zones for a frameless window. The window system does the
// resizing, which works on Windows, X11 and Wayland alike.
Item {
    id: handles
    required property Window window
    readonly property int grip: 6

    component Handle: MouseArea {
        required property int edges
        onPressed: handles.window.startSystemResize(edges)
    }

    Handle { edges: Qt.TopEdge; x: handles.grip; width: parent.width - 2 * handles.grip; height: handles.grip; cursorShape: Qt.SizeVerCursor }
    Handle { edges: Qt.BottomEdge; x: handles.grip; y: parent.height - handles.grip; width: parent.width - 2 * handles.grip; height: handles.grip; cursorShape: Qt.SizeVerCursor }
    Handle { edges: Qt.LeftEdge; y: handles.grip; width: handles.grip; height: parent.height - 2 * handles.grip; cursorShape: Qt.SizeHorCursor }
    Handle { edges: Qt.RightEdge; x: parent.width - handles.grip; y: handles.grip; width: handles.grip; height: parent.height - 2 * handles.grip; cursorShape: Qt.SizeHorCursor }
    Handle { edges: Qt.TopEdge | Qt.LeftEdge; width: handles.grip; height: handles.grip; cursorShape: Qt.SizeFDiagCursor }
    Handle { edges: Qt.TopEdge | Qt.RightEdge; x: parent.width - handles.grip; width: handles.grip; height: handles.grip; cursorShape: Qt.SizeBDiagCursor }
    Handle { edges: Qt.BottomEdge | Qt.LeftEdge; y: parent.height - handles.grip; width: handles.grip; height: handles.grip; cursorShape: Qt.SizeBDiagCursor }
    Handle { edges: Qt.BottomEdge | Qt.RightEdge; x: parent.width - handles.grip; y: parent.height - handles.grip; width: handles.grip; height: handles.grip; cursorShape: Qt.SizeFDiagCursor }
}

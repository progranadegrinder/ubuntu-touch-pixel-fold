import QtQuick 2.12
import QtQuick.Window 2.12

Window {
    id: window
    visible: true
    visibility: Window.FullScreen
    width: 720
    height: 720
    color: "#101820"

    property int frames: 0
    property int seconds: 0

    onFrameSwapped: frames += 1

    Rectangle {
        id: spinner
        width: 220
        height: 220
        anchors.centerIn: parent
        radius: 28
        color: "#26c6da"
        transformOrigin: Item.Center

        Rectangle {
            width: 36
            height: 36
            radius: 18
            color: "#ffffff"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 18
        }

        NumberAnimation on rotation {
            from: 0
            to: 360
            duration: 3000
            loops: Animation.Infinite
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 48
        color: "white"
        font.pixelSize: 32
        text: "Animated frame presentation meter"
    }

    Timer {
        interval: 1000
        repeat: true
        running: true
        onTriggered: {
            console.log("FRAME_METER second=" + (++window.seconds) +
                        " swapped=" + window.frames + " fps=" + window.frames)
            window.frames = 0
            if (window.seconds >= 12)
                Qt.quit()
        }
    }
}

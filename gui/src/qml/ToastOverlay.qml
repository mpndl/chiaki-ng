import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Item {
    id: toast
    anchors.fill: parent
    z: 1000
    enabled: false
    focus: false
    visible: opacity > 0.001
    opacity: 0.0

    property string message: ""
    property int holdDuration: 1500
    property int fadeDuration: 300
    property bool fading: false

    function show(text) {
        if (!text)
            return;
        message = String(text);
        fading = false;
        opacity = 1.0;
        hideTimer.restart();
    }

    Behavior on opacity {
        enabled: toast.fading
        NumberAnimation { duration: toast.fadeDuration; easing.type: Easing.OutQuad }
    }

    Timer {
        id: hideTimer
        interval: toast.holdDuration
        repeat: false
        onTriggered: {
            toast.fading = true;
            toast.opacity = 0.0;
        }
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 64
        width: Math.min(Math.max(160, parent.width - 80), toastLabel.implicitWidth + 44)
        height: toastLabel.implicitHeight + 22
        radius: height / 2
        color: "#dd11151b"
        border.color: "#55ffffff"
        border.width: 1

        Label {
            id: toastLabel
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 32)
            horizontalAlignment: Text.AlignHCenter
            text: toast.message
            color: "white"
            font.pixelSize: 18
            font.bold: true
            elide: Text.ElideRight
        }
    }
}

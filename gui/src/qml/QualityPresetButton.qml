import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property string title: ""
    property string specText: ""
    property bool active: false

    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    implicitWidth: 230
    implicitHeight: 72
    leftPadding: 14
    rightPadding: 14
    topPadding: 10
    bottomPadding: 10

    scale: down ? 0.985 : 1.0
    Behavior on scale {
        NumberAnimation {
            duration: 70
            easing.type: Easing.OutCubic
        }
    }

    background: Rectangle {
        radius: 8
        color: {
            if (root.active) {
                if (root.down)
                    return "#0b4f6c";
                if (root.hovered)
                    return "#18546d";
                return "#12384c";
            }
            if (root.down)
                return "#16202a";
            if (root.hovered)
                return "#343f4b";
            return "#242a32";
        }
        border.width: root.active ? 2 : 1
        border.color: {
            if (root.active) {
                if (root.down)
                    return "#9be4ff";
                return Material.accent;
            }
            if (root.down)
                return Material.accent;
            if (root.hovered)
                return "#7faad4";
            if (root.activeFocus)
                return Material.accent;
            return "#4b5563";
        }
        Behavior on color {
            ColorAnimation { duration: 110 }
        }
        Behavior on border.color {
            ColorAnimation { duration: 110 }
        }

        Rectangle {
            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
                topMargin: 1
                leftMargin: 1
                rightMargin: 1
            }
            height: 1
            radius: 1
            color: root.active ? "#55bfefff" : "#18ffffff"
        }
    }

    contentItem: ColumnLayout {
        spacing: 3

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: root.title
                color: root.active ? "#eefaff" : "#f2f4f7"
                font.pixelSize: 15
                font.bold: true
                elide: Text.ElideRight
            }

            Rectangle {
                visible: root.active
                Layout.alignment: Qt.AlignVCenter
                Layout.preferredWidth: activeLabel.implicitWidth + 14
                Layout.preferredHeight: 20
                radius: 10
                color: Material.accent

                Label {
                    id: activeLabel
                    anchors.centerIn: parent
                    text: "✓ " + qsTr("ACTIVE")
                    color: "#031722"
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 0.7
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: root.specText
            color: root.active ? "#bfe9fb" : "#c4ced8"
            font.pixelSize: 12
            elide: Text.ElideRight
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    ToolTip.visible: hovered
    ToolTip.delay: 450
    ToolTip.text: root.active
        ? qsTr("%1 — currently active").arg(root.title)
        : qsTr("Apply %1").arg(root.title)
}

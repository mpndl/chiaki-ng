import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.Basic as BasicStyle

import org.streetpea.chiaking

FocusScope {
    id: dangerZoneDialog

    property bool opened: false
    property bool exitAfterTermination: false
    property bool inputGrabbed: false
    property Item restoreFocusItem

    anchors.fill: parent
    z: 2100
    visible: opened
    enabled: visible
    focus: visible

    function openForDangerZone(exitAfter) {
        if (opened)
            return;
        exitAfterTermination = exitAfter === true;
        confirmField.text = "";
        sleepCheckbox.checked = false;
        restoreFocusItem = Window.window ? Window.window.activeFocusItem : null;
        opened = true;
        Chiaki.window.setDangerZoneDialogOpen(true);
        if (!inputGrabbed) {
            inputGrabbed = true;
            Chiaki.window.grabInput();
        }
        Qt.callLater(function() {
            if (dangerZoneDialog.opened)
                keepAliveButton.forceActiveFocus(Qt.TabFocusReason);
        });
    }

    function close() {
        if (!opened)
            return;
        opened = false;
        if (inputGrabbed) {
            inputGrabbed = false;
            Chiaki.window.releaseInput();
        }
        Chiaki.window.setDangerZoneDialogOpen(false);
        if (restoreFocusItem && restoreFocusItem.visible)
            restoreFocusItem.forceActiveFocus(Qt.TabFocusReason);
        restoreFocusItem = null;
    }

    function terminateNow(sleepConsole) {
        const exitAfter = dangerZoneDialog.exitAfterTermination;
        dangerZoneDialog.close();
        Qt.callLater(function() {
            Chiaki.window.terminateSessionDangerZone(sleepConsole, exitAfter);
        });
    }

    Keys.onEscapePressed: (event) => {
        event.accepted = true;
        dangerZoneDialog.close();
    }
    Keys.onMenuPressed: dangerZoneDialog.close()

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.72)

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            onPressed: (mouse) => mouse.accepted = true
            onWheel: (wheel) => wheel.accepted = true
        }

        Rectangle {
            id: card
            anchors.centerIn: parent
            width: Math.max(0, Math.min(540, parent.width - 48))
            height: dialogColumn.implicitHeight + 48
            radius: 12
            color: "#14171c"
            border.color: "#d94b4b"
            border.width: 1.5

            ColumnLayout {
                id: dialogColumn
                anchors.fill: parent
                anchors.margins: 24
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignHCenter
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("TERMINATE REMOTE PLAY SESSION")
                    color: "#ff6b6b"
                    font.bold: true
                    font.pixelSize: 22
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    color: "#e2e6eb"
                    font.pixelSize: 15
                    lineHeight: 1.2
                    text: qsTr("This will sever your active PS5 Remote Play session with Sony. Reconnecting will require a full ~30–50s PSN handshake. If you only want to step away, use Park Session instead.")
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Type DISCONNECT to unlock termination")
                    color: "#f5f6f8"
                    font.bold: true
                    font.pixelSize: 15
                }

                BasicStyle.TextField {
                    id: confirmField
                    Layout.fillWidth: true
                    Layout.preferredHeight: 48
                    leftPadding: 14
                    rightPadding: 14
                    topPadding: 8
                    bottomPadding: 8
                    font.pixelSize: 18
                    color: "#ffffff"
                    placeholderTextColor: "#b0b8c4"
                    selectionColor: Material.accent
                    selectedTextColor: "#ffffff"
                    horizontalAlignment: Text.AlignLeft
                    verticalAlignment: TextInput.AlignVCenter
                    placeholderText: qsTr("Type DISCONNECT")
                    selectByMouse: true
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    background: Rectangle {
                        radius: 8
                        color: "#16181d"
                        border.width: confirmField.activeFocus ? 2 : 1
                        border.color: confirmField.activeFocus ? Material.accent : "#4b5563"
                    }
                    Keys.onEscapePressed: (event) => {
                        event.accepted = true;
                        dangerZoneDialog.close();
                    }
                }

                CheckBox {
                    id: sleepCheckbox
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    checked: false
                    spacing: 10
                    leftPadding: 0
                    rightPadding: 0
                    topPadding: 2
                    bottomPadding: 2
                    font.pixelSize: 15
                    text: qsTr("Also put PS5 into Rest Mode (interrupts anyone else playing on TV!)")
                    contentItem: Text {
                        text: sleepCheckbox.text
                        font: sleepCheckbox.font
                        color: "#f1f3f5"
                        wrapMode: Text.WordWrap
                        verticalAlignment: Text.AlignVCenter
                        leftPadding: sleepCheckbox.indicator ? sleepCheckbox.indicator.width + sleepCheckbox.spacing : 0
                    }
                }

                Flow {
                    id: buttonFlow
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    Layout.preferredHeight: childrenRect.height
                    spacing: 12

                    Button {
                        id: keepAliveButton
                        width: Math.ceil(implicitWidth + 28)
                        font.pixelSize: 15
                        font.bold: true
                        leftPadding: 16
                        rightPadding: 16
                        topPadding: 10
                        bottomPadding: 10
                        text: qsTr("Keep Alive (Cancel)")
                        Material.background: Material.accent
                        Material.foreground: "white"
                        Material.roundedScale: Material.SmallScale
                        onClicked: dangerZoneDialog.close()
                        Keys.onEscapePressed: (event) => {
                            event.accepted = true;
                            dangerZoneDialog.close();
                        }
                        Keys.onReturnPressed: clicked()
                    }

                    Button {
                        id: terminateNoSleepButton
                        width: Math.ceil(implicitWidth + 28)
                        font.pixelSize: 15
                        font.bold: true
                        leftPadding: 16
                        rightPadding: 16
                        topPadding: 10
                        bottomPadding: 10
                        text: qsTr("Terminate (No Sleep)")
                        enabled: confirmField.text === "DISCONNECT"
                        opacity: enabled ? 1.0 : 0.45
                        Material.background: "#d94b4b"
                        Material.foreground: "white"
                        Material.roundedScale: Material.SmallScale
                        onClicked: dangerZoneDialog.terminateNow(false)
                        Keys.onEscapePressed: (event) => {
                            event.accepted = true;
                            dangerZoneDialog.close();
                        }
                        Keys.onReturnPressed: clicked()
                    }

                    Button {
                        id: terminateSleepButton
                        width: Math.ceil(implicitWidth + 28)
                        font.pixelSize: 15
                        font.bold: true
                        leftPadding: 16
                        rightPadding: 16
                        topPadding: 10
                        bottomPadding: 10
                        visible: sleepCheckbox.checked
                        enabled: visible && confirmField.text === "DISCONNECT"
                        opacity: enabled ? 1.0 : 0.45
                        text: qsTr("Terminate & Sleep PS5")
                        Material.background: "#d94b4b"
                        Material.foreground: "white"
                        Material.roundedScale: Material.SmallScale
                        onClicked: dangerZoneDialog.terminateNow(true)
                        Keys.onEscapePressed: (event) => {
                            event.accepted = true;
                            dangerZoneDialog.close();
                        }
                        Keys.onReturnPressed: clicked()
                    }
                }
            }
        }
    }
}

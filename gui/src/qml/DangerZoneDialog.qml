import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

Dialog {
    id: dangerZoneDialog

    property bool exitAfterTermination: false
    property bool inputGrabbed: false
    property Item restoreFocusItem

    parent: Overlay.overlay
    x: Math.round((parent ? (parent.width - width) / 2 : 0))
    y: Math.round((parent ? (parent.height - height) / 2 : 0))
    width: Math.min(760, Window.window ? Window.window.width - 60 : 760)
    modal: true
    closePolicy: Popup.CloseOnEscape
    padding: 24
    Material.roundedScale: Material.MediumScale

    function openForDangerZone(exitAfter) {
        exitAfterTermination = exitAfter === true;
        open();
    }

    function terminateNow(sleepConsole) {
        const exitAfter = dangerZoneDialog.exitAfterTermination;
        dangerZoneDialog.close();
        Qt.callLater(function() {
            Chiaki.window.terminateSessionDangerZone(sleepConsole, exitAfter);
        });
    }

    onAboutToShow: {
        confirmField.text = "";
        sleepCheckbox.checked = false;
        restoreFocusItem = Window.window ? Window.window.activeFocusItem : null;
        Chiaki.window.setDangerZoneDialogOpen(true);
        if (!inputGrabbed) {
            inputGrabbed = true;
            Chiaki.window.grabInput();
        }
        keepAliveButton.forceActiveFocus(Qt.TabFocusReason);
    }

    onClosed: {
        if (inputGrabbed) {
            inputGrabbed = false;
            Chiaki.window.releaseInput();
        }
        Chiaki.window.setDangerZoneDialogOpen(false);
        if (restoreFocusItem && restoreFocusItem.visible)
            restoreFocusItem.forceActiveFocus(Qt.TabFocusReason);
        restoreFocusItem = null;
    }

    ColumnLayout {
        spacing: 14
        Keys.onEscapePressed: (event) => {
            event.accepted = true;
            dangerZoneDialog.close();
        }

        Label {
            Layout.alignment: Qt.AlignCenter
            text: qsTr("TERMINATE REMOTE PLAY SESSION")
            color: "#ef5350"
            font.bold: true
            font.pixelSize: 24
        }

        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 660
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 17
            text: qsTr("This will sever your active PS5 Remote Play session with Sony. Reconnecting will require a full ~30–50s PSN handshake. If you only want to step away, use Park Session instead.")
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            text: qsTr("Type DISCONNECT to unlock termination")
            font.bold: true
        }

        TextField {
            id: confirmField
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 420
            Layout.preferredHeight: 48
            font.pixelSize: 20
            horizontalAlignment: Text.AlignHCenter
            placeholderText: qsTr("Type DISCONNECT to unlock termination")
            selectByMouse: true
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            Keys.onEscapePressed: (event) => {
                event.accepted = true;
                dangerZoneDialog.close();
            }
        }

        CheckBox {
            id: sleepCheckbox
            Layout.alignment: Qt.AlignHCenter
            checked: false
            text: qsTr("Also put PS5 into Rest Mode (interrupts anyone else playing on TV!)")
        }

        RowLayout {
            Layout.alignment: Qt.AlignCenter
            Layout.topMargin: 8
            spacing: 16

            Button {
                id: keepAliveButton
                Layout.preferredWidth: 260
                Layout.preferredHeight: 56
                text: qsTr("Keep Session Alive (Cancel)")
                font.bold: true
                Material.background: Material.accent
                Material.roundedScale: Material.SmallScale
                onClicked: dangerZoneDialog.close()
                Keys.onEscapePressed: dangerZoneDialog.close()
            }

            Button {
                id: terminateNoSleepButton
                Layout.preferredWidth: 260
                Layout.preferredHeight: 56
                text: qsTr("Terminate Session (No Sleep)")
                enabled: confirmField.text === "DISCONNECT"
                Material.background: Material.Red
                Material.foreground: "white"
                Material.roundedScale: Material.SmallScale
                onClicked: dangerZoneDialog.terminateNow(false)
                Keys.onEscapePressed: dangerZoneDialog.close()
            }
        }

        Button {
            id: terminateSleepButton
            visible: sleepCheckbox.checked
            enabled: visible && confirmField.text === "DISCONNECT"
            Layout.alignment: Qt.AlignCenter
            Layout.preferredWidth: 260
            Layout.preferredHeight: 56
            text: qsTr("Terminate & Sleep PS5")
            Material.background: Material.Red
            Material.foreground: "white"
            Material.roundedScale: Material.SmallScale
            onClicked: dangerZoneDialog.terminateNow(true)
            Keys.onEscapePressed: dangerZoneDialog.close()
        }
    }
}

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

FocusScope {
    id: menuRoot
    property alias initialFocusItem: closeButton

    signal closeRequested()
    signal displaySettingsRequested()
    signal placeboSettingsRequested()
    signal splitRegionRequested()
    signal mainViewRequested()

    focus: true
    Keys.onMenuPressed: menuRoot.closeRequested()
    Keys.onEscapePressed: menuRoot.closeRequested()

    function audioPercent(value) {
        return Math.round((value / 128.0) * 100);
    }

        Rectangle {
            anchors.fill: parent
            color: "#e615191f"
            border.color: "#33ffffff"
            border.width: 1
            radius: 10
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10

            // Top Info Strip: dedicated stats row so controls can never overlap it.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                color: "#9910151b"
                border.color: "#26ffffff"
                border.width: 1
                radius: 6

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 12

                    Label {
                        text: qsTr("Stream Menu")
                        color: "white"
                        font.bold: true
                        font.pixelSize: 14
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        visible: Chiaki.session !== null
                        text: Chiaki.session ? qsTr("%1 Mbps").arg(Chiaki.session.measuredBitrate.toFixed(1)) : ""
                        color: Material.accent
                        font.bold: true
                        font.pixelSize: 14
                    }

                    Label {
                        visible: Chiaki.session !== null
                        Layout.maximumWidth: 360
                        elide: Text.ElideRight
                        color: "white"
                        font.pixelSize: 13
                        text: {
                            if (!Chiaki.session)
                                return "";
                            if (Chiaki.session.connected)
                                return qsTr("Connected to %1").arg(Chiaki.settings.streamerMode ? "hidden" : Chiaki.session.host);
                            return qsTr("Connecting to %1").arg(Chiaki.settings.streamerMode ? "hidden" : Chiaki.session.host);
                        }
                    }

                    Label {
                        visible: Chiaki.session !== null
                        color: "#ef9a9a"
                        font.bold: true
                        font.pixelSize: 13
                        text: Chiaki.session
                            ? qsTr("Packet loss: %1%").arg((((isFinite(Chiaki.session.averagePacketLoss)) ? Chiaki.session.averagePacketLoss : 0) * 100).toFixed(1))
                            : ""
                    }

                    Label {
                        visible: Chiaki.session !== null
                        color: Chiaki.window.droppedFrames > 0 ? "#ef9a9a" : "white"
                        opacity: Chiaki.window.droppedFrames > 0 ? 1.0 : 0.75
                        font.pixelSize: 13
                        text: qsTr("Dropped frames: %1").arg(Chiaki.window.droppedFrames)
                    }
                }
            }

            Flickable {
                id: menuFlickable
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: width
                contentHeight: menuContent.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: menuContent
                    width: menuFlickable.width
                    spacing: 10

                    // Row 1: Video, Upscaler, Stretch controls (wraps when narrow).
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: videoControlsFlow.childrenRect.height

                        Flow {
                            id: videoControlsFlow
                            width: parent.width
                            spacing: 10

                            ToolButton {
                                id: zoomButton
                                text: qsTr("Zoom")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom
                                onToggled: Chiaki.window.videoMode = Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom ? ChiakiWindow.VideoMode.Normal : ChiakiWindow.VideoMode.Zoom
                                KeyNavigation.right: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom ? zoomFactor : stretchButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            Rectangle {
                                visible: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom
                                color: "#8010151b"
                                border.color: "#26ffffff"
                                border.width: 1
                                radius: 6
                                width: zoomRow.implicitWidth + 14
                                height: 34

                                RowLayout {
                                    id: zoomRow
                                    anchors.centerIn: parent
                                    spacing: 6

                                    Label {
                                        text: qsTr("Level")
                                        color: "white"
                                        font.pixelSize: 12
                                    }

                                    Slider {
                                        id: zoomFactor
                                        Layout.preferredWidth: 120
                                        implicitHeight: 24
                                        orientation: Qt.Horizontal
                                        from: -1
                                        to: 4
                                        stepSize: 0.01
                                        value: Chiaki.window.ZoomFactor
                                        onMoved: {
                                            Chiaki.window.ZoomFactor = value;
                                            Chiaki.settings.sZoomFactor = value;
                                        }
                                        Keys.onEscapePressed: menuRoot.closeRequested()
                                    }

                                    Label {
                                        Layout.preferredWidth: 68
                                        color: Material.accent
                                        font.pixelSize: 12
                                        font.bold: true
                                        text: {
                                            if (zoomFactor.value === -1)
                                                return qsTr("Auto");
                                            if (zoomFactor.value >= 0)
                                                return (zoomFactor.value + 1).toFixed(2) + "×";
                                            return zoomFactor.value.toFixed(2) + "×";
                                        }
                                    }
                                }
                            }

                            ToolButton {
                                id: stretchButton
                                text: qsTr("Stretch")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Stretch
                                onToggled: Chiaki.window.videoMode = Chiaki.window.videoMode == ChiakiWindow.VideoMode.Stretch ? ChiakiWindow.VideoMode.Normal : ChiakiWindow.VideoMode.Stretch
                                KeyNavigation.left: zoomButton
                                KeyNavigation.right: defaultButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: defaultButton
                                text: qsTr("Default")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Default
                                onToggled: {
                                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.Default;
                                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.Default;
                                }
                                KeyNavigation.left: stretchButton
                                KeyNavigation.right: highQualityButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: highQualityButton
                                text: qsTr("High Quality")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.HighQuality
                                onToggled: {
                                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.HighQuality;
                                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.HighQuality;
                                }
                                KeyNavigation.left: defaultButton
                                KeyNavigation.right: highQualitySpatialButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: highQualitySpatialButton
                                text: qsTr("HQ + Spatial")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.HighQualitySpatial
                                onToggled: {
                                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.HighQualitySpatial;
                                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.HighQualitySpatial;
                                }
                                KeyNavigation.left: highQualityButton
                                KeyNavigation.right: highQualityAdvancedSpatialButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: highQualityAdvancedSpatialButton
                                text: qsTr("HQ + Adv Spatial")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.HighQualityAdvancedSpatial
                                onToggled: {
                                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.HighQualityAdvancedSpatial;
                                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.HighQualityAdvancedSpatial;
                                }
                                KeyNavigation.left: highQualitySpatialButton
                                KeyNavigation.right: customButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: customButton
                                text: qsTr("Custom")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom
                                onToggled: {
                                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.Custom;
                                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.Custom;
                                }
                                KeyNavigation.left: highQualityAdvancedSpatialButton
                                KeyNavigation.right: displaySettingsButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: displaySettingsButton
                                text: qsTr("Display")
                                padding: 8
                                font.pixelSize: 13
                                checkable: false
                                icon.source: "qrc:/icons/settings-20px.svg"
                                onClicked: menuRoot.displaySettingsRequested()
                                KeyNavigation.left: customButton
                                KeyNavigation.right: forceSupersample2xButton
                                Keys.onReturnPressed: clicked()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: forceSupersample2xButton
                                text: qsTr("2x Supersample")
                                padding: 8
                                font.pixelSize: 13
                                checkable: true
                                checked: Chiaki.settings.forceSupersample2x
                                onToggled: {
                                    Chiaki.settings.forceSupersample2x = checked;
                                    Chiaki.window.showToast(checked
                                        ? qsTr("Force 2x Supersample ON (GPU heavy)")
                                        : qsTr("Force 2x Supersample OFF"));
                                }
                                KeyNavigation.left: displaySettingsButton
                                KeyNavigation.right: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom ? placeboSettingsButton : splitRegionButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: placeboSettingsButton
                                text: qsTr("Placebo")
                                icon.source: "qrc:/icons/settings-20px.svg"
                                padding: 8
                                font.pixelSize: 13
                                checkable: false
                                visible: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom
                                onClicked: menuRoot.placeboSettingsRequested()
                                KeyNavigation.left: forceSupersample2xButton
                                KeyNavigation.right: splitRegionButton
                                Keys.onReturnPressed: clicked()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: splitRegionButton
                                text: qsTr("Split-Screen Region...")
                                padding: 8
                                font.pixelSize: 13
                                checkable: false
                                onClicked: menuRoot.splitRegionRequested()
                                KeyNavigation.left: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom ? placeboSettingsButton : forceSupersample2xButton
                                Keys.onReturnPressed: clicked()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            Rectangle {
                                id: splitStretchPanel
                                visible: Chiaki.window.splitCropEnabled
                                enabled: visible
                                color: "#8010151b"
                                border.color: "#26ffffff"
                                border.width: 1
                                radius: 6
                                width: splitStretchRow.implicitWidth + 14
                                height: 34

                                RowLayout {
                                    id: splitStretchRow
                                    anchors.centerIn: parent
                                    spacing: 6

                                    Label {
                                        text: qsTr("Vertical Stretch")
                                        color: "white"
                                        font.pixelSize: 12
                                        font.bold: true
                                    }

                                    Slider {
                                        id: splitVerticalStretchSlider
                                        Layout.preferredWidth: 130
                                        implicitHeight: 24
                                        from: 1.0
                                        to: 2.0
                                        stepSize: 0.05
                                        snapMode: Slider.SnapAlways
                                        value: Chiaki.window.splitVerticalStretch
                                        focusPolicy: Qt.NoFocus
                                        onMoved: {
                                            if (Chiaki.window.splitCropFill)
                                                Chiaki.window.splitCropFill = false;
                                            Chiaki.window.splitVerticalStretch = Math.round(value * 20) / 20;
                                        }
                                        Keys.onEscapePressed: menuRoot.closeRequested()
                                    }

                                    Label {
                                        Layout.preferredWidth: 106
                                        color: Material.accent
                                        font.pixelSize: 12
                                        font.bold: true
                                        text: {
                                            const stretch = Chiaki.window.splitVerticalStretch;
                                            const rect = Chiaki.window.splitCropRect;
                                            const fill = Chiaki.window.splitCropFill;
                                            if (fill)
                                                return qsTr("%1× (Fill)").arg(stretch.toFixed(2));
                                            const pct = Chiaki.window.splitVerticalStretchHeightPercent(
                                                rect.x, rect.y, rect.width, rect.height, fill, stretch);
                                            return qsTr("%1× (%2% h)").arg(stretch.toFixed(2)).arg(Math.round(pct));
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Compact Color row, scrollable horizontally on very narrow windows.
                    Flickable {
                        Layout.fillWidth: true
                        Layout.preferredHeight: colorControlsRow.implicitHeight
                        clip: true
                        contentWidth: Math.max(width, colorControlsRow.implicitWidth)
                        contentHeight: height
                        interactive: contentWidth > width
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

                        ColorControls {
                            id: colorControlsRow
                            x: 0
                            y: Math.max(0, (parent.height - height) / 2)
                            width: implicitWidth
                            height: implicitHeight
                            onEscapePressed: menuRoot.closeRequested()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: "#33ffffff"
                    }

                    // Row 2: Session, Audio, Mode toggles and right-aligned Danger Zone.
                    RowLayout {
                        id: sessionRow
                        Layout.fillWidth: true
                        spacing: 10

                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: sessionFlow.childrenRect.height

                            Flow {
                                id: sessionFlow
                                width: parent.width
                                spacing: 10

                                ToolButton {
                                    id: closeButton
                                    text: Chiaki.session ? qsTr("Park Session (Keep Alive)") : qsTr("Back")
                                    padding: 8
                                    font.pixelSize: 14
                                    font.bold: true
                                    down: activeFocus
                                    activeFocusOnTab: true
                                    Material.background: Chiaki.session ? Material.accent : undefined
                                    Material.roundedScale: Material.SmallScale
                                    onClicked: {
                                        if (Chiaki.session) {
                                            menuRoot.closeRequested();
                                            Chiaki.window.parkSession();
                                        } else
                                            menuRoot.mainViewRequested();
                                    }
                                    KeyNavigation.right: muteButton
                                    Keys.onReturnPressed: clicked()
                                    Keys.onEscapePressed: menuRoot.closeRequested()
                                }

                                Rectangle {
                                    id: micGroup
                                    color: "#8010151b"
                                    border.color: "#26ffffff"
                                    border.width: 1
                                    radius: 6
                                    width: micRow.implicitWidth + 14
                                    height: 36

                                    RowLayout {
                                        id: micRow
                                        anchors.centerIn: parent
                                        spacing: 6

                                        ToolButton {
                                            id: muteButton
                                            Layout.preferredWidth: 64
                                            text: qsTr("Mic")
                                            padding: 6
                                            font.pixelSize: 12
                                            checkable: true
                                            enabled: Chiaki.session && Chiaki.session.connected
                                            checked: Chiaki.session && !Chiaki.session.muted
                                            onToggled: Chiaki.session.muted = !Chiaki.session.muted
                                            KeyNavigation.left: closeButton
                                            KeyNavigation.right: micVolumeSlider
                                            Keys.onReturnPressed: toggled()
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }

                                        Slider {
                                            id: micVolumeSlider
                                            Layout.preferredWidth: 110
                                            implicitHeight: 24
                                            orientation: Qt.Horizontal
                                            from: 0
                                            to: 128
                                            stepSize: 1
                                            value: Chiaki.settings.micVolume
                                            onMoved: Chiaki.settings.micVolume = value
                                            KeyNavigation.left: muteButton
                                            KeyNavigation.right: gameMuteButton
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }

                                        Label {
                                            id: micVolumeLabel
                                            Layout.preferredWidth: 82
                                            horizontalAlignment: Text.AlignRight
                                            color: (Chiaki.session && Chiaki.session.muted) ? "#ef9a9a" : "white"
                                            font.pixelSize: 12
                                            font.bold: true
                                            text: qsTr("Mic: %1%").arg(menuRoot.audioPercent(Chiaki.settings.micVolume))
                                        }
                                    }
                                }

                                Rectangle {
                                    id: gameAudioGroup
                                    color: "#8010151b"
                                    border.color: "#26ffffff"
                                    border.width: 1
                                    radius: 6
                                    width: audioRow.implicitWidth + 14
                                    height: 36

                                    RowLayout {
                                        id: audioRow
                                        anchors.centerIn: parent
                                        spacing: 6

                                        ToolButton {
                                            id: gameMuteButton
                                            Layout.preferredWidth: 108
                                            text: qsTr("Game Audio")
                                            padding: 6
                                            font.pixelSize: 12
                                            checkable: true
                                            enabled: Chiaki.session && Chiaki.session.connected
                                            checked: Chiaki.session && !Chiaki.session.gameAudioMuted
                                            onToggled: {
                                                if (!Chiaki.session)
                                                    return;
                                                const muted = !Chiaki.session.gameAudioMuted;
                                                Chiaki.session.gameAudioMuted = muted;
                                                Chiaki.window.showToast(muted ? qsTr("Game audio muted") : qsTr("Game audio unmuted"));
                                            }
                                            KeyNavigation.left: micVolumeSlider
                                            KeyNavigation.right: volumeSlider
                                            Keys.onReturnPressed: toggled()
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }

                                        Slider {
                                            id: volumeSlider
                                            Layout.preferredWidth: 110
                                            implicitHeight: 24
                                            orientation: Qt.Horizontal
                                            from: 0
                                            to: 128
                                            stepSize: 1
                                            value: Chiaki.settings.audioVolume
                                            onMoved: Chiaki.settings.audioVolume = value
                                            KeyNavigation.left: gameMuteButton
                                            KeyNavigation.right: spectatorButton
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }

                                        Label {
                                            id: audioVolumeLabel
                                            Layout.preferredWidth: 86
                                            horizontalAlignment: Text.AlignRight
                                            color: (Chiaki.session && Chiaki.session.gameAudioMuted) ? "#ef9a9a" : "white"
                                            font.pixelSize: 12
                                            font.bold: true
                                            text: qsTr("Audio: %1%").arg(menuRoot.audioPercent(Chiaki.settings.audioVolume))
                                        }
                                    }
                                }

                                ToolButton {
                                    id: spectatorButton
                                    text: qsTr("Spectator")
                                    padding: 8
                                    font.pixelSize: 13
                                    checkable: true
                                    enabled: Chiaki.session && Chiaki.session.connected
                                    checked: Chiaki.session && Chiaki.session.spectatorMode
                                    onToggled: {
                                        if (!Chiaki.session)
                                            return;
                                        Chiaki.session.spectatorMode = checked;
                                        Chiaki.window.showToast(checked
                                            ? qsTr("Spectator mode: controller input paused")
                                            : qsTr("Spectator mode off"));
                                    }
                                    KeyNavigation.left: volumeSlider
                                    KeyNavigation.right: compactStatsButton
                                    Keys.onReturnPressed: toggled()
                                    Keys.onEscapePressed: menuRoot.closeRequested()
                                }

                                ToolButton {
                                    id: compactStatsButton
                                    text: qsTr("Corner Stats")
                                    padding: 8
                                    font.pixelSize: 13
                                    checkable: true
                                    checked: Chiaki.settings.compactStatsEnabled
                                    onToggled: {
                                        Chiaki.settings.compactStatsEnabled = checked;
                                        Chiaki.window.showToast(checked ? qsTr("Corner stats on") : qsTr("Corner stats off"));
                                    }
                                    KeyNavigation.left: spectatorButton
                                    KeyNavigation.right: dangerZoneButton
                                    Keys.onReturnPressed: toggled()
                                    Keys.onEscapePressed: menuRoot.closeRequested()
                                }
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 30
                            Layout.alignment: Qt.AlignVCenter
                            color: "#55ffffff"
                        }

                        ToolButton {
                            id: dangerZoneButton
                            Layout.alignment: Qt.AlignVCenter
                            text: qsTr("Advanced / Danger Zone: Terminate...")
                            padding: 8
                            font.pixelSize: 13
                            flat: true
                            opacity: 0.65
                            enabled: Chiaki.session !== null && Chiaki.session.connected && Chiaki.window.hasLiveActiveSession()
                            onClicked: {
                                menuRoot.closeRequested();
                                Chiaki.window.openDangerZoneDialog();
                            }
                            KeyNavigation.left: compactStatsButton
                            Keys.onReturnPressed: clicked()
                            Keys.onEscapePressed: menuRoot.closeRequested()
                        }
                    }
                }
            }
        }
}

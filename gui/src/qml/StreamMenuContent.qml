import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

FocusScope {
    id: menuRoot
    property alias initialFocusItem: closeButton

    signal closeRequested()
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
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 16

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

                    // Row 1: Video controls and actions (wraps cleanly when narrow).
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
                                KeyNavigation.right: splitRegionButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }

                            ToolButton {
                                id: splitRegionButton
                                text: qsTr("Split-Screen Region...")
                                padding: 8
                                font.pixelSize: 13
                                checkable: false
                                onClicked: menuRoot.splitRegionRequested()
                                KeyNavigation.left: stretchButton
                                KeyNavigation.right: Chiaki.window.splitCropEnabled ? splitVerticalStretchSlider : dangerZoneButton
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
                                        KeyNavigation.left: splitRegionButton
                                        KeyNavigation.right: dangerZoneButton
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

                            Item {
                                visible: Chiaki.session !== null
                                width: 1
                                height: 34

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 1
                                    height: 28
                                    color: "#44ffffff"
                                }
                            }

                            ToolButton {
                                id: dangerZoneButton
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
                                KeyNavigation.left: Chiaki.window.splitCropEnabled ? splitVerticalStretchSlider : splitRegionButton
                                KeyNavigation.right: closeButton
                                Keys.onReturnPressed: clicked()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }
                        }
                    }

                    // Collapsible Image Tune panel: 1-click presets + 4 enhance sliders.
                    Rectangle {
                        id: imageTunePanel
                        visible: colorControlsRow.imageTuneExpanded
                        Layout.fillWidth: true
                        Layout.preferredHeight: visible ? implicitHeight : 0
                        implicitHeight: imageTuneColumn.implicitHeight + 16
                        color: "#b010151b"
                        border.color: "#26ffffff"
                        border.width: 1
                        radius: 8

                        readonly property var presets: [
                            { name: qsTr("Enhance Off"), toast: qsTr("Image Enhance off"), v: 0.00, s: 0.00, c: 0.00, h: 0.00 },
                            { name: qsTr("Competitive FPS"), toast: qsTr("Preset: Competitive FPS"), v: 0.35, s: 0.35, c: 0.45, h: 0.20 },
                            { name: qsTr("Vibrant Pop"), toast: qsTr("Preset: Vibrant Pop"), v: 0.55, s: 0.15, c: 0.25, h: 0.35 },
                            { name: qsTr("Dark Maps"), toast: qsTr("Preset: Dark Maps"), v: 0.25, s: 0.65, c: 0.45, h: 0.20 }
                        ]

                        readonly property int activePreset: {
                            const v = Chiaki.settings.enhanceVibrance;
                            const s = Chiaki.settings.enhanceShadowBoost;
                            const c = Chiaki.settings.enhanceClarity;
                            const h = Chiaki.settings.enhanceHighlightRolloff;
                            for (let i = 0; i < presets.length; ++i) {
                                const p = presets[i];
                                if (Math.abs(v - p.v) < 0.005 &&
                                    Math.abs(s - p.s) < 0.005 &&
                                    Math.abs(c - p.c) < 0.005 &&
                                    Math.abs(h - p.h) < 0.005)
                                    return i;
                            }
                            return -1;
                        }

                        function applyPreset(preset) {
                            Chiaki.settings.enhanceVibrance = preset.v;
                            Chiaki.settings.enhanceShadowBoost = preset.s;
                            Chiaki.settings.enhanceClarity = preset.c;
                            Chiaki.settings.enhanceHighlightRolloff = preset.h;
                            Chiaki.window.showToast(preset.toast);
                        }

                        ColumnLayout {
                            id: imageTuneColumn
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Label {
                                    text: qsTr("Image Tune")
                                    color: "white"
                                    font.bold: true
                                    font.pixelSize: 12
                                }

                                Label {
                                    text: imageTunePanel.activePreset >= 0
                                        ? qsTr("Preset: %1").arg(imageTunePanel.presets[imageTunePanel.activePreset].name)
                                        : qsTr("Preset: Custom")
                                    color: Material.accent
                                    font.bold: true
                                    font.pixelSize: 11
                                }

                                Item { Layout.fillWidth: true }
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.preferredHeight: presetFlow.childrenRect.height

                                Flow {
                                    id: presetFlow
                                    width: parent.width
                                    spacing: 6

                                    Repeater {
                                        model: imageTunePanel.presets
                                        delegate: Button {
                                            text: modelData.name
                                            implicitHeight: 25
                                            topPadding: 2
                                            bottomPadding: 2
                                            leftPadding: 9
                                            rightPadding: 9
                                            font.pixelSize: 11
                                            font.bold: imageTunePanel.activePreset === index
                                            Material.background: imageTunePanel.activePreset === index
                                                ? Material.accent
                                                : "#3310151b"
                                            Material.elevation: 0
                                            onClicked: imageTunePanel.applyPreset(modelData)
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }
                                    }
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.preferredHeight: tuneSliderFlow.childrenRect.height

                                Flow {
                                    id: tuneSliderFlow
                                    width: parent.width
                                    spacing: 12

                                    Row {
                                        width: implicitWidth
                                        height: implicitHeight
                                        spacing: 4

                                        Label {
                                            text: qsTr("Vibrance")
                                            color: "white"
                                            opacity: 0.85
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        Slider {
                                            id: vibranceSlider
                                            width: 108
                                            implicitHeight: 24
                                            from: 0.0
                                            to: 1.0
                                            stepSize: 0.05
                                            value: Chiaki.settings.enhanceVibrance
                                            onMoved: Chiaki.settings.enhanceVibrance = value
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }
                                        Label {
                                            width: 30
                                            text: vibranceSlider.value.toFixed(2)
                                            color: Material.accent
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }

                                    Row {
                                        width: implicitWidth
                                        height: implicitHeight
                                        spacing: 4

                                        Label {
                                            text: qsTr("Shadow Boost")
                                            color: "white"
                                            opacity: 0.85
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        Slider {
                                            id: shadowBoostSlider
                                            width: 108
                                            implicitHeight: 24
                                            from: 0.0
                                            to: 1.0
                                            stepSize: 0.05
                                            value: Chiaki.settings.enhanceShadowBoost
                                            onMoved: Chiaki.settings.enhanceShadowBoost = value
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }
                                        Label {
                                            width: 30
                                            text: shadowBoostSlider.value.toFixed(2)
                                            color: Material.accent
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }

                                    Row {
                                        width: implicitWidth
                                        height: implicitHeight
                                        spacing: 4

                                        Label {
                                            text: qsTr("Clarity")
                                            color: "white"
                                            opacity: 0.85
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        Slider {
                                            id: claritySlider
                                            width: 108
                                            implicitHeight: 24
                                            from: 0.0
                                            to: 1.0
                                            stepSize: 0.05
                                            value: Chiaki.settings.enhanceClarity
                                            onMoved: Chiaki.settings.enhanceClarity = value
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }
                                        Label {
                                            width: 30
                                            text: claritySlider.value.toFixed(2)
                                            color: Material.accent
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }

                                    Row {
                                        width: implicitWidth
                                        height: implicitHeight
                                        spacing: 4

                                        Label {
                                            text: qsTr("Highlight Save")
                                            color: "white"
                                            opacity: 0.85
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        Slider {
                                            id: highlightRolloffSlider
                                            width: 108
                                            implicitHeight: 24
                                            from: 0.0
                                            to: 1.0
                                            stepSize: 0.05
                                            value: Chiaki.settings.enhanceHighlightRolloff
                                            onMoved: Chiaki.settings.enhanceHighlightRolloff = value
                                            Keys.onEscapePressed: menuRoot.closeRequested()
                                        }
                                        Label {
                                            width: 30
                                            text: highlightRolloffSlider.value.toFixed(2)
                                            color: Material.accent
                                            font.pixelSize: 11
                                            height: 24
                                            verticalAlignment: Text.AlignVCenter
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

                    // Row 3: Main session controls (wraps cleanly when narrow).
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
                                KeyNavigation.left: dangerZoneButton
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
                                KeyNavigation.right: closeButton
                                Keys.onReturnPressed: toggled()
                                Keys.onEscapePressed: menuRoot.closeRequested()
                            }
                        }
                    }
                }
            }
        }
}

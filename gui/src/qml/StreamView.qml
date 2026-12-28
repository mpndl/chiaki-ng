import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Window

import org.streetpea.chiaking

import "controls" as C

Item {
    id: view

    readonly property var hostWindow: view.Window.window
    property bool sessionError: false
    property bool sessionLoading: true
    property list<Item> restoreFocusItems
    readonly property bool useSeparateMenuWindow: Chiaki.window.runtimeRendererBackend === 1
    readonly property int streamMenuHeight: 200
    readonly property bool streamStatsVisible: Chiaki.settings.showStreamStats && Chiaki.session && !(menuController.open || menuController.closing) && !Chiaki.window.splitPickerOpen && !sessionLoading && !sessionError && !(Chiaki.settings.audioVideoDisabled & 0x02)
    readonly property bool compactStatsVisible: Chiaki.settings.compactStatsEnabled && Chiaki.session && !(menuController.open || menuController.closing) && !Chiaki.window.splitPickerOpen && !sessionLoading && !sessionError && !(Chiaki.settings.audioVideoDisabled & 0x02)
    property int compactStatsTick: 0
    property int separateMenuX: 0
    property int separateMenuY: 0
    property int separateMenuWidth: 0
    property int separateStatsX: 0
    property int separateStatsY: 0
    property int separateStatsWidth: 0
    property int separateStatsHeight: 0
    property int separateDialogX: 0
    property int separateDialogY: 0
    property bool sessionStopDialogActive: false
    property bool sessionPinDialogActive: false
    property bool cantDisplayInputGrabbed: false

    // Native split-screen region picker working state (applied to
    // Chiaki.window only when Apply / Done is triggered).
    property bool splitPickerGrabbed: false
    property bool pickerDragging: false
    property real pickerX: 0.25
    property real pickerY: 0.50
    property real pickerWidth: 0.50
    property real pickerHeight: 0.50
    property real pickerDragStartX: 0
    property real pickerDragStartY: 0
    property bool pickerFill: false
    property real pickerVerticalStretch: 1.0
    property int splitPickerPresetIndex: -1
    property string splitPresetEditMode: ""
    readonly property var splitPickerPresets: [
        { label: qsTr("Top Half"), x: 0.0, y: 0.0, width: 1.0, height: 0.5 },
        { label: qsTr("Bottom Half"), x: 0.0, y: 0.5, width: 1.0, height: 0.5 },
        { label: qsTr("Top 16:9 Center"), x: 0.25, y: 0.0, width: 0.5, height: 0.5 },
        { label: qsTr("Bottom 16:9 Center"), x: 0.25, y: 0.5, width: 0.5, height: 0.5 },
        { label: qsTr("Left Half"), x: 0.0, y: 0.0, width: 0.5, height: 1.0 },
        { label: qsTr("Right Half"), x: 0.5, y: 0.0, width: 0.5, height: 1.0 },
        { label: qsTr("Top-Left"), x: 0.0, y: 0.0, width: 0.5, height: 0.5 },
        { label: qsTr("Top-Right"), x: 0.5, y: 0.0, width: 0.5, height: 0.5 },
        { label: qsTr("Bottom-Left"), x: 0.0, y: 0.5, width: 0.5, height: 0.5 },
        { label: qsTr("Bottom-Right"), x: 0.5, y: 0.5, width: 0.5, height: 0.5 }
    ]

    function splitClampUnit(value) {
        return Math.max(0.0, Math.min(1.0, value));
    }

    function normalizeSplitRect(x0, y0, x1, y1) {
        const minSize = 0.05;
        let ax = Math.min(x0, x1);
        let ay = Math.min(y0, y1);
        let bx = Math.max(x0, x1);
        let by = Math.max(y0, y1);
        ax = Math.max(0.0, Math.min(1.0 - minSize, ax));
        ay = Math.max(0.0, Math.min(1.0 - minSize, ay));
        bx = Math.max(0.0, Math.min(1.0, bx));
        by = Math.max(0.0, Math.min(1.0, by));
        if (bx - ax < minSize) {
            bx = Math.min(1.0, ax + minSize);
            ax = bx - minSize;
        }
        if (by - ay < minSize) {
            by = Math.min(1.0, ay + minSize);
            ay = by - minSize;
        }
        return { x: ax, y: ay, width: bx - ax, height: by - ay };
    }

    function setPickerRect(x, y, width, height) {
        const r = normalizeSplitRect(x, y, x + width, y + height);
        pickerX = r.x;
        pickerY = r.y;
        pickerWidth = r.width;
        pickerHeight = r.height;
    }

    function applyPickerPreset(x, y, width, height) {
        const r = normalizeSplitRect(x, y, x + width, y + height);
        pickerX = r.x;
        pickerY = r.y;
        pickerWidth = r.width;
        pickerHeight = r.height;
        pickerDragging = false;
    }

    function beginPickerDrag(nx, ny) {
        pickerDragging = true;
        pickerDragStartX = splitClampUnit(nx);
        pickerDragStartY = splitClampUnit(ny);
        const r = normalizeSplitRect(pickerDragStartX, pickerDragStartY,
                                     pickerDragStartX, pickerDragStartY);
        pickerX = r.x;
        pickerY = r.y;
        pickerWidth = r.width;
        pickerHeight = r.height;
    }

    function updatePickerDrag(nx, ny) {
        if (!pickerDragging)
            return;
        const r = normalizeSplitRect(pickerDragStartX, pickerDragStartY,
                                     splitClampUnit(nx), splitClampUnit(ny));
        pickerX = r.x;
        pickerY = r.y;
        pickerWidth = r.width;
        pickerHeight = r.height;
    }

    function endPickerDrag() {
        pickerDragging = false;
    }

    function splitCropReadout(x, y, width, height) {
        const pxW = Math.round(width * 1920);
        const pxH = Math.round(height * 1080);
        function gcd(a, b) {
            a = Math.abs(a);
            b = Math.abs(b);
            while (b !== 0) {
                const t = a % b;
                a = b;
                b = t;
            }
            return a || 1;
        }
        const g = gcd(pxW, pxH);
        const aw = Math.round(pxW / g);
        const ah = Math.round(pxH / g);
        const aspect = (aw <= 64 && ah <= 64)
            ? aw + ":" + ah
            : (pxW / pxH).toFixed(2) + ":1";
        return pxW + "x" + pxH + " (" + aspect + ")";
    }

    function splitPickerTargetMetrics(x, y, width, height, fill, stretch) {
        const targetW = Math.max(1, view.width || 1920);
        const targetH = Math.max(1, view.height || 1080);
        const cropAspect = (Math.max(0.0001, width) * 1920.0) / (Math.max(0.0001, height) * 1080.0);
        const targetAspect = targetW / targetH;
        let fitW;
        let fitH;
        if (cropAspect > targetAspect) {
            fitW = targetW;
            fitH = targetW / cropAspect;
        } else {
            fitH = targetH;
            fitW = targetH * cropAspect;
        }
        const stretchValue = Math.max(1.0, Math.min(2.0, stretch));
        let outW;
        let outH;
        if (fill) {
            outW = targetW;
            outH = targetH;
        } else {
            outW = fitW;
            outH = Math.min(targetH, fitH * stretchValue);
        }
        return {
            w: Math.round(outW),
            h: Math.round(outH),
            targetW: Math.round(targetW),
            targetH: Math.round(targetH),
            percent: targetH > 0 ? (outH / targetH) * 100.0 : 100.0,
            effective: fitH > 0 ? outH / fitH : 1.0
        };
    }

    function splitPickerTargetReadout(x, y, width, height, fill, stretch) {
        const m = splitPickerTargetMetrics(x, y, width, height, fill, stretch);
        if (fill)
            return qsTr("Target: %1×%2 (100% height, Fill)").arg(m.w).arg(m.h);
        return qsTr("Target: %1×%2 (%3% height, %4×)")
            .arg(m.w)
            .arg(m.h)
            .arg(Math.round(m.percent))
            .arg(m.effective.toFixed(2));
    }

    function findMatchingSplitPreset(x, y, width, height, fill, stretch) {
        const presets = Chiaki.window.splitCropPresets;
        for (let i = 0; i < presets.length; ++i) {
            const p = presets[i];
            const presetStretch = p.verticalStretch === undefined ? 1.0 : p.verticalStretch;
            if (p.fill === fill &&
                Math.abs(p.x - x) < 0.0005 && Math.abs(p.y - y) < 0.0005 &&
                Math.abs(p.w - width) < 0.0005 && Math.abs(p.h - height) < 0.0005 &&
                Math.abs(presetStretch - stretch) < 0.001)
                return i;
        }
        return -1;
    }

    function selectSplitPreset(index) {
        const presets = Chiaki.window.splitCropPresets;
        if (index < 0 || index >= presets.length)
            return;
        const p = presets[index];
        splitPickerPresetIndex = index;
        applyPickerPreset(p.x, p.y, p.w, p.h);
        pickerFill = p.fill;
        pickerVerticalStretch = p.verticalStretch === undefined ? 1.0 : p.verticalStretch;
        splitPresetEditMode = "";
        splitPresetNameField.text = p.name;
        Chiaki.window.applySplitCropPreset(index);
    }

    function saveNewSplitPreset() {
        const name = splitPresetNameField.text.trim();
        if (!name) {
            Chiaki.window.showToast(qsTr("Enter a preset name"));
            splitPresetNameField.forceActiveFocus(Qt.TabFocusReason);
            return;
        }
        const index = Chiaki.window.saveSplitCropPreset(name,
                                                       pickerX, pickerY,
                                                       pickerWidth, pickerHeight,
                                                       pickerFill,
                                                       pickerVerticalStretch);
        if (index >= 0) {
            splitPickerPresetIndex = index;
            splitPresetNameField.text = name;
            splitPresetEditMode = "";
            splitPickerOverlay.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    function updateSelectedSplitPreset() {
        if (splitPickerPresetIndex < 0)
            return;
        Chiaki.window.updateSplitCropPreset(splitPickerPresetIndex,
                                            pickerX, pickerY,
                                            pickerWidth, pickerHeight,
                                            pickerFill,
                                            pickerVerticalStretch);
    }

    function renameSelectedSplitPreset() {
        if (splitPickerPresetIndex < 0)
            return;
        const name = splitPresetNameField.text.trim();
        if (!name) {
            Chiaki.window.showToast(qsTr("Enter a preset name"));
            splitPresetNameField.forceActiveFocus(Qt.TabFocusReason);
            return;
        }
        if (Chiaki.window.renameSplitCropPreset(splitPickerPresetIndex, name)) {
            splitPresetEditMode = "";
            splitPickerOverlay.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    function deleteSelectedSplitPreset() {
        if (splitPickerPresetIndex < 0)
            return;
        const index = splitPickerPresetIndex;
        if (Chiaki.window.deleteSplitCropPreset(index)) {
            splitPickerPresetIndex = -1;
            splitPresetNameField.text = "";
            splitPresetEditMode = "";
        }
    }

    function beginSaveNewSplitPreset() {
        splitPresetEditMode = "save_new";
        splitPresetNameField.text = "";
        splitPresetNameField.forceActiveFocus(Qt.TabFocusReason);
    }

    function beginRenameSplitPreset() {
        if (splitPickerPresetIndex < 0)
            return;
        const presets = Chiaki.window.splitCropPresets;
        if (splitPickerPresetIndex >= presets.length)
            return;
        splitPresetEditMode = "rename";
        splitPresetNameField.text = presets[splitPickerPresetIndex].name;
        splitPresetNameField.forceActiveFocus(Qt.TabFocusReason);
    }

    function commitSplitPresetEdit() {
        if (splitPresetEditMode === "save_new")
            saveNewSplitPreset();
        else if (splitPresetEditMode === "rename")
            renameSelectedSplitPreset();
    }

    function cancelSplitPresetEdit() {
        splitPresetEditMode = "";
        const presets = Chiaki.window.splitCropPresets;
        if (splitPickerPresetIndex >= 0 && splitPickerPresetIndex < presets.length)
            splitPresetNameField.text = presets[splitPickerPresetIndex].name;
        else
            splitPresetNameField.text = "";
        splitPickerOverlay.forceActiveFocus(Qt.TabFocusReason);
    }

    function restoreStarterPresets() {
        splitPresetEditMode = "";
        Chiaki.window.restoreStarterSplitCropPresets();
    }

    function dismissCantDisplay() {
        if (Chiaki.session)
            Chiaki.sessionClearCantDisplay();
        if (cantDisplayInputGrabbed) {
            cantDisplayInputGrabbed = false;
            view.releaseInput();
        }
        Chiaki.window.showToast(qsTr("Remote Play warning dismissed"));
    }

    function openSplitPicker() {
        Chiaki.window.splitPickerOpen = true;
    }

    function closeSplitPicker(apply) {
        if (!Chiaki.window.splitPickerOpen)
            return;
        if (apply) {
            const r = normalizeSplitRect(pickerX, pickerY,
                                         pickerX + pickerWidth, pickerY + pickerHeight);
            Chiaki.window.applySplitCropRegion(r.x, r.y, r.width, r.height,
                                               pickerFill, pickerVerticalStretch);
        }
        Chiaki.window.splitPickerOpen = false;
    }

    function disableSplitCropAndClosePicker() {
        Chiaki.window.splitCropEnabled = false;
        Chiaki.window.splitPickerOpen = false;
    }

    function handleSplitPickerOpenChanged() {
        if (Chiaki.window.splitPickerOpen) {
            const r = Chiaki.window.splitCropRect;
            const nr = normalizeSplitRect(r.x, r.y, r.x + r.width, r.y + r.height);
            pickerX = nr.x;
            pickerY = nr.y;
            pickerWidth = nr.width;
            pickerHeight = nr.height;
            pickerFill = Chiaki.window.splitCropFill;
            pickerVerticalStretch = Chiaki.window.splitVerticalStretch;
            pickerDragging = false;
            splitPresetEditMode = "";
            splitPickerPresetIndex = findMatchingSplitPreset(nr.x, nr.y,
                                                            nr.width, nr.height,
                                                            pickerFill,
                                                            pickerVerticalStretch);
            splitPresetNameField.text = splitPickerPresetIndex >= 0
                ? Chiaki.window.splitCropPresets[splitPickerPresetIndex].name : "";
            if (menuController.open || menuController.closing)
                menuController.close();
            if (!splitPickerGrabbed) {
                splitPickerGrabbed = true;
                view.grabInput(splitPickerOverlay);
            }
        } else if (splitPickerGrabbed) {
            splitPickerGrabbed = false;
            pickerDragging = false;
            splitPickerPresetEditMode = "";
            splitPickerPresetIndex = -1;
            view.releaseInput();
        }
        view.updateOverlayInteractionActive();
        Chiaki.window.requestOverlayUpdate();
    }

    function grabInput(item) {
        Chiaki.window.grabInput();
        restoreFocusItems.push(hostWindow ? hostWindow.activeFocusItem : null);
        if (item)
            item.forceActiveFocus(Qt.TabFocusReason);
    }

    function releaseInput() {
        Chiaki.window.releaseInput();
        let item = restoreFocusItems.pop();
        if (item && item.visible)
            item.forceActiveFocus(Qt.TabFocusReason);
    }

    function updateSeparateMenuGeometry() {
        if (!hostWindow)
            return;
        const topLeft = view.mapToGlobal(0, 0);
        if (useSeparateMenuWindow) {
            separateMenuX = Math.round(topLeft.x);
            separateMenuY = Math.round(topLeft.y + view.height - streamMenuHeight);
            separateMenuWidth = Math.round(view.width);
            separateStatsX = Math.round(topLeft.x);
            separateStatsY = Math.round(topLeft.y);
            separateStatsWidth = Math.round(view.width);
            separateStatsHeight = Math.round(view.height);
        }
    }

    function updateSeparateDialogGeometry(width, height) {
        if (!useSeparateMenuWindow || !hostWindow)
            return;
        separateDialogX = Math.round(hostWindow.x + (hostWindow.width - width) / 2);
        separateDialogY = Math.round(hostWindow.y + (hostWindow.height - height) / 2);
    }

    function updateOverlayInteractionActive() {
        Chiaki.window.setOverlayInteractionActive(
            menuController.open ||
            menuController.closing ||
            Chiaki.window.splitPickerOpen ||
            sessionStopDialogActive ||
            separateSessionStopWindow.visible ||
            sessionPinDialogActive ||
            separateSessionPinWindow.visible
        );
    }

    StackView.onActivating: {
        Chiaki.window.keepVideo = true;
        sessionError = false;
        errorTitleLabel.text = "";
        errorTextLabel.text = "";
        sessionLoading = !(Chiaki.window.loadingTransitionComplete || (Chiaki.settings.audioVideoDisabled & 0x02));
    }
    StackView.onDeactivated: {
        if (Chiaki.window.splitPickerOpen)
            Chiaki.window.splitPickerOpen = false;
        Chiaki.window.keepVideo = false;
    }

    Component.onCompleted: {
        updateSeparateMenuGeometry();
        updateOverlayInteractionActive();
        Chiaki.window.setStatsOverlayActive(streamStatsVisible);
    }
    onStreamStatsVisibleChanged: {
        if (Chiaki.window)
            Chiaki.window.setStatsOverlayActive(streamStatsVisible);
    }
    onWidthChanged: updateSeparateMenuGeometry()
    onHeightChanged: updateSeparateMenuGeometry()
    onUseSeparateMenuWindowChanged: updateSeparateMenuGeometry()

    Connections {
        target: view.hostWindow
        function onXChanged() { view.updateSeparateMenuGeometry() }
        function onYChanged() { view.updateSeparateMenuGeometry() }
        function onWidthChanged() { view.updateSeparateMenuGeometry() }
        function onHeightChanged() { view.updateSeparateMenuGeometry() }
        function onVisibilityChanged() { view.updateSeparateMenuGeometry() }
    }

    QtObject {
        id: menuController
        property bool closing: false
        property bool open: false

        property real lastToggleTime: 0
        function toggle() {
            var now = Date.now();
            if (now - lastToggleTime < 200)
                return;
            lastToggleTime = now;
            if (open)
                close();
            else {
                if (useSeparateMenuWindow) {
                    view.updateSeparateMenuGeometry();
                    view.grabInput(null);
                }
                open = true;
            }
            view.updateOverlayInteractionActive();
        }

        function close() {
            if (!open || closing)
                return;
            closing = true;
            open = false;
            view.releaseInput();
            view.updateOverlayInteractionActive();
        }
    }

    Rectangle {
        id: loadingView
        anchors.fill: parent
        color: "black"
        opacity: sessionError || sessionLoading || (Chiaki.settings.audioVideoDisabled & 0x02) ? 1.0 : 0.0
        visible: opacity

        Behavior on opacity { NumberAnimation { duration: 250 } }

        Item {
            anchors {
                top: parent.verticalCenter
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }

            BusyIndicator {
                id: spinner
                anchors.centerIn: parent
                width: 70
                height: width
                visible: sessionLoading
                running: sessionLoading
            }

            Label {
                anchors {
                    top: spinner.bottom
                    horizontalCenter: spinner.horizontalCenter
                    topMargin: 30
                }
                text: {
                    if(Chiaki.settings.dpadTouchEnabled)
                    {
                        if(Chiaki.settings.audioVideoDisabled == 0x01)
                            qsTr("Audio Disabled in settings\n") + qsTr("Press %1 to open stream menu").arg(Chiaki.controllers.length ? Chiaki.settings.stringForStreamMenuShortcut() : "Ctrl+O") + "\n" + qsTr("Press %1 to toggle between regular dpad and dpad touch").arg(Chiaki.settings.stringForDpadShortcut())
                        else
                            qsTr("Press %1 to open stream menu").arg(Chiaki.controllers.length ? Chiaki.settings.stringForStreamMenuShortcut() : "Ctrl+O") + "\n" + qsTr("Press %1 to toggle between regular dpad and dpad touch").arg(Chiaki.settings.stringForDpadShortcut())
                    }
                    else
                    {
                        if(Chiaki.settings.audioVideoDisabled == 0x01)
                            qsTr("Audio Disabled in settings\n") + qsTr("Press %1 to open stream menu").arg(Chiaki.controllers.length ? Chiaki.settings.stringForStreamMenuShortcut() : "Ctrl+O")
                        else
                            qsTr("Press %1 to open stream menu").arg(Chiaki.controllers.length ? Chiaki.settings.stringForStreamMenuShortcut() : "Ctrl+O")
                    }
                }
                visible: sessionLoading
            }

            Label {
                id: audioVideoDisabledTitleLabel
                anchors {
                    bottom: spinner.top
                    horizontalCenter: spinner.horizontalCenter
                }
                text: (Chiaki.settings.audioVideoDisabled & 0x01) ? qsTr("Audio and Video Disabled") : qsTr("Video Disabled")
                font.pixelSize: 24
                visible: !sessionLoading && !sessionError && (Chiaki.settings.audioVideoDisabled & 0x02)
            }

            Label {
                id: audioVideoDisabledTextLabel
                anchors {
                    top: audioVideoDisabledTitleLabel.bottom
                    horizontalCenter: audioVideoDisabledTitleLabel.horizontalCenter
                    topMargin: 10
                }
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 20
                text: (Chiaki.settings.audioVideoDisabled & 0x01) ? qsTr("You have disabled audio and video in your settings.\nTo re-enable change Audio/Video to Audio and Video Enabled in the General tab of the settings.") : qsTr("You have disabled video in your settings.\nTo re-enable change Audio/Video to Audio and Video Enabled in the General tab of the settings.")
                visible: !sessionLoading && !sessionError && (Chiaki.settings.audioVideoDisabled & 0x02)
            }

            Label {
                id: errorTitleLabel
                anchors {
                    bottom: spinner.top
                    horizontalCenter: spinner.horizontalCenter
                }
                font.pixelSize: 24
                visible: text
                onVisibleChanged: if (visible) view.grabInput(errorTitleLabel)
                Keys.onReturnPressed: root.showMainView()
                Keys.onEscapePressed: root.showMainView()
            }

            Label {
                id: errorTextLabel
                anchors {
                    top: errorTitleLabel.bottom
                    horizontalCenter: errorTitleLabel.horizontalCenter
                    topMargin: 10
                }
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 20
                visible: text
            }
        }
    }

    ColumnLayout {
        id: cantDisplayMessage
        anchors.centerIn: parent
        opacity: Chiaki.window.hasVideo && Chiaki.session && Chiaki.session.cantDisplay ? 1.0 : 0.0
        visible: opacity
        spacing: 30

        Behavior on opacity { NumberAnimation { duration: 250 } }

        onVisibleChanged: {
            if (visible) {
                menuController.close();
                if (!view.cantDisplayInputGrabbed) {
                    view.cantDisplayInputGrabbed = true;
                    view.grabInput(goToHomeButton);
                }
            } else if (view.cantDisplayInputGrabbed) {
                view.cantDisplayInputGrabbed = false;
                view.releaseInput();
            }
        }

        Label {
            Layout.alignment: Qt.AlignCenter
            text: qsTr("The screen contains content that can't be displayed using Remote Play.")
        }

        RowLayout {
            Layout.alignment: Qt.AlignCenter
            spacing: 20

            Button {
                id: goToHomeButton
                Layout.preferredHeight: 60
                text: qsTr("Go to Home Screen")
                Material.background: activeFocus ? Material.accent : undefined
                Material.roundedScale: Material.SmallScale
                onClicked: Chiaki.sessionGoHome()
                Keys.onReturnPressed: clicked()
                Keys.onEscapePressed: view.dismissCantDisplay()
                KeyNavigation.right: dismissCantDisplayButton
            }

            Button {
                id: dismissCantDisplayButton
                Layout.preferredHeight: 60
                text: qsTr("Dismiss")
                Material.background: activeFocus ? Material.accent : undefined
                Material.roundedScale: Material.SmallScale
                onClicked: view.dismissCantDisplay()
                Keys.onReturnPressed: clicked()
                Keys.onEscapePressed: view.dismissCantDisplay()
                KeyNavigation.left: goToHomeButton
            }
        }
    }

    RoundButton {
        anchors {
            right: parent.right
            top: parent.top
            margins: 40
        }
        icon.source: "qrc:/icons/discover-off-24px.svg"
        icon.width: 50
        icon.height: 50
        padding: 20
        checked: true
        opacity: networkIndicatorTimer.running ? 0.7 : 0.0
        visible: opacity
        Material.background: Material.accent

        Behavior on opacity { NumberAnimation { duration: 400 } }

        Timer {
            id: networkIndicatorTimer
            running: Chiaki.session?.averagePacketLoss > (Chiaki.settings.wifiDroppedNotif * 0.01)
            interval: 400
        }
    }

    Rectangle {
        id: spectatorBadge
        anchors {
            left: parent.left
            top: parent.top
            leftMargin: 24
            topMargin: 24
        }
        z: 40
        visible: Chiaki.session && Chiaki.session.spectatorMode && !sessionLoading && !sessionError
        width: spectatorLabel.implicitWidth + 24
        height: spectatorLabel.implicitHeight + 12
        radius: height / 2
        color: "#cc11151b"
        border.color: Material.accent
        border.width: 1

        Label {
            id: spectatorLabel
            anchors.centerIn: parent
            text: qsTr("SPECTATOR")
            color: Material.accent
            font.bold: true
            font.pixelSize: 14
            font.letterSpacing: 1.5
        }
    }

    Rectangle {
        id: compactStatsPill
        anchors {
            right: parent.right
            top: parent.top
            rightMargin: 24
            topMargin: 24
        }
        z: 39
        enabled: false
        visible: view.compactStatsVisible
        width: compactStatsLabel.implicitWidth + 28
        height: compactStatsLabel.implicitHeight + 14
        radius: height / 2
        color: "#cc11151b"
        border.color: "#66ffffff"
        border.width: 1

        Label {
            id: compactStatsLabel
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 14
            font.bold: true
            text: {
                view.compactStatsTick;
                if (!Chiaki.session)
                    return "";
                const rtt = isFinite(Chiaki.session.rttMs) ? Chiaki.session.rttMs : 0;
                const loss = (Chiaki.session && isFinite(Chiaki.session.averagePacketLoss))
                    ? Chiaki.session.averagePacketLoss * 100 : 0;
                const bitrate = Chiaki.session ? Chiaki.session.measuredBitrate : 0;
                const fps = Chiaki.window.videoFps;
                return qsTr("RTT %1 ms  •  Loss %2%  •  %3 Mbps  •  %4 fps")
                    .arg(rtt.toFixed(0))
                    .arg(loss.toFixed(1))
                    .arg(bitrate.toFixed(1))
                    .arg(fps.toFixed(0));
            }
        }
    }

    Timer {
        interval: 500
        repeat: true
        running: view.compactStatsVisible
        onTriggered: view.compactStatsTick++
    }

    Component {
        id: streamStatsContent
        Item {
            id: streamStatsContentRoot
            anchors.fill: parent
            ColumnLayout {
                anchors {
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    rightMargin: 5
                }

                Label {
                    Layout.alignment: Qt.AlignRight
                    text: "Mbps"
                    font.pixelSize: 18
                    visible: Chiaki.session ? true : false

                    Label {
                        anchors {
                            right: parent.left
                            baseline: parent.baseline
                            rightMargin: 5
                        }
                        text: parent.visible ? Chiaki.session.measuredBitrate.toFixed(1) : ""
                        color: Material.accent
                        font.bold: true
                        font.pixelSize: 28
                    }
                }

                Label {
                    Layout.alignment: Qt.AlignRight
                    text: qsTr("queue depth avg")
                    font.pixelSize: 15
                    opacity: Chiaki.session ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity { NumberAnimation { duration: 250 } }

                    Label {
                        anchors {
                            right: parent.left
                            baseline: parent.baseline
                            rightMargin: 5
                        }
                        text: parent.visible ? Chiaki.window.queueDepthAverage.toFixed(1) : ""
                        font.bold: true
                        color: "#90caf9"
                        font.pixelSize: 18
                    }
                }

                Label {
                    Layout.alignment: Qt.AlignRight
                    text: qsTr("pending frame age")
                    font.pixelSize: 15
                    opacity: Chiaki.session ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity { NumberAnimation { duration: 250 } }

                    Label {
                        anchors {
                            right: parent.left
                            baseline: parent.baseline
                            rightMargin: 5
                        }
                        text: parent.visible ? qsTr("%1 ms").arg((Chiaki.window.pendingFrameAge * 1000.0).toFixed(0)) : ""
                        font.bold: true
                        color: "#90caf9"
                        font.pixelSize: 18
                    }
                }

                Label {
                    Layout.alignment: Qt.AlignRight
                    id: statsPacketLossLabel
                    text: qsTr("packet loss")
                    font.pixelSize: 15
                    opacity: Chiaki.session ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity { NumberAnimation { duration: 250 } }

                    Label {
                        anchors {
                            right: parent.left
                            baseline: parent.baseline
                            rightMargin: 5
                        }
                        text: parent.visible ? "%1<font size=\"1\">%</font>".arg((((Chiaki.session && isFinite(Chiaki.session.averagePacketLoss)) ? Chiaki.session.averagePacketLoss : 0) * 100).toFixed(1)) : ""
                        font.bold: true
                        color: "#ef9a9a"
                        font.pixelSize: 18
                    }
                }

                Label {
                    Layout.alignment: Qt.AlignRight
                    text: qsTr("dropped frames")
                    font.pixelSize: 15
                    opacity: Chiaki.session ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity { NumberAnimation { duration: 250 } }

                    Label {
                        id: statsDroppedFramesLabel
                        anchors {
                            right: parent.left
                            baseline: parent.baseline
                            rightMargin: 5
                        }
                        text: parent.visible ? Chiaki.window.droppedFrames : ""
                        color: "#ef9a9a"
                        font.bold: true
                        font.pixelSize: 18
                    }
                }

                Label {
                    Layout.alignment: Qt.AlignRight
                    text: qsTr("lost frames")
                    font.pixelSize: 15
                    opacity: Chiaki.session ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity { NumberAnimation { duration: 250 } }

                    Label {
                        anchors {
                            right: parent.left
                            baseline: parent.baseline
                            rightMargin: 5
                        }
                        text: parent.visible ? ((Chiaki.session && isFinite(Chiaki.session.framesLost)) ? Chiaki.session.framesLost : 0) : ""
                        color: "#ef9a9a"
                        font.bold: true
                        font.pixelSize: 18
                    }
                }
            }
        }
    }

    Component {
        id: menuContentComponent

        Item {
            property Item initialFocusItem: closeButton
            anchors.fill: parent

            Canvas {
                anchors.fill: parent
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    let ctx = getContext("2d");
                    let gradient = ctx.createLinearGradient(0, 0, 0, height);
                    gradient.addColorStop(0.0, Qt.rgba(0.0, 0.0, 0.0, 0.0));
                    gradient.addColorStop(0.7, Qt.rgba(0.5, 0.5, 0.5, 0.7));
                    gradient.addColorStop(1.0, Qt.rgba(0.5, 0.5, 0.5, 0.9));
                    ctx.fillStyle = gradient;
                    ctx.fillRect(0, 0, width, height);
                }
            }

            ColorControls {
                anchors {
                    top: parent.top
                    left: parent.left
                    topMargin: 12
                    leftMargin: 30
                }
                onEscapePressed: menuController.close()
            }

            Rectangle {
                id: inlineSplitStretchPanel
                visible: Chiaki.window.splitCropEnabled
                enabled: visible
                anchors {
                    top: parent.top
                    right: parent.right
                    topMargin: 12
                    rightMargin: 30
                }
                color: "#cc11151b"
                radius: 8
                border.color: "#44ffffff"
                border.width: 1
                width: inlineSplitStretchRow.implicitWidth + 20
                height: inlineSplitStretchRow.implicitHeight + 14

                RowLayout {
                    id: inlineSplitStretchRow
                    anchors.centerIn: parent
                    spacing: 8

                    Label {
                        text: qsTr("Vertical Stretch")
                        color: "white"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    Slider {
                        id: inlineSplitVerticalStretchSlider
                        Layout.preferredWidth: 150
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
                        Keys.onEscapePressed: menuController.close()
                    }

                    Label {
                        Layout.preferredWidth: 110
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

            RowLayout {
                anchors {
                    left: parent.left
                    bottom: parent.bottom
                    leftMargin: 30
                    bottomMargin: 40
                }
                spacing: 0

                ToolButton {
                    id: closeButton
                    Layout.rightMargin: 20
                    text: Chiaki.session ? qsTr("Park Session (Keep Alive)") : qsTr("Back")
                    padding: 10
                    font.pixelSize: 18
                    font.bold: true
                    down: activeFocus
                    Material.background: Chiaki.session ? Material.accent : undefined
                    Material.roundedScale: Material.SmallScale
                    onClicked: {
                        if (Chiaki.session) {
                            menuController.close();
                            Chiaki.window.parkSession();
                        } else
                            root.showMainView();
                    }
                    KeyNavigation.right: volumeSlider
                    Keys.onReturnPressed: clicked()
                    Keys.onEscapePressed: menuController.close()
                }

            ToolSeparator {
                Layout.leftMargin: -10
                Layout.rightMargin: 10
            }

            Slider {
                id: volumeSlider
                Layout.rightMargin: 20
                orientation: Qt.Vertical
                from: 0
                to: 128
                Layout.preferredHeight: 100
                padding: 10
                stepSize: 1
                value: Chiaki.settings.audioVolume
                onMoved: Chiaki.settings.audioVolume = value
                KeyNavigation.left: closeButton
                KeyNavigation.right: muteButton
                Keys.onEscapePressed: menuController.close()
                Label {
                    anchors {
                        top: parent.bottom
                        horizontalCenter: parent.horizontalCenter
                        leftMargin: 10
                    }
                    text: {
                        ((parent.value / 128.0) * 100).toFixed(0) + qsTr("% Volume")
                    }
                }
            }

            ToolSeparator {
                Layout.leftMargin: -10
                Layout.rightMargin: -10
            }

            ToolButton {
                id: muteButton
                Layout.rightMargin: 20
                text: qsTr("Mic")
                padding: 10
                checkable: true
                enabled: Chiaki.session && Chiaki.session.connected
                checked: Chiaki.session && !Chiaki.session.muted
                onToggled: Chiaki.session.muted = !Chiaki.session.muted
                KeyNavigation.left: volumeSlider
                KeyNavigation.right: gameMuteButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: gameMuteButton
                Layout.rightMargin: 20
                text: qsTr("Game Audio")
                padding: 10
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
                KeyNavigation.left: muteButton
                KeyNavigation.right: zoomButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: zoomButton
                text: qsTr("Zoom")
                padding: 10
                checkable: true
                checked: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom
                onToggled: Chiaki.window.videoMode = Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom ? ChiakiWindow.VideoMode.Normal : ChiakiWindow.VideoMode.Zoom
                KeyNavigation.left: gameMuteButton
                KeyNavigation.right: {
                    if(Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom)
                        zoomFactor
                    else
                        stretchButton
                }
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            Slider {
                id: zoomFactor
                orientation: Qt.Vertical
                from: -1
                to: 4
                Layout.preferredHeight: 100
                stepSize: 0.01
                visible: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom
                value: Chiaki.window.ZoomFactor
                onMoved: {
                    Chiaki.window.ZoomFactor = value
                    Chiaki.settings.sZoomFactor = value
                }
                Label {
                    anchors {
                        top: parent.bottom
                        horizontalCenter: parent.horizontalCenter
                        leftMargin: 10
                    }
                    text: {
                        if(parent.value === -1)
                            qsTr("No Black Bars")
                        else if(parent.value >= 0)
                            qsTr((parent.value + 1).toFixed(2)) + qsTr(" x")
                        else
                            qsTr(parent.value.toFixed(2)) + qsTr(" x")
                    }

                }
            }

            ToolSeparator {
                Layout.leftMargin: -10
                Layout.rightMargin: -10
            }

            ToolButton {
                id: stretchButton
                Layout.rightMargin: 50
                text: qsTr("Stretch")
                padding: 10
                checkable: true
                checked: Chiaki.window.videoMode == ChiakiWindow.VideoMode.Stretch
                onToggled: Chiaki.window.videoMode = Chiaki.window.videoMode == ChiakiWindow.VideoMode.Stretch ? ChiakiWindow.VideoMode.Normal : ChiakiWindow.VideoMode.Stretch
                KeyNavigation.left: {
                    if(Chiaki.window.videoMode == ChiakiWindow.VideoMode.Zoom)
                        zoomFactor
                    else
                        zoomButton
                }
                KeyNavigation.right: defaultButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: defaultButton
                text: qsTr("Default")
                padding: 10
                checkable: true
                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Default
                onToggled: {
                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.Default
                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.Default
                }
                KeyNavigation.left: stretchButton
                KeyNavigation.right: highQualityButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolSeparator {
                Layout.leftMargin: -10
                Layout.rightMargin: -10
            }

            ToolButton {
                id: highQualityButton
                text: qsTr("High Quality")
                padding: 10
                checkable: true
                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.HighQuality
                onToggled: {
                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.HighQuality
                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.HighQuality
                }
                KeyNavigation.left: defaultButton
                KeyNavigation.right: highQualitySpatialButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: highQualitySpatialButton
                text: qsTr("HQ + Spatial")
                padding: 10
                checkable: true
                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.HighQualitySpatial
                onToggled: {
                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.HighQualitySpatial
                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.HighQualitySpatial
                }
                KeyNavigation.left: highQualityButton
                KeyNavigation.right: highQualityAdvancedSpatialButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: highQualityAdvancedSpatialButton
                text: qsTr("HQ + Adv Spatial")
                padding: 10
                checkable: true
                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.HighQualityAdvancedSpatial
                onToggled: {
                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.HighQualityAdvancedSpatial
                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.HighQualityAdvancedSpatial
                }
                KeyNavigation.left: highQualitySpatialButton
                KeyNavigation.right: customButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolSeparator {
                Layout.leftMargin: -10
                Layout.rightMargin: -10
            }

            ToolButton {
                id: customButton
                text: qsTr("Custom")
                Layout.rightMargin: 40
                padding: 10
                checkable: true
                checked: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom
                onToggled: {
                    Chiaki.window.videoPreset = ChiakiWindow.VideoPreset.Custom
                    Chiaki.settings.videoPreset = ChiakiWindow.VideoPreset.Custom
                }
                KeyNavigation.left: highQualityAdvancedSpatialButton
                KeyNavigation.right: displaySettingsButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: displaySettingsButton
                text: qsTr("Display")
                padding: 10
                checkable: false
                icon.source: "qrc:/icons/settings-20px.svg";
                onClicked: root.openDisplaySettings()
                KeyNavigation.left: customButton
                KeyNavigation.right: {
                    if(Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom)
                        placeboSettingsButton;
                    else
                        splitRegionButton;
                }
                Keys.onReturnPressed: {
                    menuController.close();
                    clicked();
                }
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: placeboSettingsButton
                text: qsTr("Placebo")
                icon.source: "qrc:/icons/settings-20px.svg";
                padding: 10
                checkable: false
                onClicked: root.openPlaceboSettings()
                KeyNavigation.left: displaySettingsButton
                KeyNavigation.right: splitRegionButton
                visible: Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom
                Keys.onReturnPressed: {
                    menuController.close();
                    clicked();
                }
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: splitRegionButton
                text: qsTr("Split-Screen Region...")
                padding: 10
                checkable: false
                onClicked: {
                    menuController.close();
                    view.openSplitPicker();
                }
                KeyNavigation.left: {
                    if (Chiaki.window.videoPreset == ChiakiWindow.VideoPreset.Custom)
                        placeboSettingsButton;
                    else
                        displaySettingsButton;
                }
                KeyNavigation.right: compactStatsButton
                Keys.onReturnPressed: {
                    menuController.close();
                    view.openSplitPicker();
                }
                Keys.onEscapePressed: menuController.close()
            }

            ToolButton {
                id: compactStatsButton
                text: qsTr("Compact Stats")
                padding: 10
                checkable: true
                checked: Chiaki.settings.compactStatsEnabled
                onToggled: {
                    Chiaki.settings.compactStatsEnabled = checked;
                    Chiaki.window.showToast(checked ? qsTr("Compact stats on") : qsTr("Compact stats off"));
                }
                KeyNavigation.left: splitRegionButton
                KeyNavigation.right: dangerZoneButton
                Keys.onReturnPressed: toggled()
                Keys.onEscapePressed: menuController.close()
            }

            ToolSeparator {
                Layout.leftMargin: -10
                Layout.rightMargin: -10
            }

            ToolButton {
                id: dangerZoneButton
                text: qsTr("Advanced / Danger Zone: Terminate...")
                padding: 10
                flat: true
                opacity: 0.6
                enabled: Chiaki.session !== null && Chiaki.session.connected && Chiaki.window.hasLiveActiveSession()
                onClicked: {
                    menuController.close();
                    Chiaki.window.openDangerZoneDialog();
                }
                KeyNavigation.left: compactStatsButton
                Keys.onReturnPressed: clicked()
                Keys.onEscapePressed: menuController.close()
            }
            }

            Label {
                anchors {
                    right: consoleNameLabel.right
                    bottom: consoleNameLabel.top
                    bottomMargin: 5

                }
                text: "Mbps"
                font.pixelSize: 18
                visible: Chiaki.session

                Label {
                    anchors {
                        right: parent.left
                        baseline: parent.baseline
                        rightMargin: 5
                    }
                        text: visible && Chiaki.session ? Chiaki.session.measuredBitrate.toFixed(1) : ""
                    color: Material.accent
                    font.bold: true
                    font.pixelSize: 28
                }
            }

            Label {
                id: consoleNameLabel
                anchors {
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    rightMargin: 30
                }
                text: {
                    if (!Chiaki.session)
                        return "";
                    if (Chiaki.session.connected)
                        return qsTr("Connected to <b>%1</b>").arg(Chiaki.settings.streamerMode ? "hidden" : Chiaki.session.host);
                    return qsTr("Connecting to <b>%1</b>").arg(Chiaki.settings.streamerMode ? "hidden" : Chiaki.session.host);
                }

                RowLayout {
                    anchors {
                        right: parent.right
                        top: parent.bottom
                        topMargin: 12
                    }

                    Label {
                        text: qsTr("packet loss")
                        font.pixelSize: 15
                        opacity: parent.visible && Chiaki.session ? 1.0 : 0.0
                        visible: opacity

                        Behavior on opacity { NumberAnimation { duration: 250 } }

                        Label {
                            anchors {
                                right: parent.left
                                baseline: parent.baseline
                                rightMargin: 5
                            }
                            text: visible ? "%1<font size=\"1\">%</font>".arg((((Chiaki.session && isFinite(Chiaki.session.averagePacketLoss)) ? Chiaki.session.averagePacketLoss : 0) * 100).toFixed(1)) : ""
                            color: "#ef9a9a" // Material.Red
                            font.bold: true
                            font.pixelSize: 18
                        }
                    }

                    Label {
                        Layout.leftMargin: droppedFramesLabel.width + 6
                        text: qsTr("dropped frames")
                        font.pixelSize: 15
                        opacity: parent.visible && Chiaki.window.droppedFrames ? 1.0 : 0.0
                        visible: opacity

                        Behavior on opacity { NumberAnimation { duration: 250 } }

                        Label {
                            id: droppedFramesLabel
                            anchors {
                                right: parent.left
                                baseline: parent.baseline
                                rightMargin: 5
                            }
                            text: visible ? Chiaki.window.droppedFrames : ""
                            color: "#ef9a9a" // Material.Red
                            font.bold: true
                            font.pixelSize: 18
                        }
                    }
                }
            }
        }
    }

    Item {
        id: menuView
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: streamMenuHeight
        y: menuController.open ? parent.height - height : parent.height
        visible: !useSeparateMenuWindow && (menuController.open || menuController.closing)
        enabled: !useSeparateMenuWindow && menuController.open
        onVisibleChanged: {
            if (visible)
                view.grabInput(inlineMenuContent.item ? inlineMenuContent.item.initialFocusItem : null);
        }

        Behavior on y {
            NumberAnimation {
                id: inlineMenuAnimation
                duration: 250
                onRunningChanged: {
                    if (!running && !menuController.open) {
                        menuController.closing = false;
                        view.updateOverlayInteractionActive();
                    }
                }
            }
        }

        Loader {
            id: inlineMenuContent
            anchors.fill: parent
            active: !useSeparateMenuWindow
            sourceComponent: menuContentComponent
        }
    }

    StreamMenuWindow {
        id: separateMenuWindow
        transientParent: view.hostWindow
        x: separateMenuX
        y: menuController.open ? separateMenuY : separateMenuY + streamMenuHeight
        width: separateMenuWidth > 0 ? separateMenuWidth : view.width
        height: streamMenuHeight
        open: useSeparateMenuWindow && menuController.open
        closing: useSeparateMenuWindow && menuController.closing
        onCloseRequested: menuController.close()
        onDisplaySettingsRequested: {
            menuController.close();
            root.openDisplaySettings();
        }
        onPlaceboSettingsRequested: {
            menuController.close();
            root.openPlaceboSettings();
        }
        onSplitRegionRequested: {
            menuController.close();
            view.openSplitPicker();
        }
        onMainViewRequested: root.showMainView()
        onCloseAnimationFinished: {
            if (view.hostWindow)
                view.hostWindow.requestActivate();
            menuController.closing = false;
            view.updateOverlayInteractionActive();
        }
    }

    Item {
        id: splitPickerOverlay
        anchors.fill: parent
        visible: Chiaki.window.splitPickerOpen
        enabled: visible
        z: 100
        focus: true

        onVisibleChanged: {
            if (visible)
                forceActiveFocus(Qt.TabFocusReason);
        }

        readonly property real selX: view.pickerX * width
        readonly property real selY: view.pickerY * height
        readonly property real selW: view.pickerWidth * width
        readonly property real selH: view.pickerHeight * height

        Keys.onEscapePressed: view.closeSplitPicker(false)
        Keys.onReturnPressed: view.closeSplitPicker(true)
        Keys.onEnterPressed: view.closeSplitPicker(true)

        // Darken everything outside the selected region.
        Rectangle {
            x: 0
            y: 0
            width: parent.width
            height: splitPickerOverlay.selY
            color: "#73000000"
        }
        Rectangle {
            x: 0
            y: splitPickerOverlay.selY + splitPickerOverlay.selH
            width: parent.width
            height: Math.max(0, parent.height - (splitPickerOverlay.selY + splitPickerOverlay.selH))
            color: "#73000000"
        }
        Rectangle {
            x: 0
            y: splitPickerOverlay.selY
            width: splitPickerOverlay.selX
            height: splitPickerOverlay.selH
            color: "#73000000"
        }
        Rectangle {
            x: splitPickerOverlay.selX + splitPickerOverlay.selW
            y: splitPickerOverlay.selY
            width: Math.max(0, parent.width - (splitPickerOverlay.selX + splitPickerOverlay.selW))
            height: splitPickerOverlay.selH
            color: "#73000000"
        }

        // Faint helper grid: quarters and stronger half lines.
        Repeater {
            model: [0.25, 0.5, 0.75]
            Rectangle {
                x: Math.round(modelData * splitPickerOverlay.width)
                y: 0
                width: 1
                height: splitPickerOverlay.height
                color: "white"
                opacity: modelData === 0.5
                    ? (view.pickerDragging ? 0.55 : 0.28)
                    : (view.pickerDragging ? 0.32 : 0.14)
            }
        }
        Repeater {
            model: [0.25, 0.5, 0.75]
            Rectangle {
                x: 0
                y: Math.round(modelData * splitPickerOverlay.height)
                width: splitPickerOverlay.width
                height: 1
                color: "white"
                opacity: modelData === 0.5
                    ? (view.pickerDragging ? 0.55 : 0.28)
                    : (view.pickerDragging ? 0.32 : 0.14)
            }
        }

        // Bright selected-region border.
        Rectangle {
            x: splitPickerOverlay.selX
            y: splitPickerOverlay.selY
            width: splitPickerOverlay.selW
            height: splitPickerOverlay.selH
            color: "transparent"
            border.color: Material.accent
            border.width: 3
            radius: 1
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            hoverEnabled: true
            cursorShape: Qt.CrossCursor
            onPressed: (mouse) => {
                if (mouse.button !== Qt.LeftButton)
                    return;
                view.beginPickerDrag(mouse.x / width, mouse.y / height);
            }
            onPositionChanged: (mouse) => {
                if (pressed)
                    view.updatePickerDrag(mouse.x / width, mouse.y / height);
            }
            onReleased: view.endPickerDrag()
            onCanceled: view.endPickerDrag()
        }

        Rectangle {
            id: splitPickerToolbar
            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
                topMargin: 16
                leftMargin: 16
                rightMargin: 16
            }
            color: "#e611151b"
            radius: 10
            border.color: "#44ffffff"
            border.width: 1
            height: splitPickerToolbarContent.implicitHeight + 24

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
            }

            ColumnLayout {
                id: splitPickerToolbarContent
                anchors {
                    top: parent.top
                    left: parent.left
                    right: parent.right
                    topMargin: 12
                    leftMargin: 12
                    rightMargin: 12
                }
                spacing: 8

                RowLayout {
                    id: splitPickerHeader
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: qsTr("Split-Screen Region")
                        font.bold: true
                        font.pixelSize: 20
                        color: "white"
                    }

                    Label {
                        id: splitPickerReadout
                        text: view.splitCropReadout(view.pickerX, view.pickerY,
                                                    view.pickerWidth, view.pickerHeight)
                        font.pixelSize: 16
                        font.bold: true
                        color: Material.accent
                    }

                    Label {
                        text: view.pickerFill
                            ? qsTr("Fill (Stretch Screen)")
                            : qsTr("Fit + %1× Vertical Stretch").arg(view.pickerVerticalStretch.toFixed(2))
                        font.pixelSize: 14
                        opacity: 0.85
                    }

                    Label {
                        id: splitPickerTargetReadout
                        text: view.splitPickerTargetReadout(view.pickerX, view.pickerY,
                                                            view.pickerWidth, view.pickerHeight,
                                                            view.pickerFill, view.pickerVerticalStretch)
                        font.pixelSize: 14
                        font.bold: true
                        color: "#b2ff59"
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        text: qsTr("Drag on the live video to draw a region  •  Enter = Apply  •  Esc = Cancel")
                        font.pixelSize: 13
                        opacity: 0.7
                        elide: Text.ElideRight
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("Saved Presets:")
                        color: "white"
                        font.bold: true
                        font.pixelSize: 14
                    }

                    Label {
                        text: qsTr("Click a preset to apply it live")
                        color: "white"
                        opacity: 0.65
                        font.pixelSize: 12
                    }

                    Label {
                        visible: Chiaki.window.splitCropPresets.length === 0
                        text: qsTr("No saved presets yet")
                        color: "white"
                        opacity: 0.65
                        font.pixelSize: 12
                    }
                }

                Flow {
                    id: splitPickerSavedFlow
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: Chiaki.window.splitCropPresets
                        Button {
                            text: modelData.name
                            focusPolicy: Qt.NoFocus
                            implicitHeight: 28
                            topPadding: 4
                            bottomPadding: 4
                            leftPadding: 10
                            rightPadding: 10
                            font.pixelSize: 12
                            highlighted: view.splitPickerPresetIndex === index
                            Material.background: view.splitPickerPresetIndex === index
                                ? Material.accent : undefined
                            onClicked: view.selectSplitPreset(index)
                        }
                    }
                }

                Flow {
                    id: splitPickerFlow
                    Layout.fillWidth: true
                    spacing: 6

                    Button {
                        text: qsTr("Full Screen (Off)")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.disableSplitCropAndClosePicker()
                    }

                    Repeater {
                        model: view.splitPickerPresets
                        Button {
                            text: modelData.label
                            focusPolicy: Qt.NoFocus
                            implicitHeight: 30
                            topPadding: 5
                            bottomPadding: 5
                            leftPadding: 10
                            rightPadding: 10
                            font.pixelSize: 13
                            onClicked: view.applyPickerPreset(modelData.x, modelData.y,
                                                              modelData.width, modelData.height)
                        }
                    }

                    Button {
                        text: view.pickerFill
                            ? qsTr("Scaling: Fill (Stretch Screen)")
                            : qsTr("Scaling: Fit (Keep Shape)")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.pickerFill = !view.pickerFill
                    }

                    Button {
                        text: qsTr("1.00× Fit")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: {
                            view.pickerFill = false;
                            view.pickerVerticalStretch = 1.0;
                        }
                    }

                    Button {
                        text: qsTr("Apply / Done")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 12
                        rightPadding: 12
                        font.pixelSize: 13
                        font.bold: true
                        Material.background: Material.accent
                        onClicked: view.closeSplitPicker(true)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: qsTr("Vertical Stretch")
                        color: "white"
                        font.bold: true
                        font.pixelSize: 13
                    }

                    Slider {
                        id: splitPickerVerticalStretchSlider
                        Layout.preferredWidth: 300
                        implicitHeight: 28
                        from: 1.0
                        to: 2.0
                        stepSize: 0.05
                        snapMode: Slider.SnapAlways
                        value: view.pickerVerticalStretch
                        focusPolicy: Qt.NoFocus
                        onMoved: {
                            view.pickerVerticalStretch = Math.round(value * 20) / 20;
                            if (view.pickerFill)
                                view.pickerFill = false;
                        }
                        Keys.onEscapePressed: view.closeSplitPicker(false)
                    }

                    Label {
                        Layout.preferredWidth: 52
                        color: Material.accent
                        font.bold: true
                        font.pixelSize: 14
                        text: view.pickerVerticalStretch.toFixed(2) + "×"
                    }

                    Label {
                        color: "white"
                        opacity: 0.8
                        font.pixelSize: 13
                        text: {
                            const pct = Chiaki.window.splitVerticalStretchHeightPercent(
                                view.pickerX, view.pickerY, view.pickerWidth, view.pickerHeight,
                                view.pickerFill, view.pickerVerticalStretch);
                            return qsTr("%1% height").arg(Math.round(pct));
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Button {
                        text: qsTr("Save New")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.beginSaveNewSplitPreset()
                    }

                    Button {
                        text: qsTr("Update Selected")
                        focusPolicy: Qt.NoFocus
                        enabled: view.splitPickerPresetIndex >= 0
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.updateSelectedSplitPreset()
                    }

                    Button {
                        text: qsTr("Rename")
                        focusPolicy: Qt.NoFocus
                        enabled: view.splitPickerPresetIndex >= 0
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.beginRenameSplitPreset()
                    }

                    Button {
                        text: qsTr("Delete")
                        focusPolicy: Qt.NoFocus
                        enabled: view.splitPickerPresetIndex >= 0
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.deleteSelectedSplitPreset()
                    }

                    Button {
                        text: qsTr("Restore Starter Presets")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.restoreStarterPresets()
                    }

                    Item { Layout.fillWidth: true }
                }

                RowLayout {
                    id: splitPresetEditRow
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 42 : 0
                    Layout.topMargin: visible ? 4 : 0
                    visible: view.splitPresetEditMode !== ""
                    spacing: 8
                    onVisibleChanged: {
                        if (visible)
                            splitPresetNameField.forceActiveFocus(Qt.TabFocusReason);
                    }

                    Label {
                        text: view.splitPresetEditMode === "save_new"
                            ? qsTr("New preset name:")
                            : qsTr("Rename preset:")
                        color: "white"
                        font.bold: true
                        font.pixelSize: 13
                    }

                    TextField {
                        id: splitPresetNameField
                        Layout.preferredWidth: 280
                        Layout.preferredHeight: 34
                        placeholderText: qsTr("Preset name")
                        selectByMouse: true
                        Keys.onEscapePressed: (event) => {
                            event.accepted = true;
                            view.cancelSplitPresetEdit();
                        }
                        Keys.onReturnPressed: (event) => {
                            event.accepted = true;
                            view.commitSplitPresetEdit();
                        }
                    }

                    Button {
                        text: view.splitPresetEditMode === "save_new"
                            ? qsTr("Save")
                            : qsTr("Apply Rename")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 12
                        rightPadding: 12
                        font.pixelSize: 13
                        Material.background: Material.accent
                        onClicked: view.commitSplitPresetEdit()
                    }

                    Button {
                        text: qsTr("Cancel")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        topPadding: 5
                        bottomPadding: 5
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: 13
                        onClicked: view.cancelSplitPresetEdit()
                    }

                    Item { Layout.fillWidth: true }
                }
            }
        }
    }

    Popup {
        id: sessionStopDialog
        property int closeAction: 0
        property bool confirmSleep: false
        parent: Overlay.overlay
        x: Math.round((root.width - width) / 2)
        y: Math.round((root.height - height) / 2)
        modal: true
        padding: 30
        onAboutToShow: {
            closeAction = 0;
            confirmSleep = false;
            sessionStopDialogActive = true;
            view.updateOverlayInteractionActive();
        }
        onClosed: {
            view.releaseInput();
            confirmSleep = false;
            sessionStopDialogActive = false;
            view.updateOverlayInteractionActive();
            if (closeAction)
                Chiaki.stopSession(closeAction == 1);
        }

        ColumnLayout {
            Label {
                Layout.alignment: Qt.AlignCenter
                text: qsTr("Disconnect Session")
                font.bold: true
                font.pixelSize: 24
            }

            Label {
                Layout.topMargin: 10
                Layout.alignment: Qt.AlignCenter
                text: qsTr("Do you want the Console to go into sleep mode?")
                font.pixelSize: 20
            }

            Label {
                Layout.alignment: Qt.AlignCenter
                visible: sessionStopDialog.confirmSleep && Chiaki.settings.brotherSafeDisconnect
                text: qsTr("Press Confirm Sleep to put the console to sleep, or Cancel/No to disconnect without sleeping.")
                font.pixelSize: 15
                opacity: 0.85
            }

            RowLayout {
                Layout.topMargin: 30
                Layout.alignment: Qt.AlignCenter
                spacing: 30

                Button {
                    id: sleepButton
                    Layout.preferredWidth: 200
                    Layout.minimumHeight: 80
                    Layout.maximumHeight: 80
                    text: sessionStopDialog.confirmSleep ? qsTr("Confirm Sleep") : qsTr("Sleep")
                    font.pixelSize: 24
                    Material.roundedScale: Material.SmallScale
                    Material.background: activeFocus ? parent.Material.accent : undefined
                    KeyNavigation.right: noButton
                    Keys.onReturnPressed: clicked()
                    Keys.onEscapePressed: sessionStopDialog.close()
                    onVisibleChanged: if (visible) view.grabInput(noButton)
                    onClicked: {
                        if (Chiaki.settings.brotherSafeDisconnect && !sessionStopDialog.confirmSleep) {
                            sessionStopDialog.confirmSleep = true;
                            return;
                        }
                        sessionStopDialog.closeAction = 1;
                        sessionStopDialog.close();
                    }
                }

                Button {
                    id: noButton
                    Layout.preferredWidth: 200
                    Layout.minimumHeight: 80
                    Layout.maximumHeight: 80
                    text: sessionStopDialog.confirmSleep ? qsTr("Cancel") : qsTr("No")
                    font.pixelSize: 24
                    Material.roundedScale: Material.SmallScale
                    Material.background: activeFocus ? parent.Material.accent : undefined
                    KeyNavigation.left: sleepButton
                    Keys.onReturnPressed: clicked()
                    Keys.onEscapePressed: sessionStopDialog.close()
                    onClicked: {
                        sessionStopDialog.confirmSleep = false;
                        sessionStopDialog.closeAction = 2;
                        sessionStopDialog.close();
                    }
                }
            }
        }
    }

    Window {
        id: separateSessionStopWindow
        property int closeAction: 0
        property bool confirmSleep: false
        readonly property int dialogWidth: 700
        readonly property int dialogHeight: 330
        visible: false
        flags: Qt.Dialog | Qt.FramelessWindowHint
        color: "transparent"
        transientParent: view.hostWindow
        modality: Qt.ApplicationModal
        x: separateDialogX
        y: separateDialogY
        width: dialogWidth
        height: dialogHeight

        onVisibleChanged: {
            if (visible) {
                closeAction = 0;
                confirmSleep = false;
                view.updateSeparateDialogGeometry(width, height);
                requestActivate();
                view.grabInput(separateNoButton);
            } else {
                view.releaseInput();
                confirmSleep = false;
                if (closeAction)
                    Chiaki.stopSession(closeAction === 1);
            }
            view.updateOverlayInteractionActive();
        }

        Rectangle {
            anchors.fill: parent
            radius: 12
            color: Material.background
            border.color: "#666666"
            border.width: 1
        }

        ColumnLayout {
            anchors.centerIn: parent

            Label {
                Layout.alignment: Qt.AlignCenter
                text: qsTr("Disconnect Session")
                font.bold: true
                font.pixelSize: 24
            }

            Label {
                Layout.topMargin: 10
                Layout.alignment: Qt.AlignCenter
                text: qsTr("Do you want the Console to go into sleep mode?")
                font.pixelSize: 20
            }

            Label {
                Layout.alignment: Qt.AlignCenter
                visible: separateSessionStopWindow.confirmSleep && Chiaki.settings.brotherSafeDisconnect
                text: qsTr("Press Confirm Sleep to put the console to sleep, or Cancel/No to disconnect without sleeping.")
                font.pixelSize: 15
                opacity: 0.85
            }

            RowLayout {
                Layout.topMargin: 30
                Layout.alignment: Qt.AlignCenter
                spacing: 30

                Button {
                    id: separateSleepButton
                    Layout.preferredWidth: 200
                    Layout.minimumHeight: 80
                    Layout.maximumHeight: 80
                    text: separateSessionStopWindow.confirmSleep ? qsTr("Confirm Sleep") : qsTr("Sleep")
                    font.pixelSize: 24
                    Material.roundedScale: Material.SmallScale
                    Material.background: activeFocus ? parent.Material.accent : undefined
                    KeyNavigation.right: separateNoButton
                    Keys.onReturnPressed: clicked()
                    Keys.onEscapePressed: separateSessionStopWindow.visible = false
                    onClicked: {
                        if (Chiaki.settings.brotherSafeDisconnect && !separateSessionStopWindow.confirmSleep) {
                            separateSessionStopWindow.confirmSleep = true;
                            return;
                        }
                        separateSessionStopWindow.closeAction = 1;
                        separateSessionStopWindow.visible = false;
                    }
                }

                Button {
                    id: separateNoButton
                    Layout.preferredWidth: 200
                    Layout.minimumHeight: 80
                    Layout.maximumHeight: 80
                    text: separateSessionStopWindow.confirmSleep ? qsTr("Cancel") : qsTr("No")
                    font.pixelSize: 24
                    Material.roundedScale: Material.SmallScale
                    Material.background: activeFocus ? parent.Material.accent : undefined
                    KeyNavigation.left: separateSleepButton
                    Keys.onReturnPressed: clicked()
                    Keys.onEscapePressed: separateSessionStopWindow.visible = false
                    onClicked: {
                        separateSessionStopWindow.confirmSleep = false;
                        separateSessionStopWindow.closeAction = 2;
                        separateSessionStopWindow.visible = false;
                    }
                }
            }
        }
    }

    Dialog {
        id: sessionPinDialog
        parent: Overlay.overlay
        x: Math.round((root.width - width) / 2)
        y: Math.round((root.height - height) / 2)
        title: qsTr("Console Login PIN")
        modal: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAboutToShow: {
            standardButton(Dialog.Ok).enabled = Qt.binding(function() {
                return pinField.acceptableInput;
            });
            view.grabInput(pinField);
            sessionPinDialogActive = true;
            view.updateOverlayInteractionActive();
        }
        onClosed: {
            view.releaseInput();
            sessionPinDialogActive = false;
            view.updateOverlayInteractionActive();
        }
        onAccepted: Chiaki.enterPin(pinField.text)
        onRejected: Chiaki.stopSession(false)
        Material.roundedScale: Material.MediumScale

        TextField {
            id: pinField
            echoMode: Chiaki.settings.streamerMode ? TextInput.Password : TextInput.Normal
            implicitWidth: 200
            validator: RegularExpressionValidator { regularExpression: /[0-9]{4}/ }
            Keys.onReturnPressed: {
                if(sessionPinDialog.standardButton(Dialog.Ok).enabled)
                    sessionPinDialog.standardButton(Dialog.Ok).clicked()
            }
        }
    }

    Window {
        id: separateSessionPinWindow
        readonly property int dialogWidth: 360
        readonly property int dialogHeight: 220
        visible: false
        flags: Qt.Dialog | Qt.FramelessWindowHint
        color: "transparent"
        transientParent: view.hostWindow
        modality: Qt.ApplicationModal
        x: separateDialogX
        y: separateDialogY
        width: dialogWidth
        height: dialogHeight

        onVisibleChanged: {
            if (visible) {
                separatePinField.text = "";
                view.updateSeparateDialogGeometry(width, height);
                requestActivate();
                view.grabInput(separatePinField);
            } else {
                view.releaseInput();
            }
            view.updateOverlayInteractionActive();
        }

        Rectangle {
            anchors.fill: parent
            radius: 12
            color: Material.background
            border.color: "#666666"
            border.width: 1
        }

        ColumnLayout {
            anchors {
                fill: parent
                margins: 24
            }

            Label {
                Layout.alignment: Qt.AlignCenter
                text: qsTr("Console Login PIN")
                font.bold: true
                font.pixelSize: 24
            }

            TextField {
                id: separatePinField
                Layout.topMargin: 20
                Layout.fillWidth: true
                echoMode: Chiaki.settings.streamerMode ? TextInput.Password : TextInput.Normal
                validator: RegularExpressionValidator { regularExpression: /[0-9]{4}/ }
                Keys.onReturnPressed: if (acceptableInput) separatePinOkButton.clicked()
                Keys.onEscapePressed: separateSessionPinWindow.visible = false
            }

            RowLayout {
                Layout.topMargin: 20
                Layout.alignment: Qt.AlignRight
                spacing: 16

                Button {
                    text: qsTr("Cancel")
                    Keys.onReturnPressed: clicked()
                    onClicked: {
                        separateSessionPinWindow.visible = false;
                        Chiaki.stopSession(false);
                    }
                }

                Button {
                    id: separatePinOkButton
                    text: qsTr("OK")
                    enabled: separatePinField.acceptableInput
                    Keys.onReturnPressed: clicked()
                    onClicked: {
                        const pin = separatePinField.text;
                        separateSessionPinWindow.visible = false;
                        Chiaki.enterPin(pin);
                    }
                }
            }
        }
    }

    Timer {
        id: closeTimer
        interval: 2000
        onTriggered: root.showMainView()
    }

    Connections {
        target: Chiaki

        function onSessionChanged() {
            if (!Chiaki.session) {
                if (Chiaki.window.sessionEndedWhileParked || Chiaki.window.endedWhileParkedMessage.length > 0)
                    return;
                if (errorTitleLabel.text)
                    closeTimer.start();
                else
                    root.showMainView();
            } else {
                sessionError = false;
                errorTitleLabel.text = "";
                errorTextLabel.text = "";
                sessionLoading = !(Chiaki.window.loadingTransitionComplete || (Chiaki.settings.audioVideoDisabled & 0x02));
            }
        }

        function onSessionError(title, text) {
            sessionError = true;
            sessionLoading = false;
            errorTitleLabel.text = title;
            errorTextLabel.text = text;
            closeTimer.start();
        }

        function onSessionPinDialogRequested() {
            if (sessionPinDialog.opened || separateSessionPinWindow.visible)
                return;
            if (Chiaki.window.splitPickerOpen)
                Chiaki.window.splitPickerOpen = false;
            menuController.close();
            if (useSeparateMenuWindow)
                separateSessionPinWindow.visible = true;
            else
                sessionPinDialog.open();
            Chiaki.window.requestOverlayUpdate();
        }

        function onSessionStopDialogRequested() {
            if (sessionStopDialog.opened || separateSessionStopWindow.visible)
                return;
            if (Chiaki.window.splitPickerOpen)
                Chiaki.window.splitPickerOpen = false;
            menuController.close();
            if (useSeparateMenuWindow)
                separateSessionStopWindow.visible = true;
            else
                sessionStopDialog.open();
            Chiaki.window.requestOverlayUpdate();
        }
    }

    Connections {
        target: Chiaki.window

        function onLoadingTransitionCompleteChanged() {
            if (Chiaki.window.loadingTransitionComplete) {
                sessionLoading = false;
                Chiaki.window.noteLoadingTransitionComplete();
                Chiaki.window.requestOverlayUpdate();
            } else if (Chiaki.session) {
                sessionLoading = !(Chiaki.settings.audioVideoDisabled & 0x02);
            }
        }

        function onSplitPickerOpenChanged() {
            view.handleSplitPickerOpenChanged();
        }

        function onSplitCropPresetsChanged() {
            if (view.splitPickerPresetIndex >= Chiaki.window.splitCropPresets.length)
                view.splitPickerPresetIndex = -1;
        }

        function onMenuRequested() {
            if (Chiaki.window.splitPickerOpen)
                return;
            if (sessionPinDialog.opened || sessionStopDialog.opened || separateSessionPinWindow.visible || separateSessionStopWindow.visible)
                return;
            menuController.toggle();
            Chiaki.window.requestOverlayUpdate();
        }

        function onSessionParkedChanged() {
            if (Chiaki.window.sessionParked) {
                if (menuController.open || menuController.closing)
                    menuController.close();
                if (Chiaki.window.splitPickerOpen)
                    Chiaki.window.splitPickerOpen = false;
                if (sessionStopDialog.opened)
                    sessionStopDialog.close();
                if (separateSessionStopWindow.visible)
                    separateSessionStopWindow.visible = false;
            }
        }
    }
    Connections {
        target: Chiaki

        function onSessionChanged() {
            if (!Chiaki.session) {
                if (Chiaki.window.splitPickerOpen)
                    Chiaki.window.splitPickerOpen = false;
                menuController.close();
            }
        }
    }
    Connections {
        target: Chiaki.session

        function onConnectedChanged() {
            if (Chiaki.settings.audioVideoDisabled & 0x02)
                sessionLoading = false;
        }
    }
}

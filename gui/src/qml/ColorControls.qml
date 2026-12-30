import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

Rectangle {
    id: root

    property bool imageTuneExpanded: false

    signal escapePressed()

    color: "#cc11151b"
    radius: 8
    border.color: "#44ffffff"
    border.width: 1
    implicitWidth: content.implicitWidth + 20
    implicitHeight: content.implicitHeight + 14

    function formatValue(value) {
        return value.toFixed(2);
    }

    RowLayout {
        id: content
        anchors.centerIn: parent
        spacing: 6

        Label {
            text: qsTr("Color")
            color: "white"
            font.bold: true
            font.pixelSize: 12
        }

        Label {
            text: qsTr("Bright")
            color: "white"
            opacity: 0.85
            font.pixelSize: 11
        }
        Slider {
            id: brightnessSlider
            Layout.preferredWidth: 78
            implicitHeight: 24
            from: -0.5
            to: 0.5
            stepSize: 0.02
            value: Chiaki.settings.colorBrightness
            onMoved: Chiaki.settings.colorBrightness = value
            Keys.onEscapePressed: root.escapePressed()
        }
        Label {
            text: root.formatValue(brightnessSlider.value)
            color: Material.accent
            font.pixelSize: 11
            Layout.preferredWidth: 30
        }

        Label {
            text: qsTr("Contrast")
            color: "white"
            opacity: 0.85
            font.pixelSize: 11
        }
        Slider {
            id: contrastSlider
            Layout.preferredWidth: 78
            implicitHeight: 24
            from: 0.5
            to: 2.0
            stepSize: 0.02
            value: Chiaki.settings.colorContrast
            onMoved: Chiaki.settings.colorContrast = value
            Keys.onEscapePressed: root.escapePressed()
        }
        Label {
            text: root.formatValue(contrastSlider.value)
            color: Material.accent
            font.pixelSize: 11
            Layout.preferredWidth: 30
        }

        Label {
            text: qsTr("Gamma")
            color: "white"
            opacity: 0.85
            font.pixelSize: 11
        }
        Slider {
            id: gammaSlider
            Layout.preferredWidth: 78
            implicitHeight: 24
            from: 0.5
            to: 2.0
            stepSize: 0.02
            value: Chiaki.settings.colorGamma
            onMoved: Chiaki.settings.colorGamma = value
            Keys.onEscapePressed: root.escapePressed()
        }
        Label {
            text: root.formatValue(gammaSlider.value)
            color: Material.accent
            font.pixelSize: 11
            Layout.preferredWidth: 30
        }

        Label {
            text: qsTr("Sat")
            color: "white"
            opacity: 0.85
            font.pixelSize: 11
        }
        Slider {
            id: saturationSlider
            Layout.preferredWidth: 78
            implicitHeight: 24
            from: 0.0
            to: 2.0
            stepSize: 0.02
            value: Chiaki.settings.colorSaturation
            onMoved: Chiaki.settings.colorSaturation = value
            Keys.onEscapePressed: root.escapePressed()
        }
        Label {
            text: root.formatValue(saturationSlider.value)
            color: Material.accent
            font.pixelSize: 11
            Layout.preferredWidth: 30
        }

        Label {
            text: qsTr("Sharpen")
            color: "white"
            opacity: 0.85
            font.pixelSize: 11
        }
        Slider {
            id: sharpnessSlider
            Layout.preferredWidth: 78
            implicitHeight: 24
            from: 0.0
            to: 1.0
            stepSize: 0.05
            value: Chiaki.settings.rcasSharpness
            onMoved: Chiaki.settings.rcasSharpness = value
            Keys.onEscapePressed: root.escapePressed()
        }
        Label {
            text: root.formatValue(sharpnessSlider.value)
            color: Material.accent
            font.pixelSize: 11
            Layout.preferredWidth: 30
        }

        Button {
            id: imageTuneButton
            text: root.imageTuneExpanded ? qsTr("Image Tune ▴") : qsTr("Image Tune ▾")
            checkable: true
            checked: root.imageTuneExpanded
            flat: !root.imageTuneExpanded
            implicitHeight: 24
            topPadding: 2
            bottomPadding: 2
            leftPadding: 8
            rightPadding: 8
            font.pixelSize: 11
            font.bold: root.imageTuneExpanded
            Material.background: root.imageTuneExpanded ? Material.accent : undefined
            onToggled: root.imageTuneExpanded = checked
            Keys.onEscapePressed: root.escapePressed()
        }

        Button {
            text: qsTr("Reset")
            flat: true
            implicitHeight: 24
            topPadding: 2
            bottomPadding: 2
            leftPadding: 8
            rightPadding: 8
            font.pixelSize: 11
            onClicked: {
                Chiaki.settings.resetColorAdjustments();
                Chiaki.window.showToast(qsTr("Color and image tune reset"));
            }
            Keys.onEscapePressed: root.escapePressed()
        }
    }
}

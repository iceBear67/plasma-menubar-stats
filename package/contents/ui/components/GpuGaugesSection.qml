import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

ColumnLayout {
    id: root

    required property var backend
    required property var theme
    property string temperatureUnit: "C"

    function formatTemp(tempC) {
        const v = (temperatureUnit === "F") ? (tempC * 9.0 / 5.0 + 32.0) : tempC;
        return Math.round(v) + "°";
    }

    spacing: theme.smallSpacing + 2

    RowLayout {
        Layout.fillWidth: true

        QQC2.Label {
            objectName: "gpuHeaderLabel"
            text: "GPU"
            color: root.theme.accentColor
            font.bold: true
            font.pixelSize: 11
        }

        Item { Layout.fillWidth: true }

        QQC2.Label {
            objectName: "gpuNameLabel"
            text: (root.backend && root.backend.hasGpu) ? root.backend.gpuName : "Unavailable"
            color: (root.backend && root.backend.hasGpu) ? root.theme.textColor : root.theme.mutedTextColor
            font.pixelSize: 11
            elide: Text.ElideRight
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: root.theme.smallSpacing + 2

        CircularGauge {
            objectName: "gpuUtilGauge"
            Layout.fillWidth: true
            implicitWidth: 54
            implicitHeight: 54
            strokeWidth: 4.0
            arcColor: root.theme.accentColor
            trackColor: root.theme.trackColor
            primaryTextColor: root.theme.textColor
            secondaryTextColor: root.theme.mutedTextColor
            value: (root.backend && root.backend.hasGpuUtil) ? (root.backend.gpuUtilPercent / 100.0) : 0.0
            primaryText: (root.backend && root.backend.hasGpuUtil) ? (Math.round(root.backend.gpuUtilPercent) + "%") : "—"
            secondaryText: "GPU"
        }

        CircularGauge {
            objectName: "gpuMemGauge"
            Layout.fillWidth: true
            implicitWidth: 54
            implicitHeight: 54
            strokeWidth: 4.0
            arcColor: root.theme.accentColor
            trackColor: root.theme.trackColor
            primaryTextColor: root.theme.textColor
            secondaryTextColor: root.theme.mutedTextColor
            value: (root.backend && root.backend.hasGpuMem) ? (root.backend.gpuMemPercent / 100.0) : 0.0
            primaryText: (root.backend && root.backend.hasGpuMem) ? (Math.round(root.backend.gpuMemPercent) + "%") : "—"
            secondaryText: "MEM"
        }

        CircularGauge {
            objectName: "gpuTempGauge"
            Layout.fillWidth: true
            implicitWidth: 54
            implicitHeight: 54
            strokeWidth: 4.0
            arcColor: root.theme.accentColor
            trackColor: root.theme.trackColor
            primaryTextColor: root.theme.textColor
            secondaryTextColor: root.theme.mutedTextColor
            value: (root.backend && root.backend.hasGpuTemp) ? Math.max(0.0, Math.min(1.0, root.backend.gpuTempC / 100.0)) : 0.0
            primaryText: (root.backend && root.backend.hasGpuTemp) ? root.formatTemp(root.backend.gpuTempC) : "—"
            secondaryText: "TMP"
        }

        CircularGauge {
            objectName: "gpuClockGauge"
            Layout.fillWidth: true
            implicitWidth: 54
            implicitHeight: 54
            strokeWidth: 4.0
            arcColor: root.theme.accentColor
            trackColor: root.theme.trackColor
            primaryTextColor: root.theme.textColor
            secondaryTextColor: root.theme.mutedTextColor
            value: (root.backend && root.backend.hasGpuClock && root.backend.gpuMaxClockGHz > 0)
                ? (root.backend.gpuClockGHz / root.backend.gpuMaxClockGHz)
                : 0.0
            primaryText: (root.backend && root.backend.hasGpuClock) ? root.backend.gpuClockGHz.toFixed(2) : "—"
            secondaryText: "GHZ"
        }
    }
}

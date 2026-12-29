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

    readonly property string headerMetaText: {
        const parts = [];
        if (backend && backend.hasCpuFreq) {
            parts.push(backend.cpuFreqGHz.toFixed(2) + " GHz");
        }
        if (backend && backend.hasCpuTemp) {
            parts.push(formatTemp(backend.cpuTempC));
        }
        return parts.join(", ");
    }

    spacing: theme.smallSpacing + 2

    RowLayout {
        Layout.fillWidth: true

        QQC2.Label {
            objectName: "cpuHeaderLabel"
            text: "CPU"
            color: root.theme.accentColor
            font.bold: true
            font.pixelSize: 11
        }

        Item { Layout.fillWidth: true }

        QQC2.Label {
            objectName: "cpuHeaderMeta"
            text: root.headerMetaText
            color: root.theme.textColor
            font.pixelSize: 11
            visible: text.length > 0
        }
    }

    Item {
        id: chartArea
        objectName: "cpuHistoryChart"
        Layout.fillWidth: true
        implicitHeight: 68

        readonly property var samples: (root.backend && root.backend.cpuHistory) ? root.backend.cpuHistory : []
        readonly property int sampleCount: samples.length
        readonly property real barGap: 1.0
        readonly property real barWidth: sampleCount > 0
            ? Math.max(1.0, (width - barGap * Math.max(0, sampleCount - 1)) / sampleCount)
            : 2.0

        Repeater {
            model: chartArea.samples

            Item {
                required property var modelData
                required property int index

                readonly property real userRatio: Math.max(0.0, Math.min(1.0, (modelData.user || 0.0) / 100.0))
                readonly property real sysRatio: Math.max(0.0, Math.min(1.0 - userRatio, (modelData.system || 0.0) / 100.0))
                readonly property real userH: Math.round(userRatio * chartArea.height)
                readonly property real sysH: Math.round(sysRatio * chartArea.height)

                x: index * (chartArea.barWidth + chartArea.barGap)
                y: 0
                width: chartArea.barWidth
                height: chartArea.height

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: parent.userH
                    color: root.theme.accentColor
                    visible: height > 0
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    y: Math.max(0, parent.height - parent.userH - parent.sysH)
                    height: parent.sysH
                    color: root.theme.secondaryAccentColor
                    visible: height > 0
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: root.theme.largeSpacing * 1.5

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Rectangle {
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: root.theme.accentColor
            }

            QQC2.Label {
                text: "User"
                color: root.theme.mutedTextColor
                font.pixelSize: 11
            }

            Item { Layout.fillWidth: true }

            QQC2.Label {
                objectName: "cpuUserPercentLabel"
                text: Math.round(root.backend ? root.backend.cpuUserPercent : 0) + "%"
                color: root.theme.textColor
                font.pixelSize: 11
                font.weight: Font.Medium
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Rectangle {
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: root.theme.secondaryAccentColor
            }

            QQC2.Label {
                text: "System"
                color: root.theme.mutedTextColor
                font.pixelSize: 11
            }

            Item { Layout.fillWidth: true }

            QQC2.Label {
                objectName: "cpuSystemPercentLabel"
                text: Math.round(root.backend ? root.backend.cpuSystemPercent : 0) + "%"
                color: root.theme.textColor
                font.pixelSize: 11
                font.weight: Font.Medium
            }
        }
    }
}

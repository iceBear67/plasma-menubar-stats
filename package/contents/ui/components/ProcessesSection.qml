import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

ColumnLayout {
    id: root

    required property var backend
    required property var theme

    readonly property var processes: (backend && backend.topProcesses) ? backend.topProcesses : []

    function formatCpuPercent(val) {
        const rounded = Math.round(val * 10.0) / 10.0;
        if (Math.abs(rounded - Math.round(rounded)) < 0.05) {
            return Math.round(rounded) + "%";
        }
        return rounded.toFixed(1) + "%";
    }

    spacing: theme.smallSpacing

    QQC2.Label {
        objectName: "processesHeaderLabel"
        text: "PROCESSES"
        color: root.theme.accentColor
        font.bold: true
        font.pixelSize: 11
    }

    QQC2.Label {
        visible: root.processes.length === 0
        text: "Sampling…"
        color: root.theme.mutedTextColor
        font.pixelSize: 11
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        visible: root.processes.length > 0

        Repeater {
            id: processRepeater
            objectName: "processRowsRepeater"
            model: root.processes

            ColumnLayout {
                required property var modelData
                required property int index

                Layout.fillWidth: true
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 1
                    color: root.theme.separatorColor
                    visible: index > 0
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 3
                    Layout.bottomMargin: 3
                    spacing: 6

                    Image {
                        Layout.preferredWidth: 15
                        Layout.preferredHeight: 15
                        sourceSize: Qt.size(16, 16)
                        smooth: true
                        source: "image://themeicon/" + encodeURIComponent(modelData.iconName || "application-x-executable")
                    }

                    QQC2.Label {
                        text: modelData.name || ""
                        color: root.theme.textColor
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    QQC2.Label {
                        text: root.formatCpuPercent(modelData.cpuPercent || 0.0)
                        color: root.theme.textColor
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }
                }
            }
        }
    }
}

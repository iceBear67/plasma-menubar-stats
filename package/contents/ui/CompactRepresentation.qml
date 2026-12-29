import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

Item {
    id: root

    required property var backend
    property var theme: defaultTheme
    property bool showGpuInPanel: true
    property bool verticalPanel: false

    signal toggleRequested()

    SystemPalette {
        id: sysPal
        colorGroup: SystemPalette.Active
    }

    QtObject {
        id: defaultTheme
        readonly property color accentColor: sysPal.highlight
        readonly property color secondaryAccentColor: "#da4453"
        readonly property color textColor: sysPal.windowText
        readonly property color mutedTextColor: Qt.rgba(sysPal.windowText.r, sysPal.windowText.g, sysPal.windowText.b, 0.65)
        readonly property color separatorColor: Qt.rgba(sysPal.windowText.r, sysPal.windowText.g, sysPal.windowText.b, 0.14)
        readonly property color trackColor: Qt.rgba(sysPal.windowText.r, sysPal.windowText.g, sysPal.windowText.b, 0.14)
        readonly property real smallSpacing: 4
        readonly property real largeSpacing: 8
    }

    readonly property bool gpuColumnVisible: showGpuInPanel && backend && backend.serviceAvailable && backend.hasGpu

    implicitWidth: contentGrid.implicitWidth + theme.largeSpacing * 2
    implicitHeight: contentGrid.implicitHeight + theme.smallSpacing

    Layout.minimumWidth: implicitWidth
    Layout.preferredWidth: implicitWidth
    Layout.minimumHeight: implicitHeight

    Rectangle {
        anchors.fill: parent
        radius: 4
        color: mouseArea.containsMouse ? root.theme.trackColor : "transparent"
    }

    GridLayout {
        id: contentGrid
        anchors.centerIn: parent
        columns: root.verticalPanel ? 1 : (root.gpuColumnVisible ? 2 : 1)
        columnSpacing: root.theme.largeSpacing + 2
        rowSpacing: root.theme.smallSpacing

        ColumnLayout {
            spacing: 0
            Layout.alignment: Qt.AlignCenter

            QQC2.Label {
                objectName: "compactCpuHeader"
                Layout.alignment: Qt.AlignHCenter
                text: "CPU"
                color: root.theme.mutedTextColor
                font.pixelSize: 9
                font.weight: Font.Medium
            }

            QQC2.Label {
                objectName: "compactCpuValue"
                Layout.alignment: Qt.AlignHCenter
                text: (root.backend && root.backend.serviceAvailable)
                    ? (Math.round(root.backend.cpuTotalPercent) + "%")
                    : "—"
                color: root.theme.textColor
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
        }

        ColumnLayout {
            visible: root.gpuColumnVisible
            spacing: 0
            Layout.alignment: Qt.AlignCenter

            QQC2.Label {
                objectName: "compactGpuHeader"
                Layout.alignment: Qt.AlignHCenter
                text: "GPU"
                color: root.theme.mutedTextColor
                font.pixelSize: 9
                font.weight: Font.Medium
            }

            QQC2.Label {
                objectName: "compactGpuValue"
                Layout.alignment: Qt.AlignHCenter
                text: (root.backend && root.backend.hasGpuUtil)
                    ? (Math.round(root.backend.gpuUtilPercent) + "%")
                    : "—"
                color: root.theme.textColor
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggleRequested()
    }
}

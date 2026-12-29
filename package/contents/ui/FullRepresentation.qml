import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import "components" as Components

Item {
    id: root

    required property var backend
    property var theme: defaultTheme
    property bool showGpuSection: true
    property string temperatureUnit: "C"

    signal configureRequested()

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
        readonly property color trackColor: Qt.rgba(sysPal.windowText.r, sysPal.windowText.g, sysPal.windowText.b, 0.16)
        readonly property real smallSpacing: 4
        readonly property real largeSpacing: 8
    }

    readonly property bool isAvailable: Boolean(backend && backend.serviceAvailable)

    implicitWidth: 280
    implicitHeight: (isAvailable ? sectionsColumn.implicitHeight : stoppedColumn.implicitHeight) + theme.largeSpacing * 2

    Layout.minimumWidth: 264
    Layout.preferredWidth: 280
    Layout.minimumHeight: implicitHeight
    Layout.preferredHeight: implicitHeight

    ColumnLayout {
        id: stoppedColumn
        objectName: "serviceStoppedBox"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: root.theme.largeSpacing + 2
        spacing: root.theme.smallSpacing + 2
        visible: !root.isAvailable

        QQC2.Label {
            objectName: "serviceStoppedTitle"
            Layout.fillWidth: true
            text: "Monitoring service stopped"
            color: root.theme.secondaryAccentColor
            font.bold: true
            font.pixelSize: 12
        }

        QQC2.Label {
            objectName: "serviceStoppedError"
            Layout.fillWidth: true
            text: (root.backend && root.backend.serviceError.length > 0)
                ? root.backend.serviceError
                : "Unable to read /proc telemetry."
            color: root.theme.mutedTextColor
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }
    }

    ColumnLayout {
        id: sectionsColumn
        objectName: "statsSectionsColumn"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: root.theme.largeSpacing + 2
        spacing: root.theme.largeSpacing + 2
        visible: root.isAvailable

        Components.CpuHistorySection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
            temperatureUnit: root.temperatureUnit
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: root.theme.separatorColor
        }

        Components.CoreRingsSection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: root.theme.separatorColor
        }

        Components.ProcessesSection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: root.theme.separatorColor
            visible: root.showGpuSection
        }

        Components.GpuGaugesSection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
            temperatureUnit: root.temperatureUnit
            visible: root.showGpuSection
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: root.theme.separatorColor
        }

        Components.LoadSection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: root.theme.separatorColor
        }

        Components.UptimeSection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: root.theme.separatorColor
        }

        Components.QuickActionsSection {
            Layout.fillWidth: true
            backend: root.backend
            theme: root.theme
            onConfigureRequested: root.configureRequested()
        }
    }
}

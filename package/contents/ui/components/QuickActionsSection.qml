import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: root

    required property var backend
    required property var theme

    signal configureRequested()

    spacing: theme.smallSpacing

    readonly property var actions: [
        { label: "System Monitor", iconName: "utilities-system-monitor", command: "plasma-systemmonitor", isConfigure: false },
        { label: "Terminal", iconName: "utilities-terminal", command: "konsole", isConfigure: false },
        { label: "Info Center", iconName: "hwinfo", command: "kinfocenter", isConfigure: false },
        { label: "System Settings", iconName: "preferences-system", command: "systemsettings", isConfigure: false },
        { label: "Configure Applet", iconName: "configure", command: "", isConfigure: true }
    ]

    Repeater {
        objectName: "quickActionsRepeater"
        model: root.actions

        QQC2.ToolButton {
            required property var modelData

            Layout.fillWidth: true
            flat: true
            display: QQC2.AbstractButton.IconOnly
            icon.name: modelData.iconName
            icon.width: 18
            icon.height: 18
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: modelData.label
            Accessible.name: modelData.label

            onClicked: {
                if (modelData.isConfigure) {
                    root.configureRequested();
                } else if (root.backend) {
                    root.backend.launchApplication(modelData.command);
                }
            }
        }
    }
}

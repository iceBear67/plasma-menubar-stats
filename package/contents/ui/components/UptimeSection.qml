import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: root

    required property var backend
    required property var theme

    spacing: theme.smallSpacing

    QQC2.Label {
        objectName: "uptimeHeaderLabel"
        text: "UPTIME"
        color: root.theme.accentColor
        font.bold: true
        font.pixelSize: 11
    }

    Item { Layout.fillWidth: true }

    QQC2.Label {
        objectName: "uptimeValueLabel"
        text: (root.backend && root.backend.uptimeText.length > 0) ? root.backend.uptimeText : "—"
        color: root.theme.textColor
        font.pixelSize: 11
        font.weight: Font.Medium
    }
}

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: root

    required property var backend
    required property var theme

    spacing: theme.smallSpacing

    QQC2.Label {
        objectName: "loadHeaderLabel"
        text: "LOAD"
        color: root.theme.accentColor
        font.bold: true
        font.pixelSize: 11
    }

    Item { Layout.fillWidth: true }

    QQC2.Label {
        objectName: "loadValuesLabel"
        text: root.backend
            ? (root.backend.load1.toFixed(2) + "   " + root.backend.load5.toFixed(2) + "   " + root.backend.load15.toFixed(2))
            : "—"
        color: root.theme.textColor
        font.pixelSize: 11
        font.weight: Font.Medium
    }
}

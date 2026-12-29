import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

ColumnLayout {
    id: root

    required property var backend
    required property var theme

    readonly property var entries: (backend && backend.coreEntries) ? backend.coreEntries : []
    readonly property var clusters: (backend && backend.coreClusters) ? backend.coreClusters : []
    readonly property int columnsPerRow: 9
    readonly property int maxVisibleRows: 4
    readonly property real ringSpacing: 4

    function clusterColor(clusterIndex) {
        return clusterIndex === 0 ? theme.secondaryAccentColor : theme.accentColor;
    }

    spacing: theme.smallSpacing + 2

    Flickable {
        id: ringsFlickable
        Layout.fillWidth: true
        readonly property real cellSize: Math.max(18, Math.floor((width - root.ringSpacing * (root.columnsPerRow - 1)) / root.columnsPerRow))
        readonly property real maxHeight: root.maxVisibleRows * cellSize + (root.maxVisibleRows - 1) * root.ringSpacing

        implicitHeight: Math.min(coreGrid.implicitHeight, maxHeight)
        contentWidth: width
        contentHeight: coreGrid.implicitHeight
        clip: true
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        Grid {
            id: coreGrid
            objectName: "coreRingsGrid"
            width: parent.width
            columns: root.columnsPerRow
            rowSpacing: root.ringSpacing
            columnSpacing: root.ringSpacing

            Repeater {
                id: coreRepeater
                objectName: "coreRingsRepeater"
                model: root.entries

                CircularGauge {
                    required property var modelData

                    width: ringsFlickable.cellSize
                    height: ringsFlickable.cellSize
                    value: (modelData.usage || 0.0) / 100.0
                    strokeWidth: 3.0
                    arcColor: root.clusterColor(modelData.clusterIndex || 0)
                    trackColor: root.theme.trackColor
                }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: root.theme.smallSpacing

        Repeater {
            id: clusterRepeater
            objectName: "coreClusterRepeater"
            model: root.clusters

            RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 6

                Rectangle {
                    Layout.preferredWidth: 8
                    Layout.preferredHeight: 8
                    radius: 4
                    color: root.clusterColor(modelData.clusterIndex || 0)
                }

                QQC2.Label {
                    text: modelData.name || ""
                    color: root.theme.mutedTextColor
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                QQC2.Label {
                    text: Math.round(modelData.usage || 0) + "%"
                    color: root.theme.textColor
                    font.pixelSize: 11
                    font.weight: Font.Medium
                }
            }
        }
    }
}

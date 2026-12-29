import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Shapes

Item {
    id: root

    property real value: 0.0 // normalized [0, 1]
    property real strokeWidth: 3.0
    property color arcColor: "#3daee9"
    property color trackColor: Qt.rgba(1, 1, 1, 0.16)
    property color primaryTextColor: "#ffffff"
    property color secondaryTextColor: "#b3b3b3"
    property string primaryText: ""
    property string secondaryText: ""
    property real primaryPixelSize: 12
    property real secondaryPixelSize: 8

    readonly property real clampedValue: Math.max(0.0, Math.min(1.0, isFinite(value) ? value : 0.0))

    implicitWidth: 26
    implicitHeight: 26

    Shape {
        anchors.fill: parent
        asynchronous: false
        layer.enabled: true
        layer.samples: 4

        ShapePath {
            fillColor: "transparent"
            strokeColor: root.trackColor
            strokeWidth: root.strokeWidth
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: root.width / 2
                centerY: root.height / 2
                radiusX: Math.max(1, (Math.min(root.width, root.height) - root.strokeWidth) / 2)
                radiusY: radiusX
                startAngle: -90
                sweepAngle: 360
            }
        }

        ShapePath {
            fillColor: "transparent"
            strokeColor: root.clampedValue > 0.001 ? root.arcColor : "transparent"
            strokeWidth: root.strokeWidth
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: root.width / 2
                centerY: root.height / 2
                radiusX: Math.max(1, (Math.min(root.width, root.height) - root.strokeWidth) / 2)
                radiusY: radiusX
                startAngle: -90
                sweepAngle: root.clampedValue >= 0.999 ? 360 : (360 * root.clampedValue)
            }
        }
    }

    Column {
        anchors.centerIn: parent
        spacing: 1
        visible: root.primaryText.length > 0 || root.secondaryText.length > 0

        QQC2.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.primaryText
            color: root.primaryTextColor
            font.pixelSize: root.primaryPixelSize
            font.weight: Font.DemiBold
            visible: text.length > 0
        }

        QQC2.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.secondaryText
            color: root.secondaryTextColor
            font.pixelSize: root.secondaryPixelSize
            font.weight: Font.Medium
            visible: text.length > 0
        }
    }
}

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

import io.github.icebear67.plasmamenubarstats 1.0

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.DefaultBackground
    Plasmoid.status: statsBackend.serviceAvailable
        ? PlasmaCore.Types.ActiveStatus
        : PlasmaCore.Types.NeedsAttentionStatus

    switchWidth: Kirigami.Units.gridUnit * 12
    switchHeight: Kirigami.Units.gridUnit * 12

    QtObject {
        id: plasmaTheme
        readonly property color accentColor: Kirigami.Theme.highlightColor
        readonly property color secondaryAccentColor: Kirigami.Theme.negativeTextColor
        readonly property color textColor: Kirigami.Theme.textColor
        readonly property color mutedTextColor: Kirigami.Theme.disabledTextColor
        readonly property color separatorColor: Qt.rgba(
            Kirigami.Theme.textColor.r,
            Kirigami.Theme.textColor.g,
            Kirigami.Theme.textColor.b,
            0.14
        )
        readonly property color trackColor: Qt.rgba(
            Kirigami.Theme.textColor.r,
            Kirigami.Theme.textColor.g,
            Kirigami.Theme.textColor.b,
            0.16
        )
        readonly property real smallSpacing: Kirigami.Units.smallSpacing
        readonly property real largeSpacing: Kirigami.Units.largeSpacing
    }

    SystemStatsBackend {
        id: statsBackend
        updateIntervalMs: Plasmoid.configuration.updateIntervalMs
        historyLength: Plasmoid.configuration.historyLength
        collectProcesses: root.expanded || Plasmoid.formFactor === PlasmaCore.Types.Planar
        normalizeProcessCpu: Plasmoid.configuration.normalizeProcessCpu
        gpuDeviceIndex: Plasmoid.configuration.gpuDeviceIndex
    }

    compactRepresentation: CompactRepresentation {
        backend: statsBackend
        theme: plasmaTheme
        showGpuInPanel: Plasmoid.configuration.showGpuInPanel
        verticalPanel: Plasmoid.formFactor === PlasmaCore.Types.Vertical
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        backend: statsBackend
        theme: plasmaTheme
        showGpuSection: Plasmoid.configuration.showGpuSection
        temperatureUnit: Plasmoid.configuration.temperatureUnit
        onConfigureRequested: {
            const action = Plasmoid.internalAction("configure");
            if (action) {
                action.trigger();
            }
        }
    }
}

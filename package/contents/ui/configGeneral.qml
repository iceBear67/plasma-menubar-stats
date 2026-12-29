import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

KCM.SimpleKCM {
    property alias cfg_updateIntervalMs: updateIntervalSpin.value
    property alias cfg_historyLength: historyLengthSpin.value
    property alias cfg_showGpuInPanel: showGpuInPanelCheck.checked
    property alias cfg_showGpuSection: showGpuSectionCheck.checked
    property string cfg_temperatureUnit
    property alias cfg_normalizeProcessCpu: normalizeProcessCpuCheck.checked
    property alias cfg_gpuDeviceIndex: gpuIndexSpin.value

    Kirigami.FormLayout {
        QQC2.SpinBox {
            id: updateIntervalSpin
            Kirigami.FormData.label: i18n("Update interval (ms):")
            from: 250
            to: 10000
            stepSize: 250
        }

        QQC2.SpinBox {
            id: historyLengthSpin
            Kirigami.FormData.label: i18n("CPU history bars:")
            from: 30
            to: 120
            stepSize: 10
        }

        QQC2.ComboBox {
            id: tempUnitCombo
            Kirigami.FormData.label: i18n("Temperature unit:")
            model: ["C", "F"]
            currentIndex: cfg_temperatureUnit === "F" ? 1 : 0
            onActivated: cfg_temperatureUnit = currentText
        }

        QQC2.CheckBox {
            id: showGpuInPanelCheck
            Kirigami.FormData.label: i18n("Panel:")
            text: i18n("Show Intel GPU percentage in panel")
        }

        QQC2.CheckBox {
            id: showGpuSectionCheck
            Kirigami.FormData.label: i18n("Popup:")
            text: i18n("Show Intel GPU gauges section")
        }

        QQC2.CheckBox {
            id: normalizeProcessCpuCheck
            Kirigami.FormData.label: i18n("Processes:")
            text: i18n("Normalize process CPU% to total system capacity")
        }

        QQC2.SpinBox {
            id: gpuIndexSpin
            Kirigami.FormData.label: i18n("Intel GPU index (-1 = auto):")
            from: -1
            to: 16
            stepSize: 1
        }
    }
}

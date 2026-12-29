import QtQuick
import QtTest
import io.github.icebear67.plasmamenubarstats 1.0

Item {
    id: root
    width: 320
    height: 700

    function findChildByObjectName(parentObj, name) {
        if (!parentObj) {
            return null;
        }
        if (parentObj.objectName === name) {
            return parentObj;
        }
        const kids = parentObj.children || [];
        for (let i = 0; i < kids.length; ++i) {
            const found = findChildByObjectName(kids[i], name);
            if (found) {
                return found;
            }
        }
        return null;
    }

    TestCase {
        name: "PlasmaMenubarStatsComponents"
        when: windowShown

        function test_healthy_full_and_compact_views() {
            fixtureSetup.prepareHealthyIntelFixture();

            const backend = Qt.createQmlObject(
                'import io.github.icebear67.plasmamenubarstats 1.0; SystemStatsBackend { running: false; collectProcesses: true }',
                root
            );
            verify(backend !== null);
            backend.refresh();
            fixtureSetup.advanceHealthyIntelFixture();
            backend.refresh();

            verify(backend.serviceAvailable);

            const compactComp = Qt.createComponent(packageUiUrl + "CompactRepresentation.qml");
            compare(compactComp.status, Component.Ready, compactComp.errorString());
            const compact = compactComp.createObject(root, { backend: backend, showGpuInPanel: true });
            verify(compact !== null);

            const compactCpu = findChildByObjectName(compact, "compactCpuValue");
            const compactGpu = findChildByObjectName(compact, "compactGpuValue");
            verify(compactCpu !== null);
            verify(compactGpu !== null);
            compare(compactCpu.text, "100%");
            compare(compactGpu.text, "23%");
            verify(compact.gpuColumnVisible);

            compact.showGpuInPanel = false;
            verify(!compact.gpuColumnVisible);

            const fullComp = Qt.createComponent(packageUiUrl + "FullRepresentation.qml");
            compare(fullComp.status, Component.Ready, fullComp.errorString());
            const full = fullComp.createObject(root, { backend: backend, width: 280 });
            verify(full !== null);
            wait(20);

            verify(findChildByObjectName(full, "statsSectionsColumn").visible);
            verify(!findChildByObjectName(full, "serviceStoppedBox").visible);

            compare(findChildByObjectName(full, "cpuHeaderMeta").text, "4.03 GHz, 85°");
            compare(findChildByObjectName(full, "cpuUserPercentLabel").text, "80%");
            compare(findChildByObjectName(full, "cpuSystemPercentLabel").text, "20%");
            compare(findChildByObjectName(full, "coreRingsRepeater").count, 4);
            compare(findChildByObjectName(full, "coreClusterRepeater").count, 2);
            compare(findChildByObjectName(full, "processRowsRepeater").count, 1);

            compare(findChildByObjectName(full, "gpuNameLabel").text, "Intel i915");
            compare(findChildByObjectName(full, "gpuUtilGauge").primaryText, "23%");
            compare(findChildByObjectName(full, "gpuMemGauge").primaryText, "—");
            compare(findChildByObjectName(full, "gpuTempGauge").primaryText, "77°");
            compare(findChildByObjectName(full, "gpuClockGauge").primaryText, "1.36");

            compare(findChildByObjectName(full, "loadValuesLabel").text, "2.50   1.75   1.10");
            compare(findChildByObjectName(full, "uptimeValueLabel").text, "10 days, 23 hours");
            compare(findChildByObjectName(full, "quickActionsRepeater").count, 5);

            compare(full.implicitWidth, 280);
            verify(full.implicitHeight > 300);

            full.destroy();
            compact.destroy();
            backend.destroy();
        }

        function test_stopped_service_state() {
            fixtureSetup.prepareBrokenProcFixture();

            const backend = Qt.createQmlObject(
                'import io.github.icebear67.plasmamenubarstats 1.0; SystemStatsBackend { running: false }',
                root
            );
            verify(backend !== null);
            backend.refresh();

            verify(!backend.serviceAvailable);
            verify(backend.serviceError.length > 0);

            const compactComp = Qt.createComponent(packageUiUrl + "CompactRepresentation.qml");
            compare(compactComp.status, Component.Ready, compactComp.errorString());
            const compact = compactComp.createObject(root, { backend: backend });
            verify(compact !== null);
            compare(findChildByObjectName(compact, "compactCpuValue").text, "—");
            verify(!compact.gpuColumnVisible);

            const fullComp = Qt.createComponent(packageUiUrl + "FullRepresentation.qml");
            compare(fullComp.status, Component.Ready, fullComp.errorString());
            const full = fullComp.createObject(root, { backend: backend, width: 280 });
            verify(full !== null);
            wait(20);

            verify(findChildByObjectName(full, "serviceStoppedBox").visible);
            verify(!findChildByObjectName(full, "statsSectionsColumn").visible);
            verify(findChildByObjectName(full, "serviceStoppedError").text.length > 0);

            full.destroy();
            compact.destroy();
            backend.destroy();
        }
    }
}

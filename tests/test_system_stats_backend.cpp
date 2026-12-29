#include "SystemStatsBackend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

namespace {

void writeFile(const QString &path, const QByteArray &content)
{
    QFileInfo info(path);
    QVERIFY(QDir().mkpath(info.absolutePath()));
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(path));
    QCOMPARE(f.write(content), content.size());
    f.close();
}

class EnvGuard {
public:
    EnvGuard(const char *procRoot, const char *sysRoot, const char *xdgDataHome = nullptr)
    {
        save("PLASMA_MENUBAR_STATS_PROC_ROOT", procRoot);
        save("PLASMA_MENUBAR_STATS_SYS_ROOT", sysRoot);
        if (xdgDataHome) {
            save("XDG_DATA_HOME", xdgDataHome);
        }
    }

    ~EnvGuard()
    {
        for (const auto &entry : m_saved) {
            if (entry.hadValue) {
                qputenv(entry.key.constData(), entry.oldValue);
            } else {
                qunsetenv(entry.key.constData());
            }
        }
    }

private:
    struct Saved {
        QByteArray key;
        bool hadValue = false;
        QByteArray oldValue;
    };

    void save(const char *key, const char *newValue)
    {
        Saved s;
        s.key = key;
        s.hadValue = qEnvironmentVariableIsSet(key);
        if (s.hadValue) {
            s.oldValue = qgetenv(key);
        }
        m_saved.append(s);
        if (newValue) {
            qputenv(key, newValue);
        } else {
            qunsetenv(key);
        }
    }

    QList<Saved> m_saved;
};

QByteArray makeProcStat(int pid, const QString &comm, quint64 utime, quint64 stime, quint64 startTime)
{
    // Fields after ')': 3=state ... 14=utime(idx 11), 15=stime(idx 12) ... 22=starttime(idx 19)
    QStringList rest;
    rest << "R" << "1" << "1" << "1" << "0" << "-1" << "0"
         << "0" << "0" << "0" << "0"
         << QString::number(utime) << QString::number(stime)
         << "0" << "0" << "20" << "0" << "1" << "0"
         << QString::number(startTime)
         << "0" << "0";
    return QStringLiteral("%1 (%2) %3\n").arg(pid).arg(comm, rest.join(' ')).toUtf8();
}

} // namespace

class TestSystemStatsBackend : public QObject
{
    Q_OBJECT

private slots:
    void testCpuDeltaHistoryFreqTemp();
    void testIntelHybridTopology();
    void testHomogeneousTopologyAndCpuinfoFallback();
    void testTopProcessesNormalizedAndIrix();
    void testIntelI915AndXeGpuProbe();
    void testLoadAndUptimeFormatting();
    void testStopServiceOnUnreadableOrMalformedProc();
    void testLiveHostSmoke();
};

void TestSystemStatsBackend::testCpuDeltaHistoryFreqTemp()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString proc = tmp.filePath("proc");
    const QString sys = tmp.filePath("sys");

    writeFile(proc + "/stat",
        "cpu  1000 0 200 800 0 0 0 0 0 0\n"
        "cpu0 500 0 100 400 0 0 0 0 0 0\n"
        "cpu1 500 0 100 400 0 0 0 0 0 0\n");
    writeFile(proc + "/loadavg", "1.25 0.75 0.50 2/100 42\n");
    writeFile(proc + "/uptime", "946800.00 100.00\n");

    writeFile(sys + "/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", "4100000\n");
    writeFile(sys + "/devices/system/cpu/cpu1/cpufreq/scaling_cur_freq", "3960000\n");
    writeFile(sys + "/class/hwmon/hwmon0/name", "coretemp\n");
    writeFile(sys + "/class/hwmon/hwmon0/temp1_label", "Package id 0\n");
    writeFile(sys + "/class/hwmon/hwmon0/temp1_input", "85000\n");
    writeFile(sys + "/class/hwmon/hwmon0/temp2_label", "Core 0\n");
    writeFile(sys + "/class/hwmon/hwmon0/temp2_input", "79000\n");

    EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData());
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.refresh();

    QVERIFY(backend.serviceAvailable());
    QVERIFY(backend.hasCpuFreq());
    QVERIFY(std::abs(backend.cpuFreqGHz() - 4.03) < 0.01);
    QVERIFY(backend.hasCpuTemp());
    QCOMPARE(backend.cpuTempC(), 85.0);
    QCOMPARE(backend.cpuHistory().size(), 80);

    // Tick 2: dTotal=200 (dUser=120 -> 60%, dSys=40 -> 20%, dIdle=40 -> 20%)
    // cpu0: dTotal=100, dIdle=0 -> 100% busy; cpu1: dTotal=100, dIdle=40 -> 60% busy
    writeFile(proc + "/stat",
        "cpu  1120 0 240 840 0 0 0 0 0 0\n"
        "cpu0 580 0 120 400 0 0 0 0 0 0\n"
        "cpu1 540 0 120 440 0 0 0 0 0 0\n");
    writeFile(proc + "/uptime", "946801.00 100.00\n");
    backend.refresh();

    QVERIFY(std::abs(backend.cpuUserPercent() - 60.0) < 0.01);
    QVERIFY(std::abs(backend.cpuSystemPercent() - 20.0) < 0.01);
    QVERIFY(std::abs(backend.cpuTotalPercent() - 80.0) < 0.01);
    QCOMPARE(backend.cpuHistory().size(), 80);
    const QVariantMap latest = backend.cpuHistory().last().toMap();
    QVERIFY(std::abs(latest.value("user").toDouble() - 60.0) < 0.01);
    QVERIFY(std::abs(latest.value("system").toDouble() - 20.0) < 0.01);

    QCOMPARE(backend.coreEntries().size(), 2);
    QVERIFY(std::abs(backend.coreEntries().at(0).toMap().value("usage").toDouble() - 100.0) < 0.01);
    QVERIFY(std::abs(backend.coreEntries().at(1).toMap().value("usage").toDouble() - 60.0) < 0.01);
}

void TestSystemStatsBackend::testIntelHybridTopology()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString proc = tmp.filePath("proc");
    const QString sys = tmp.filePath("sys");

    writeFile(proc + "/stat",
        "cpu  1000 0 0 1000 0 0 0 0 0 0\n"
        "cpu0 250 0 0 250 0 0 0 0 0 0\n"
        "cpu1 250 0 0 250 0 0 0 0 0 0\n"
        "cpu2 250 0 0 250 0 0 0 0 0 0\n"
        "cpu3 250 0 0 250 0 0 0 0 0 0\n");
    writeFile(proc + "/loadavg", "0.50 0.40 0.30 1/50 10\n");
    writeFile(proc + "/uptime", "3600.00 0.00\n");

    writeFile(sys + "/devices/cpu_core/cpus", "0-1\n");
    writeFile(sys + "/devices/cpu_atom/cpus", "2-3\n");

    EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData());
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.refresh();

    // P-cores (0,1) at 100%, E-cores (2,3) at 50%
    writeFile(proc + "/stat",
        "cpu  1300 0 0 1100 0 0 0 0 0 0\n"
        "cpu0 350 0 0 250 0 0 0 0 0 0\n"
        "cpu1 350 0 0 250 0 0 0 0 0 0\n"
        "cpu2 300 0 0 300 0 0 0 0 0 0\n"
        "cpu3 300 0 0 300 0 0 0 0 0 0\n");
    backend.refresh();

    QCOMPARE(backend.coreClusters().size(), 2);
    const QVariantMap c0 = backend.coreClusters().at(0).toMap();
    const QVariantMap c1 = backend.coreClusters().at(1).toMap();
    QCOMPARE(c0.value("name").toString(), QStringLiteral("Performance Cores"));
    QVERIFY(std::abs(c0.value("usage").toDouble() - 100.0) < 0.01);
    QCOMPARE(c1.value("name").toString(), QStringLiteral("Efficiency Cores"));
    QVERIFY(std::abs(c1.value("usage").toDouble() - 50.0) < 0.01);

    QCOMPARE(backend.coreEntries().size(), 4);
    QCOMPARE(backend.coreEntries().at(0).toMap().value("clusterIndex").toInt(), 0);
    QCOMPARE(backend.coreEntries().at(1).toMap().value("clusterIndex").toInt(), 0);
    QCOMPARE(backend.coreEntries().at(2).toMap().value("clusterIndex").toInt(), 1);
    QCOMPARE(backend.coreEntries().at(3).toMap().value("clusterIndex").toInt(), 1);
}

void TestSystemStatsBackend::testHomogeneousTopologyAndCpuinfoFallback()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString proc = tmp.filePath("proc");
    const QString sys = tmp.filePath("sys");

    writeFile(proc + "/stat",
        "cpu  100 0 0 100 0 0 0 0 0 0\n"
        "cpu0 50 0 0 50 0 0 0 0 0 0\n"
        "cpu1 50 0 0 50 0 0 0 0 0 0\n");
    writeFile(proc + "/loadavg", "0.10 0.20 0.30 1/20 5\n");
    writeFile(proc + "/uptime", "120.00 0.00\n");
    writeFile(proc + "/cpuinfo", "processor : 0\ncpu MHz : 2400.000\nprocessor : 1\ncpu MHz : 2600.000\n");

    EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData());
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.refresh();

    QCOMPARE(backend.coreClusters().size(), 1);
    QCOMPARE(backend.coreClusters().at(0).toMap().value("name").toString(), QStringLiteral("CPU Cores"));
    QVERIFY(backend.hasCpuFreq());
    QVERIFY(std::abs(backend.cpuFreqGHz() - 2.50) < 0.01);
    QVERIFY(!backend.hasCpuTemp());
    QVERIFY(!backend.hasGpu());
}

void TestSystemStatsBackend::testTopProcessesNormalizedAndIrix()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString proc = tmp.filePath("proc");
    const QString sys = tmp.filePath("sys");
    const QString xdg = tmp.filePath("xdg");

    writeFile(xdg + "/applications/org.kde.konsole.desktop",
        "[Desktop Entry]\nName=Konsole\nExec=/usr/bin/konsole %u\nIcon=utilities-terminal\n");

    writeFile(proc + "/stat",
        "cpu  1000 0 0 1000 0 0 0 0 0 0\n"
        "cpu0 500 0 0 500 0 0 0 0 0 0\n"
        "cpu1 500 0 0 500 0 0 0 0 0 0\n");
    writeFile(proc + "/loadavg", "1.00 1.00 1.00 1/10 99\n");
    writeFile(proc + "/uptime", "500.00 0.00\n");

    writeFile(proc + "/101/stat", makeProcStat(101, "konsole", 10, 0, 1000));
    writeFile(proc + "/102/stat", makeProcStat(102, "Web Content (1)", 20, 5, 1001));
    writeFile(proc + "/103/stat", makeProcStat(103, "cmake", 5, 5, 1002));
    writeFile(proc + "/104/stat", makeProcStat(104, "short-lived", 1, 0, 1003));

    EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData(), xdg.toUtf8().constData());
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.setCollectProcesses(true);
    backend.setNormalizeProcessCpu(true);
    backend.refresh();

    // Tick 2: dTotalAll = 200 across 2 cores
    // pid 102 ("Web Content (1)"): dProc = 80 -> 40% normalized (80% Irix)
    // pid 101 ("konsole"): dProc = 40 -> 20% normalized (40% Irix)
    // pid 103 ("cmake"): dProc = 20 -> 10% normalized (20% Irix)
    // pid 104 removed (short-lived exit race)
    QDir(proc + "/104").removeRecursively();
    writeFile(proc + "/stat",
        "cpu  1140 0 0 1060 0 0 0 0 0 0\n"
        "cpu0 570 0 0 530 0 0 0 0 0 0\n"
        "cpu1 570 0 0 530 0 0 0 0 0 0\n");
    writeFile(proc + "/101/stat", makeProcStat(101, "konsole", 50, 0, 1000));
    writeFile(proc + "/102/stat", makeProcStat(102, "Web Content (1)", 85, 20, 1001));
    writeFile(proc + "/103/stat", makeProcStat(103, "cmake", 20, 10, 1002));
    backend.refresh();

    QCOMPARE(backend.topProcesses().size(), 3);
    const QVariantMap p0 = backend.topProcesses().at(0).toMap();
    const QVariantMap p1 = backend.topProcesses().at(1).toMap();
    const QVariantMap p2 = backend.topProcesses().at(2).toMap();

    QCOMPARE(p0.value("name").toString(), QStringLiteral("Web Content (1)"));
    QVERIFY(std::abs(p0.value("cpuPercent").toDouble() - 40.0) < 0.01);
    QCOMPARE(p1.value("name").toString(), QStringLiteral("konsole"));
    QVERIFY(std::abs(p1.value("cpuPercent").toDouble() - 20.0) < 0.01);
    QCOMPARE(p1.value("iconName").toString(), QStringLiteral("utilities-terminal"));
    QCOMPARE(p2.value("name").toString(), QStringLiteral("cmake"));
    QVERIFY(std::abs(p2.value("cpuPercent").toDouble() - 10.0) < 0.01);

    // Tick 3: switch to Irix mode (unnormalized per-core %)
    backend.setNormalizeProcessCpu(false);
    writeFile(proc + "/stat",
        "cpu  1240 0 0 1160 0 0 0 0 0 0\n"
        "cpu0 620 0 0 580 0 0 0 0 0 0\n"
        "cpu1 620 0 0 580 0 0 0 0 0 0\n");
    writeFile(proc + "/101/stat", makeProcStat(101, "konsole", 100, 0, 1000)); // dProc=50 / 200 * 2 cores = 50%
    writeFile(proc + "/102/stat", makeProcStat(102, "Web Content (1)", 85, 20, 1001));
    writeFile(proc + "/103/stat", makeProcStat(103, "cmake", 20, 10, 1002));
    backend.refresh();

    QCOMPARE(backend.topProcesses().at(0).toMap().value("name").toString(), QStringLiteral("konsole"));
    QVERIFY(std::abs(backend.topProcesses().at(0).toMap().value("cpuPercent").toDouble() - 50.0) < 0.01);
}

void TestSystemStatsBackend::testIntelI915AndXeGpuProbe()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString proc = tmp.filePath("proc");
    const QString sys = tmp.filePath("sys");

    writeFile(proc + "/stat", "cpu  100 0 0 100 0 0 0 0 0 0\ncpu0 100 0 0 100 0 0 0 0 0 0\n");
    writeFile(proc + "/loadavg", "0.20 0.15 0.10 1/10 5\n");
    writeFile(proc + "/uptime", "100.00 0.00\n");

    // Non-Intel card0 should be ignored completely
    writeFile(sys + "/class/drm/card0/device/vendor", "0x10de\n");

    // card1: Intel i915 with discrete VRAM, hwmon temp, rc6 residency, and rps clock
    writeFile(sys + "/class/drm/card1/device/vendor", "0x8086\n");
    writeFile(sys + "/class/drm/card1/device/uevent", "DRIVER=i915\nPCI_ID=8086:56A0\n");
    writeFile(sys + "/class/drm/card1/gt/gt0/rc6_residency_ms", "5000\n");
    writeFile(sys + "/class/drm/card1/gt/gt0/rps_act_freq_mhz", "1360\n");
    writeFile(sys + "/class/drm/card1/gt/gt0/rps_max_freq_mhz", "2400\n");
    writeFile(sys + "/class/drm/card1/device/hwmon/hwmon3/temp1_input", "77000\n");
    writeFile(sys + "/class/drm/card1/device/mem_info_vram_used", "320000000\n");
    writeFile(sys + "/class/drm/card1/device/mem_info_vram_total", "1000000000\n");

    // card2: Intel xe integrated GPU (no VRAM, no hwmon temp)
    writeFile(sys + "/class/drm/card2/device/vendor", "0x8086\n");
    writeFile(sys + "/class/drm/card2/device/uevent", "DRIVER=xe\nPCI_ID=8086:7D55\n");
    writeFile(sys + "/class/drm/card2/device/tile0/gt0/gtidle/idle_residency_ms", "2000\n");
    writeFile(sys + "/class/drm/card2/device/tile0/gt0/freq0/act_freq", "900\n");
    writeFile(sys + "/class/drm/card2/device/tile0/gt0/freq0/max_freq", "1800\n");

    EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData());
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.refresh();

    QCOMPARE(backend.availableGpus().size(), 2);
    QVERIFY(backend.hasGpu());
    QCOMPARE(backend.gpuName(), QStringLiteral("Intel i915"));
    QVERIFY(!backend.hasGpuUtil()); // first tick only captures RC6 baseline
    QVERIFY(backend.hasGpuMem());
    QVERIFY(std::abs(backend.gpuMemPercent() - 32.0) < 0.01);
    QVERIFY(backend.hasGpuTemp());
    QCOMPARE(backend.gpuTempC(), 77.0);
    QVERIFY(backend.hasGpuClock());
    QVERIFY(std::abs(backend.gpuClockGHz() - 1.36) < 0.001);
    QVERIFY(std::abs(backend.gpuMaxClockGHz() - 2.40) < 0.001);

    // Tick 2 (+1000ms uptime, +770ms rc6 idle -> 23% GPU active)
    writeFile(proc + "/uptime", "101.00 0.00\n");
    writeFile(sys + "/class/drm/card1/gt/gt0/rc6_residency_ms", "5770\n");
    backend.refresh();

    QVERIFY(backend.hasGpuUtil());
    QVERIFY(std::abs(backend.gpuUtilPercent() - 23.0) < 0.01);

    // Switch to card2 (Intel Xe iGPU)
    backend.setGpuDeviceIndex(1);
    backend.refresh(); // baseline for card2
    QCOMPARE(backend.gpuName(), QStringLiteral("Intel Xe"));
    QVERIFY(!backend.hasGpuMem());
    QVERIFY(!backend.hasGpuTemp());
    QVERIFY(backend.hasGpuClock());
    QVERIFY(std::abs(backend.gpuClockGHz() - 0.90) < 0.001);

    writeFile(proc + "/uptime", "102.00 0.00\n");
    writeFile(sys + "/class/drm/card2/device/tile0/gt0/gtidle/idle_residency_ms", "2400\n"); // 400ms idle / 1000ms -> 60% active
    backend.refresh();

    QVERIFY(backend.hasGpuUtil());
    QVERIFY(std::abs(backend.gpuUtilPercent() - 60.0) < 0.01);
}

void TestSystemStatsBackend::testLoadAndUptimeFormatting()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString proc = tmp.filePath("proc");
    const QString sys = tmp.filePath("sys");

    writeFile(proc + "/stat", "cpu  10 0 0 10 0 0 0 0 0 0\ncpu0 10 0 0 10 0 0 0 0 0 0\n");
    writeFile(proc + "/loadavg", "165.14 109.56 60.45 12/800 5000\n");
    writeFile(proc + "/uptime", "946800.00 0.00\n"); // 10 days, 23 hours

    EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData());
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.refresh();

    QVERIFY(std::abs(backend.load1() - 165.14) < 0.001);
    QVERIFY(std::abs(backend.load5() - 109.56) < 0.001);
    QVERIFY(std::abs(backend.load15() - 60.45) < 0.001);
    QCOMPARE(backend.uptimeText(), QStringLiteral("10 days, 23 hours"));

    writeFile(proc + "/uptime", "7500.00 0.00\n"); // 2 hours, 5 mins
    backend.refresh();
    QCOMPARE(backend.uptimeText(), QStringLiteral("2 hours, 5 mins"));

    writeFile(proc + "/uptime", "30.00 0.00\n"); // < 1 min
    backend.refresh();
    QCOMPARE(backend.uptimeText(), QStringLiteral("< 1 min"));
}

void TestSystemStatsBackend::testStopServiceOnUnreadableOrMalformedProc()
{
    // Case 1: missing /proc/stat
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString missingProc = tmp.filePath("nonexistent-proc");
        const QString sys = tmp.filePath("sys");

        EnvGuard guard(missingProc.toUtf8().constData(), sys.toUtf8().constData());
        SystemStatsBackend backend;
        QSignalSpy availSpy(&backend, &SystemStatsBackend::serviceAvailableChanged);
        backend.refresh();

        QVERIFY(!backend.serviceAvailable());
        QVERIFY(!backend.running());
        QVERIFY(!backend.serviceError().isEmpty());
        QCOMPARE(availSpy.count(), 1);

        // Attempting to restart while stopped must remain stopped
        backend.setRunning(true);
        QVERIFY(!backend.running());
        backend.refresh();
        QVERIFY(!backend.serviceAvailable());
    }

    // Case 2: malformed /proc/loadavg after healthy first tick clears stale state
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString proc = tmp.filePath("proc");
        const QString sys = tmp.filePath("sys");

        writeFile(proc + "/stat", "cpu  100 0 0 100 0 0 0 0 0 0\ncpu0 100 0 0 100 0 0 0 0 0 0\n");
        writeFile(proc + "/loadavg", "1.00 2.00 3.00 1/10 10\n");
        writeFile(proc + "/uptime", "1000.00 0.00\n");

        EnvGuard guard(proc.toUtf8().constData(), sys.toUtf8().constData());
        SystemStatsBackend backend;
        backend.setRunning(false);
        backend.refresh();
        QVERIFY(backend.serviceAvailable());
        QCOMPARE(backend.coreEntries().size(), 1);

        writeFile(proc + "/loadavg", "corrupted\n");
        backend.refresh();
        QVERIFY(!backend.serviceAvailable());
        QVERIFY(!backend.serviceError().isEmpty());
        QVERIFY(backend.coreEntries().isEmpty());
        QVERIFY(backend.cpuHistory().isEmpty());
        QVERIFY(backend.uptimeText().isEmpty());
    }
}

void TestSystemStatsBackend::testLiveHostSmoke()
{
    EnvGuard guard("/proc", "/sys");
    SystemStatsBackend backend;
    backend.setRunning(false);
    backend.setCollectProcesses(true);
    backend.refresh();

    QVERIFY2(backend.serviceAvailable(), qPrintable(backend.serviceError()));
    QVERIFY(backend.coreEntries().size() >= 1);
    QVERIFY(backend.uptimeSeconds() > 0.0);
    QVERIFY(!backend.uptimeText().isEmpty());
    QCOMPARE(backend.cpuHistory().size(), 80);
}

QTEST_MAIN(TestSystemStatsBackend)
#include "test_system_stats_backend.moc"

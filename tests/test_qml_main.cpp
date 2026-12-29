#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlContext>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QUrl>
#include <QtQuickTest>

namespace {

bool writeFixtureFile(const QString &path, const QByteArray &content)
{
    QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath())) {
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return f.write(content) == content.size();
}

} // namespace

class FixtureSetup : public QObject
{
    Q_OBJECT

public:
    Q_INVOKABLE void prepareHealthyIntelFixture()
    {
        m_tmpDir = std::make_unique<QTemporaryDir>();
        const QString proc = m_tmpDir->filePath("proc");
        const QString sys = m_tmpDir->filePath("sys");

        writeFixtureFile(proc + "/stat",
            "cpu  1000 0 200 800 0 0 0 0 0 0\n"
            "cpu0 250 0 50 200 0 0 0 0 0 0\n"
            "cpu1 250 0 50 200 0 0 0 0 0 0\n"
            "cpu2 250 0 50 200 0 0 0 0 0 0\n"
            "cpu3 250 0 50 200 0 0 0 0 0 0\n");
        writeFixtureFile(proc + "/loadavg", "2.50 1.75 1.10 3/120 500\n");
        writeFixtureFile(proc + "/uptime", "946800.00 0.00\n");
        writeFixtureFile(proc + "/42/stat",
            "42 (cmake) R 1 1 1 0 -1 0 0 0 0 0 100 20 0 0 20 0 1 0 1000 0 0\n");

        writeFixtureFile(sys + "/devices/cpu_core/cpus", "0-1\n");
        writeFixtureFile(sys + "/devices/cpu_atom/cpus", "2-3\n");
        for (int i = 0; i < 4; ++i) {
            writeFixtureFile(QStringLiteral("%1/devices/system/cpu/cpu%2/cpufreq/scaling_cur_freq").arg(sys).arg(i),
                             "4030000\n");
        }
        writeFixtureFile(sys + "/class/hwmon/hwmon0/name", "coretemp\n");
        writeFixtureFile(sys + "/class/hwmon/hwmon0/temp1_label", "Package id 0\n");
        writeFixtureFile(sys + "/class/hwmon/hwmon0/temp1_input", "85000\n");

        // Intel i915 iGPU (no VRAM, with RC6 residency, clock, and temp)
        writeFixtureFile(sys + "/class/drm/card0/device/vendor", "0x8086\n");
        writeFixtureFile(sys + "/class/drm/card0/device/uevent", "DRIVER=i915\n");
        writeFixtureFile(sys + "/class/drm/card0/gt/gt0/rc6_residency_ms", "5000\n");
        writeFixtureFile(sys + "/class/drm/card0/gt/gt0/rps_act_freq_mhz", "1360\n");
        writeFixtureFile(sys + "/class/drm/card0/gt/gt0/rps_max_freq_mhz", "2400\n");
        writeFixtureFile(sys + "/class/drm/card0/device/hwmon/hwmon1/temp1_input", "77000\n");

        qputenv("PLASMA_MENUBAR_STATS_PROC_ROOT", proc.toUtf8());
        qputenv("PLASMA_MENUBAR_STATS_SYS_ROOT", sys.toUtf8());
    }

    Q_INVOKABLE void advanceHealthyIntelFixture()
    {
        if (!m_tmpDir) {
            return;
        }
        const QString proc = m_tmpDir->filePath("proc");
        const QString sys = m_tmpDir->filePath("sys");

        // Total d=400: dUser=320 (80%), dSys=80 (20%)
        writeFixtureFile(proc + "/stat",
            "cpu  1320 0 280 800 0 0 0 0 0 0\n"
            "cpu0 330 0 70 200 0 0 0 0 0 0\n"
            "cpu1 330 0 70 200 0 0 0 0 0 0\n"
            "cpu2 330 0 70 200 0 0 0 0 0 0\n"
            "cpu3 330 0 70 200 0 0 0 0 0 0\n");
        writeFixtureFile(proc + "/uptime", "946801.00 0.00\n");
        writeFixtureFile(proc + "/42/stat",
            "42 (cmake) R 1 1 1 0 -1 0 0 0 0 0 160 40 0 0 20 0 1 0 1000 0 0\n");
        // +770ms idle over +1000ms -> 23% GPU util
        writeFixtureFile(sys + "/class/drm/card0/gt/gt0/rc6_residency_ms", "5770\n");
    }

    Q_INVOKABLE void prepareBrokenProcFixture()
    {
        m_tmpDir = std::make_unique<QTemporaryDir>();
        const QString missingProc = m_tmpDir->filePath("missing-proc");
        const QString sys = m_tmpDir->filePath("sys");
        qputenv("PLASMA_MENUBAR_STATS_PROC_ROOT", missingProc.toUtf8());
        qputenv("PLASMA_MENUBAR_STATS_SYS_ROOT", sys.toUtf8());
    }

private:
    std::unique_ptr<QTemporaryDir> m_tmpDir;
};

class TestSetup : public QObject
{
    Q_OBJECT

public slots:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        engine->addImportPath(QStringLiteral(QML_IMPORT_BUILD_DIR));
        engine->rootContext()->setContextProperty(
            QStringLiteral("packageUiUrl"),
            QUrl::fromLocalFile(QStringLiteral(PACKAGE_UI_DIR) + QStringLiteral("/")));
        engine->rootContext()->setContextProperty(QStringLiteral("fixtureSetup"), &m_fixture);
    }

private:
    FixtureSetup m_fixture;
};

QUICK_TEST_MAIN_WITH_SETUP(qml_components, TestSetup)
#include "test_qml_main.moc"

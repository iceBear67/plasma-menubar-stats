#pragma once

#include "IntelGpuProbe.h"

#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QQmlParserStatus>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVector>

class SystemStatsBackend : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT

    Q_PROPERTY(int updateIntervalMs READ updateIntervalMs WRITE setUpdateIntervalMs NOTIFY updateIntervalMsChanged)
    Q_PROPERTY(int historyLength READ historyLength WRITE setHistoryLength NOTIFY historyLengthChanged)
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(bool serviceAvailable READ serviceAvailable NOTIFY serviceAvailableChanged)
    Q_PROPERTY(QString serviceError READ serviceError NOTIFY serviceErrorChanged)
    Q_PROPERTY(bool collectProcesses READ collectProcesses WRITE setCollectProcesses NOTIFY collectProcessesChanged)
    Q_PROPERTY(bool normalizeProcessCpu READ normalizeProcessCpu WRITE setNormalizeProcessCpu NOTIFY normalizeProcessCpuChanged)
    Q_PROPERTY(int gpuDeviceIndex READ gpuDeviceIndex WRITE setGpuDeviceIndex NOTIFY gpuDeviceIndexChanged)

    Q_PROPERTY(double cpuUserPercent READ cpuUserPercent NOTIFY statsChanged)
    Q_PROPERTY(double cpuSystemPercent READ cpuSystemPercent NOTIFY statsChanged)
    Q_PROPERTY(double cpuTotalPercent READ cpuTotalPercent NOTIFY statsChanged)
    Q_PROPERTY(bool hasCpuFreq READ hasCpuFreq NOTIFY statsChanged)
    Q_PROPERTY(double cpuFreqGHz READ cpuFreqGHz NOTIFY statsChanged)
    Q_PROPERTY(bool hasCpuTemp READ hasCpuTemp NOTIFY statsChanged)
    Q_PROPERTY(double cpuTempC READ cpuTempC NOTIFY statsChanged)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY statsChanged)
    Q_PROPERTY(QVariantList coreEntries READ coreEntries NOTIFY statsChanged)
    Q_PROPERTY(QVariantList coreClusters READ coreClusters NOTIFY statsChanged)

    Q_PROPERTY(QVariantList topProcesses READ topProcesses NOTIFY statsChanged)

    Q_PROPERTY(QStringList availableGpus READ availableGpus NOTIFY statsChanged)
    Q_PROPERTY(bool hasGpu READ hasGpu NOTIFY statsChanged)
    Q_PROPERTY(QString gpuName READ gpuName NOTIFY statsChanged)
    Q_PROPERTY(bool hasGpuUtil READ hasGpuUtil NOTIFY statsChanged)
    Q_PROPERTY(double gpuUtilPercent READ gpuUtilPercent NOTIFY statsChanged)
    Q_PROPERTY(bool hasGpuMem READ hasGpuMem NOTIFY statsChanged)
    Q_PROPERTY(double gpuMemPercent READ gpuMemPercent NOTIFY statsChanged)
    Q_PROPERTY(bool hasGpuTemp READ hasGpuTemp NOTIFY statsChanged)
    Q_PROPERTY(double gpuTempC READ gpuTempC NOTIFY statsChanged)
    Q_PROPERTY(bool hasGpuClock READ hasGpuClock NOTIFY statsChanged)
    Q_PROPERTY(double gpuClockGHz READ gpuClockGHz NOTIFY statsChanged)
    Q_PROPERTY(double gpuMaxClockGHz READ gpuMaxClockGHz NOTIFY statsChanged)

    Q_PROPERTY(double load1 READ load1 NOTIFY statsChanged)
    Q_PROPERTY(double load5 READ load5 NOTIFY statsChanged)
    Q_PROPERTY(double load15 READ load15 NOTIFY statsChanged)
    Q_PROPERTY(double uptimeSeconds READ uptimeSeconds NOTIFY statsChanged)
    Q_PROPERTY(QString uptimeText READ uptimeText NOTIFY statsChanged)

public:
    explicit SystemStatsBackend(QObject *parent = nullptr);

    void classBegin() override;
    void componentComplete() override;

    int updateIntervalMs() const { return m_updateIntervalMs; }
    void setUpdateIntervalMs(int ms);

    int historyLength() const { return m_historyLength; }
    void setHistoryLength(int len);

    bool running() const { return m_running; }
    void setRunning(bool running);

    bool serviceAvailable() const { return m_serviceAvailable; }
    QString serviceError() const { return m_serviceError; }

    bool collectProcesses() const { return m_collectProcesses; }
    void setCollectProcesses(bool collect);

    bool normalizeProcessCpu() const { return m_normalizeProcessCpu; }
    void setNormalizeProcessCpu(bool normalize);

    int gpuDeviceIndex() const { return m_gpuDeviceIndex; }
    void setGpuDeviceIndex(int index);

    double cpuUserPercent() const { return m_cpuUserPercent; }
    double cpuSystemPercent() const { return m_cpuSystemPercent; }
    double cpuTotalPercent() const { return m_cpuTotalPercent; }
    bool hasCpuFreq() const { return m_hasCpuFreq; }
    double cpuFreqGHz() const { return m_cpuFreqGHz; }
    bool hasCpuTemp() const { return m_hasCpuTemp; }
    double cpuTempC() const { return m_cpuTempC; }
    QVariantList cpuHistory() const { return m_cpuHistory; }
    QVariantList coreEntries() const { return m_coreEntries; }
    QVariantList coreClusters() const { return m_coreClusters; }

    QVariantList topProcesses() const { return m_topProcesses; }

    QStringList availableGpus() const { return m_gpu.availableGpus; }
    bool hasGpu() const { return m_gpu.hasGpu; }
    QString gpuName() const { return m_gpu.name; }
    bool hasGpuUtil() const { return m_gpu.hasUtil; }
    double gpuUtilPercent() const { return m_gpu.utilPercent; }
    bool hasGpuMem() const { return m_gpu.hasMem; }
    double gpuMemPercent() const { return m_gpu.memPercent; }
    bool hasGpuTemp() const { return m_gpu.hasTemp; }
    double gpuTempC() const { return m_gpu.tempC; }
    bool hasGpuClock() const { return m_gpu.hasClock; }
    double gpuClockGHz() const { return m_gpu.clockGHz; }
    double gpuMaxClockGHz() const { return m_gpu.maxClockGHz; }

    double load1() const { return m_load1; }
    double load5() const { return m_load5; }
    double load15() const { return m_load15; }
    double uptimeSeconds() const { return m_uptimeSeconds; }
    QString uptimeText() const { return m_uptimeText; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool launchApplication(const QString &program, const QStringList &arguments = {});

signals:
    void updateIntervalMsChanged();
    void historyLengthChanged();
    void runningChanged();
    void serviceAvailableChanged();
    void serviceErrorChanged();
    void collectProcessesChanged();
    void normalizeProcessCpuChanged();
    void gpuDeviceIndexChanged();
    void statsChanged();

private:
    struct CpuTimes {
        quint64 user = 0;
        quint64 system = 0;
        quint64 idle = 0;
        quint64 total = 0;
    };

    struct ProcBaseline {
        quint64 startTime = 0;
        quint64 ticks = 0;
    };

    void stopService(const QString &reason);
    void resizeHistoryBuffer();
    void detectCoreTopology(const QVector<int> &coreIds);
    void ensureDesktopIconsIndexed();
    QString resolveProcessIcon(const QString &comm, int pid) const;
    bool sampleProcesses(quint64 dTotalCpuTicks, int coreCount);

    QString m_procRoot;
    QString m_sysRoot;
    QTimer m_timer;
    QTimer m_quickProcessTimer;
    bool m_componentCompleted = false;

    int m_updateIntervalMs = 1000;
    int m_historyLength = 80;
    bool m_running = true;
    bool m_serviceAvailable = true;
    QString m_serviceError;
    bool m_collectProcesses = false;
    bool m_normalizeProcessCpu = true;
    int m_gpuDeviceIndex = -1;

    bool m_hasPrevCpu = false;
    CpuTimes m_prevTotalCpu;
    QHash<int, CpuTimes> m_prevCoreCpu;

    bool m_topologyDetected = false;
    QHash<int, int> m_coreClusterMap;
    QStringList m_clusterNames;

    bool m_hasPrevProc = false;
    QHash<int, ProcBaseline> m_prevProcMap;

    bool m_desktopIconsIndexed = false;
    QHash<QString, QString> m_execToIcon;

    double m_cpuUserPercent = 0.0;
    double m_cpuSystemPercent = 0.0;
    double m_cpuTotalPercent = 0.0;
    bool m_hasCpuFreq = false;
    double m_cpuFreqGHz = 0.0;
    bool m_hasCpuTemp = false;
    double m_cpuTempC = 0.0;
    QVariantList m_cpuHistory;
    QVariantList m_coreEntries;
    QVariantList m_coreClusters;
    QVariantList m_topProcesses;

    IntelGpuProbe m_gpuProbe;
    IntelGpuSnapshot m_gpu;

    double m_load1 = 0.0;
    double m_load5 = 0.0;
    double m_load15 = 0.0;
    double m_uptimeSeconds = 0.0;
    QString m_uptimeText;
};

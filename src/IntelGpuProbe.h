#pragma once

#include <QElapsedTimer>
#include <QString>
#include <QStringList>

struct IntelGpuSnapshot {
    QStringList availableGpus;
    bool hasGpu = false;
    QString name;
    bool hasUtil = false;
    double utilPercent = 0.0;
    bool hasMem = false;
    double memPercent = 0.0;
    bool hasTemp = false;
    double tempC = 0.0;
    bool hasClock = false;
    double clockGHz = 0.0;
    double maxClockGHz = 0.0;
};

class IntelGpuProbe {
public:
    IntelGpuSnapshot sample(const QString &sysRoot, int requestedIndex, double uptimeSeconds);
    void reset();

private:
    QString m_prevCardPath;
    bool m_hasPrevIdle = false;
    quint64 m_prevIdleMs = 0;
    double m_prevUptimeSec = 0.0;
    QElapsedTimer m_elapsed;
};

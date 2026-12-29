#include "SystemStatsBackend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QVariantMap>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <optional>

namespace {

std::optional<QString> readTextFile(const QString &path, QString *errorOut = nullptr)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Failed to open %1: %2").arg(path, file.errorString());
        }
        return std::nullopt;
    }
    return QString::fromUtf8(file.readAll());
}

QSet<int> parseCpuList(const QString &text)
{
    QSet<int> result;
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return result;
    }
    const QStringList parts = trimmed.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString token = part.trimmed();
        const int dashIdx = token.indexOf(QLatin1Char('-'));
        if (dashIdx < 0) {
            bool ok = false;
            const int id = token.toInt(&ok);
            if (ok && id >= 0) {
                result.insert(id);
            }
        } else {
            bool okStart = false;
            bool okEnd = false;
            const int start = token.left(dashIdx).toInt(&okStart);
            const int end = token.mid(dashIdx + 1).toInt(&okEnd);
            if (okStart && okEnd && start >= 0 && end >= start) {
                for (int i = start; i <= end; ++i) {
                    result.insert(i);
                }
            }
        }
    }
    return result;
}

QString pluralUnit(qint64 value, const QString &singular, const QString &plural)
{
    return QStringLiteral("%1 %2").arg(value).arg(value == 1 ? singular : plural);
}

QString formatUptimeDuration(double seconds)
{
    const qint64 totalMinutes = static_cast<qint64>(std::floor(std::max(0.0, seconds) / 60.0));
    const qint64 days = totalMinutes / (24 * 60);
    const qint64 hours = (totalMinutes % (24 * 60)) / 60;
    const qint64 mins = totalMinutes % 60;

    if (days > 0) {
        if (hours > 0) {
            return QStringLiteral("%1, %2")
                .arg(pluralUnit(days, QStringLiteral("day"), QStringLiteral("days")),
                     pluralUnit(hours, QStringLiteral("hour"), QStringLiteral("hours")));
        }
        return pluralUnit(days, QStringLiteral("day"), QStringLiteral("days"));
    }
    if (hours > 0) {
        if (mins > 0) {
            return QStringLiteral("%1, %2")
                .arg(pluralUnit(hours, QStringLiteral("hour"), QStringLiteral("hours")),
                     pluralUnit(mins, QStringLiteral("min"), QStringLiteral("mins")));
        }
        return pluralUnit(hours, QStringLiteral("hour"), QStringLiteral("hours"));
    }
    if (mins > 0) {
        return pluralUnit(mins, QStringLiteral("min"), QStringLiteral("mins"));
    }
    return QStringLiteral("< 1 min");
}

QString extractExecBasename(const QString &execLine)
{
    QString s = execLine.trimmed();
    if (s.isEmpty()) {
        return QString();
    }
    // Strip leading env assignments like "env FOO=bar /usr/bin/app %u"
    const QStringList tokens = QProcess::splitCommand(s);
    for (const QString &tok : tokens) {
        if (tok == QStringLiteral("env") || tok.contains(QLatin1Char('='))) {
            continue;
        }
        if (tok.startsWith(QLatin1Char('-'))) {
            continue;
        }
        return QFileInfo(tok).fileName().toLower();
    }
    return QString();
}

std::optional<double> readCpuFrequencyGHz(const QString &sysRoot, const QString &procRoot, const QVector<int> &coreIds)
{
    double sumKhz = 0.0;
    int count = 0;
    for (int coreId : coreIds) {
        const QString path = QStringLiteral("%1/devices/system/cpu/cpu%2/cpufreq/scaling_cur_freq")
                                 .arg(sysRoot)
                                 .arg(coreId);
        if (const auto text = readTextFile(path); text.has_value()) {
            bool ok = false;
            const double khz = text->trimmed().toDouble(&ok);
            if (ok && khz > 0.0) {
                sumKhz += khz;
                ++count;
            }
        }
    }
    if (count > 0) {
        return (sumKhz / static_cast<double>(count)) / 1e6;
    }

    // Fallback to /proc/cpuinfo only when kernel cpufreq sysfs is absent (e.g. virtualized CPU)
    if (const auto cpuinfo = readTextFile(procRoot + QStringLiteral("/cpuinfo")); cpuinfo.has_value()) {
        double sumMhz = 0.0;
        int mhzCount = 0;
        const QStringList lines = cpuinfo->split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            if (line.startsWith(QStringLiteral("cpu MHz"))) {
                const int colon = line.indexOf(QLatin1Char(':'));
                if (colon >= 0) {
                    bool ok = false;
                    const double mhz = line.mid(colon + 1).trimmed().toDouble(&ok);
                    if (ok && mhz > 0.0) {
                        sumMhz += mhz;
                        ++mhzCount;
                    }
                }
            }
        }
        if (mhzCount > 0) {
            return (sumMhz / static_cast<double>(mhzCount)) / 1000.0;
        }
    }
    return std::nullopt;
}

std::optional<double> readCpuTemperatureC(const QString &sysRoot)
{
    QDir hwmonRoot(sysRoot + QStringLiteral("/class/hwmon"));
    if (!hwmonRoot.exists()) {
        return std::nullopt;
    }

    const QStringList priorityDrivers = {
        QStringLiteral("coretemp"),
        QStringLiteral("cpu_thermal"),
        QStringLiteral("acpitz"),
    };

    struct Candidate {
        int priority = 999;
        double tempC = 0.0;
    };
    std::optional<Candidate> best;

    const QStringList hwmons = hwmonRoot.entryList({QStringLiteral("hwmon*")}, QDir::Dirs, QDir::Name);
    for (const QString &hwmonName : hwmons) {
        QDir dir(hwmonRoot.filePath(hwmonName));
        const auto drvNameOpt = readTextFile(dir.filePath(QStringLiteral("name")));
        if (!drvNameOpt.has_value()) {
            continue;
        }
        const QString drvName = drvNameOpt->trimmed();
        const int prio = priorityDrivers.indexOf(drvName);
        if (prio < 0) {
            continue;
        }

        const QStringList inputs = dir.entryList({QStringLiteral("temp*_input")}, QDir::Files, QDir::Name);
        std::optional<double> packageTemp;
        std::optional<double> maxTemp;

        for (const QString &inputFile : inputs) {
            const auto valText = readTextFile(dir.filePath(inputFile));
            if (!valText.has_value()) {
                continue;
            }
            bool ok = false;
            const double milliC = valText->trimmed().toDouble(&ok);
            if (!ok) {
                continue;
            }
            const double tempC = milliC / 1000.0;
            if (!maxTemp.has_value() || tempC > *maxTemp) {
                maxTemp = tempC;
            }

            QString labelFile = inputFile;
            labelFile.replace(QStringLiteral("_input"), QStringLiteral("_label"));
            if (const auto labelText = readTextFile(dir.filePath(labelFile)); labelText.has_value()) {
                const QString lbl = labelText->trimmed();
                if (lbl.startsWith(QStringLiteral("Package id"), Qt::CaseInsensitive)) {
                    packageTemp = tempC;
                    break;
                }
            }
        }

        const auto chosen = packageTemp.has_value() ? packageTemp : maxTemp;
        if (chosen.has_value()) {
            if (!best.has_value() || prio < best->priority) {
                best = Candidate{prio, *chosen};
            }
        }
    }

    if (best.has_value()) {
        return best->tempC;
    }
    return std::nullopt;
}

} // namespace

SystemStatsBackend::SystemStatsBackend(QObject *parent)
    : QObject(parent)
    , m_procRoot(qEnvironmentVariable("PLASMA_MENUBAR_STATS_PROC_ROOT", QStringLiteral("/proc")))
    , m_sysRoot(qEnvironmentVariable("PLASMA_MENUBAR_STATS_SYS_ROOT", QStringLiteral("/sys")))
{
    resizeHistoryBuffer();

    m_timer.setInterval(m_updateIntervalMs);
    connect(&m_timer, &QTimer::timeout, this, &SystemStatsBackend::refresh);

    m_quickProcessTimer.setSingleShot(true);
    m_quickProcessTimer.setInterval(250);
    connect(&m_quickProcessTimer, &QTimer::timeout, this, &SystemStatsBackend::refresh);
}

void SystemStatsBackend::classBegin()
{
}

void SystemStatsBackend::componentComplete()
{
    m_componentCompleted = true;
    if (m_running && m_serviceAvailable) {
        refresh();
        if (m_serviceAvailable && m_running) {
            m_timer.start(m_updateIntervalMs);
        }
    }
}

void SystemStatsBackend::setUpdateIntervalMs(int ms)
{
    const int clamped = std::clamp(ms, 250, 10000);
    if (m_updateIntervalMs == clamped) {
        return;
    }
    m_updateIntervalMs = clamped;
    m_timer.setInterval(m_updateIntervalMs);
    emit updateIntervalMsChanged();
}

void SystemStatsBackend::setHistoryLength(int len)
{
    const int clamped = std::clamp(len, 10, 240);
    if (m_historyLength == clamped) {
        return;
    }
    m_historyLength = clamped;
    resizeHistoryBuffer();
    emit historyLengthChanged();
    emit statsChanged();
}

void SystemStatsBackend::setRunning(bool running)
{
    if (!m_serviceAvailable && running) {
        return;
    }
    if (m_running == running) {
        return;
    }
    m_running = running;
    if (m_running) {
        if (m_componentCompleted && m_serviceAvailable) {
            m_timer.start(m_updateIntervalMs);
        }
    } else {
        m_timer.stop();
        m_quickProcessTimer.stop();
    }
    emit runningChanged();
}

void SystemStatsBackend::setCollectProcesses(bool collect)
{
    if (m_collectProcesses == collect) {
        return;
    }
    m_collectProcesses = collect;
    emit collectProcessesChanged();

    if (!m_collectProcesses) {
        m_quickProcessTimer.stop();
        m_hasPrevProc = false;
        m_prevProcMap.clear();
        return;
    }

    if (m_componentCompleted && m_serviceAvailable) {
        refresh();
        if (m_serviceAvailable && m_running && m_timer.isActive()) {
            m_quickProcessTimer.start();
        }
    }
}

void SystemStatsBackend::setNormalizeProcessCpu(bool normalize)
{
    if (m_normalizeProcessCpu == normalize) {
        return;
    }
    m_normalizeProcessCpu = normalize;
    emit normalizeProcessCpuChanged();
}

void SystemStatsBackend::setGpuDeviceIndex(int index)
{
    if (m_gpuDeviceIndex == index) {
        return;
    }
    m_gpuDeviceIndex = index;
    emit gpuDeviceIndexChanged();
}

void SystemStatsBackend::stopService(const QString &reason)
{
    m_timer.stop();
    m_quickProcessTimer.stop();

    const bool wasRunning = m_running;
    const bool wasAvailable = m_serviceAvailable;

    m_running = false;
    m_serviceAvailable = false;
    m_serviceError = reason;

    m_hasPrevCpu = false;
    m_prevCoreCpu.clear();
    m_hasPrevProc = false;
    m_prevProcMap.clear();
    m_gpuProbe.reset();

    m_cpuUserPercent = 0.0;
    m_cpuSystemPercent = 0.0;
    m_cpuTotalPercent = 0.0;
    m_hasCpuFreq = false;
    m_cpuFreqGHz = 0.0;
    m_hasCpuTemp = false;
    m_cpuTempC = 0.0;
    m_cpuHistory.clear();
    m_coreEntries.clear();
    m_coreClusters.clear();
    m_topProcesses.clear();
    m_gpu = {};
    m_load1 = 0.0;
    m_load5 = 0.0;
    m_load15 = 0.0;
    m_uptimeSeconds = 0.0;
    m_uptimeText.clear();

    if (wasRunning) {
        emit runningChanged();
    }
    if (wasAvailable) {
        emit serviceAvailableChanged();
    }
    emit serviceErrorChanged();
    emit statsChanged();
}

void SystemStatsBackend::resizeHistoryBuffer()
{
    while (m_cpuHistory.size() > m_historyLength) {
        m_cpuHistory.removeFirst();
    }
    while (m_cpuHistory.size() < m_historyLength) {
        QVariantMap empty;
        empty.insert(QStringLiteral("user"), 0.0);
        empty.insert(QStringLiteral("system"), 0.0);
        m_cpuHistory.prepend(empty);
    }
}

void SystemStatsBackend::detectCoreTopology(const QVector<int> &coreIds)
{
    m_coreClusterMap.clear();
    m_clusterNames.clear();

    // 1. Intel hybrid sysfs topology (/sys/devices/cpu_core/cpus & /sys/devices/cpu_atom/cpus)
    const auto pCoresText = readTextFile(m_sysRoot + QStringLiteral("/devices/cpu_core/cpus"));
    const auto eCoresText = readTextFile(m_sysRoot + QStringLiteral("/devices/cpu_atom/cpus"));
    if (pCoresText.has_value() && eCoresText.has_value()) {
        const QSet<int> pCores = parseCpuList(*pCoresText);
        const QSet<int> eCores = parseCpuList(*eCoresText);
        if (!pCores.isEmpty() && !eCores.isEmpty()) {
            m_clusterNames << QStringLiteral("Performance Cores") << QStringLiteral("Efficiency Cores");
            for (int coreId : coreIds) {
                if (pCores.contains(coreId)) {
                    m_coreClusterMap.insert(coreId, 0);
                } else {
                    m_coreClusterMap.insert(coreId, 1);
                }
            }
            m_topologyDetected = true;
            return;
        }
    }

    // 2. Frequency-tier detection via cpuinfo_max_freq
    QHash<int, double> maxFreqs;
    double highestFreq = 0.0;
    double lowestFreq = 0.0;
    for (int coreId : coreIds) {
        const QString path = QStringLiteral("%1/devices/system/cpu/cpu%2/cpufreq/cpuinfo_max_freq")
                                 .arg(m_sysRoot)
                                 .arg(coreId);
        if (const auto text = readTextFile(path); text.has_value()) {
            bool ok = false;
            const double khz = text->trimmed().toDouble(&ok);
            if (ok && khz > 0.0) {
                maxFreqs.insert(coreId, khz);
                if (highestFreq <= 0.0 || khz > highestFreq) {
                    highestFreq = khz;
                }
                if (lowestFreq <= 0.0 || khz < lowestFreq) {
                    lowestFreq = khz;
                }
            }
        }
    }

    if (maxFreqs.size() == coreIds.size() && highestFreq > 0.0 && (highestFreq - lowestFreq) / highestFreq > 0.05) {
        const double threshold = (highestFreq + lowestFreq) * 0.5;
        m_clusterNames << QStringLiteral("Performance Cores") << QStringLiteral("Efficiency Cores");
        for (int coreId : coreIds) {
            m_coreClusterMap.insert(coreId, maxFreqs.value(coreId) >= threshold ? 0 : 1);
        }
        m_topologyDetected = true;
        return;
    }

    // 3. Homogeneous CPU
    m_clusterNames << QStringLiteral("CPU Cores");
    for (int coreId : coreIds) {
        m_coreClusterMap.insert(coreId, 0);
    }
    m_topologyDetected = true;
}

void SystemStatsBackend::ensureDesktopIconsIndexed()
{
    if (m_desktopIconsIndexed) {
        return;
    }
    m_desktopIconsIndexed = true;

    const QStringList appDirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dirPath : appDirs) {
        QDir dir(dirPath);
        if (!dir.exists()) {
            continue;
        }
        const QStringList desktopFiles = dir.entryList({QStringLiteral("*.desktop")}, QDir::Files);
        for (const QString &fileName : desktopFiles) {
            const auto content = readTextFile(dir.filePath(fileName));
            if (!content.has_value()) {
                continue;
            }
            bool inDesktopEntry = false;
            QString execVal;
            QString iconVal;
            const QStringList lines = content->split(QLatin1Char('\n'));
            for (const QString &rawLine : lines) {
                const QString line = rawLine.trimmed();
                if (line.startsWith(QLatin1Char('['))) {
                    inDesktopEntry = (line == QStringLiteral("[Desktop Entry]"));
                    continue;
                }
                if (!inDesktopEntry) {
                    continue;
                }
                if (line.startsWith(QStringLiteral("Exec=")) && execVal.isEmpty()) {
                    execVal = line.mid(5).trimmed();
                } else if (line.startsWith(QStringLiteral("Icon=")) && iconVal.isEmpty()) {
                    iconVal = line.mid(5).trimmed();
                }
            }
            if (!iconVal.isEmpty()) {
                const QString binName = extractExecBasename(execVal);
                if (!binName.isEmpty() && !m_execToIcon.contains(binName)) {
                    m_execToIcon.insert(binName, iconVal);
                }
                const QString desktopStem = QFileInfo(fileName).completeBaseName().toLower();
                if (!desktopStem.isEmpty() && !m_execToIcon.contains(desktopStem)) {
                    m_execToIcon.insert(desktopStem, iconVal);
                }
            }
        }
    }
}

QString SystemStatsBackend::resolveProcessIcon(const QString &comm, int pid) const
{
    const QString key = comm.toLower();
    if (auto it = m_execToIcon.constFind(key); it != m_execToIcon.constEnd()) {
        return it.value();
    }

    QFile cmdFile(QStringLiteral("%1/%2/cmdline").arg(m_procRoot).arg(pid));
    if (cmdFile.open(QIODevice::ReadOnly)) {
        const QByteArray raw = cmdFile.readAll();
        if (!raw.isEmpty()) {
            const int nul = raw.indexOf('\0');
            const QByteArray argv0 = (nul >= 0) ? raw.left(nul) : raw;
            const QString exeName = QFileInfo(QString::fromUtf8(argv0)).fileName().toLower();
            if (!exeName.isEmpty()) {
                if (auto it = m_execToIcon.constFind(exeName); it != m_execToIcon.constEnd()) {
                    return it.value();
                }
            }
        }
    }
    return QStringLiteral("application-x-executable");
}

bool SystemStatsBackend::sampleProcesses(quint64 dTotalCpuTicks, int coreCount)
{
    ensureDesktopIconsIndexed();

    QDir procDir(m_procRoot);
    if (!procDir.exists() || !procDir.isReadable()) {
        stopService(QStringLiteral("Cannot read proc directory: %1").arg(m_procRoot));
        return false;
    }

    struct ProcCandidate {
        int pid = 0;
        QString name;
        double cpuPercent = 0.0;
    };

    QHash<int, ProcBaseline> nextProcMap;
    QVector<ProcCandidate> candidates;

    const QStringList entries = procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        bool isPid = false;
        const int pid = entry.toInt(&isPid);
        if (!isPid || pid <= 0) {
            continue;
        }

        const QString statPath = QStringLiteral("%1/%2/stat").arg(m_procRoot, entry);
        QFile statFile(statPath);
        if (!statFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            // Short-lived process exited mid-scan or restricted hidepid entry; skip cleanly
            continue;
        }
        const QString content = QString::fromUtf8(statFile.readAll());
        const int lparen = content.indexOf(QLatin1Char('('));
        const int rparen = content.lastIndexOf(QLatin1Char(')'));
        if (lparen < 0 || rparen <= lparen || rparen + 2 >= content.size()) {
            continue;
        }

        const QString comm = content.mid(lparen + 1, rparen - lparen - 1);
        const QStringList rest = content.mid(rparen + 2).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        // After ')': index 0=state(3), 11=utime(14), 12=stime(15), 19=starttime(22)
        if (rest.size() <= 19) {
            continue;
        }

        bool okU = false;
        bool okS = false;
        bool okStart = false;
        const quint64 utime = rest.at(11).toULongLong(&okU);
        const quint64 stime = rest.at(12).toULongLong(&okS);
        const quint64 startTime = rest.at(19).toULongLong(&okStart);
        if (!okU || !okS || !okStart) {
            continue;
        }

        const quint64 totalTicks = utime + stime;
        nextProcMap.insert(pid, ProcBaseline{startTime, totalTicks});

        if (m_hasPrevProc && dTotalCpuTicks > 0) {
            auto prevIt = m_prevProcMap.constFind(pid);
            if (prevIt != m_prevProcMap.constEnd() && prevIt->startTime == startTime && totalTicks >= prevIt->ticks) {
                const quint64 dProc = totalTicks - prevIt->ticks;
                double pct = (100.0 * static_cast<double>(dProc)) / static_cast<double>(dTotalCpuTicks);
                if (!m_normalizeProcessCpu && coreCount > 0) {
                    pct *= static_cast<double>(coreCount);
                }
                candidates.append(ProcCandidate{pid, comm, pct});
            }
        }
    }

    m_prevProcMap = std::move(nextProcMap);
    m_hasPrevProc = true;

    if (!candidates.isEmpty()) {
        std::sort(candidates.begin(), candidates.end(), [](const ProcCandidate &a, const ProcCandidate &b) {
            if (a.cpuPercent != b.cpuPercent) {
                return a.cpuPercent > b.cpuPercent;
            }
            return a.pid < b.pid;
        });

        QVariantList topList;
        const int limit = std::min<int>(5, candidates.size());
        topList.reserve(limit);
        for (int i = 0; i < limit; ++i) {
            const ProcCandidate &c = candidates.at(i);
            QVariantMap item;
            item.insert(QStringLiteral("pid"), c.pid);
            item.insert(QStringLiteral("name"), c.name);
            item.insert(QStringLiteral("cpuPercent"), c.cpuPercent);
            item.insert(QStringLiteral("iconName"), resolveProcessIcon(c.name, c.pid));
            topList.append(item);
        }
        m_topProcesses = std::move(topList);
    }

    return true;
}

void SystemStatsBackend::refresh()
{
    if (!m_serviceAvailable) {
        return;
    }

    // 1. Mandatory: /proc/stat
    QString ioErr;
    const auto statText = readTextFile(m_procRoot + QStringLiteral("/stat"), &ioErr);
    if (!statText.has_value()) {
        stopService(ioErr);
        return;
    }

    bool foundAggregateCpu = false;
    CpuTimes curTotal;
    QHash<int, CpuTimes> curCores;
    QVector<int> coreIds;

    const QStringList statLines = statText->split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    static const QRegularExpression cpuCoreRe(QStringLiteral("^cpu([0-9]+)$"));

    for (const QString &line : statLines) {
        if (!line.startsWith(QStringLiteral("cpu"))) {
            continue;
        }
        const QStringList cols = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (cols.size() < 5) {
            stopService(QStringLiteral("Malformed cpu line in %1/stat").arg(m_procRoot));
            return;
        }

        auto parseField = [&](int idx, bool required, bool &okAll) -> quint64 {
            if (idx >= cols.size()) {
                if (required) {
                    okAll = false;
                }
                return 0;
            }
            bool ok = false;
            const quint64 v = cols.at(idx).toULongLong(&ok);
            if (!ok) {
                okAll = false;
                return 0;
            }
            return v;
        };

        bool okAll = true;
        const quint64 user = parseField(1, true, okAll);
        const quint64 nice = parseField(2, true, okAll);
        const quint64 system = parseField(3, true, okAll);
        const quint64 idle = parseField(4, true, okAll);
        const quint64 iowait = parseField(5, false, okAll);
        const quint64 irq = parseField(6, false, okAll);
        const quint64 softirq = parseField(7, false, okAll);
        const quint64 steal = parseField(8, false, okAll);

        if (!okAll) {
            stopService(QStringLiteral("Non-numeric cpu counters in %1/stat").arg(m_procRoot));
            return;
        }

        CpuTimes times;
        times.user = user + nice;
        times.system = system + irq + softirq + steal;
        times.idle = idle + iowait;
        times.total = times.user + times.system + times.idle;

        if (cols.at(0) == QStringLiteral("cpu")) {
            foundAggregateCpu = true;
            curTotal = times;
        } else {
            const QRegularExpressionMatch m = cpuCoreRe.match(cols.at(0));
            if (m.hasMatch()) {
                const int coreId = m.captured(1).toInt();
                curCores.insert(coreId, times);
                coreIds.append(coreId);
            }
        }
    }

    if (!foundAggregateCpu) {
        stopService(QStringLiteral("Missing aggregate cpu line in %1/stat").arg(m_procRoot));
        return;
    }

    std::sort(coreIds.begin(), coreIds.end());

    // 2. Mandatory: /proc/loadavg
    const auto loadText = readTextFile(m_procRoot + QStringLiteral("/loadavg"), &ioErr);
    if (!loadText.has_value()) {
        stopService(ioErr);
        return;
    }
    const QStringList loadParts = loadText->trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (loadParts.size() < 3) {
        stopService(QStringLiteral("Malformed %1/loadavg").arg(m_procRoot));
        return;
    }
    bool okL1 = false, okL5 = false, okL15 = false;
    const double l1 = loadParts.at(0).toDouble(&okL1);
    const double l5 = loadParts.at(1).toDouble(&okL5);
    const double l15 = loadParts.at(2).toDouble(&okL15);
    if (!okL1 || !okL5 || !okL15) {
        stopService(QStringLiteral("Non-numeric load values in %1/loadavg").arg(m_procRoot));
        return;
    }

    // 3. Mandatory: /proc/uptime
    const auto uptimeRaw = readTextFile(m_procRoot + QStringLiteral("/uptime"), &ioErr);
    if (!uptimeRaw.has_value()) {
        stopService(ioErr);
        return;
    }
    const QStringList uptimeParts = uptimeRaw->trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (uptimeParts.isEmpty()) {
        stopService(QStringLiteral("Malformed %1/uptime").arg(m_procRoot));
        return;
    }
    bool okUp = false;
    const double upSec = uptimeParts.at(0).toDouble(&okUp);
    if (!okUp || upSec < 0.0) {
        stopService(QStringLiteral("Invalid uptime value in %1/uptime").arg(m_procRoot));
        return;
    }

    m_load1 = l1;
    m_load5 = l5;
    m_load15 = l15;
    m_uptimeSeconds = upSec;
    m_uptimeText = formatUptimeDuration(upSec);

    if (!m_topologyDetected || m_coreClusterMap.size() != coreIds.size()) {
        detectCoreTopology(coreIds);
    }

    // 4. Compute CPU & per-core deltas
    quint64 dTotalAll = 0;
    QHash<int, double> coreUsageById;
    if (m_hasPrevCpu && curTotal.total > m_prevTotalCpu.total) {
        dTotalAll = curTotal.total - m_prevTotalCpu.total;
        const quint64 dUser = (curTotal.user >= m_prevTotalCpu.user) ? (curTotal.user - m_prevTotalCpu.user) : 0;
        const quint64 dSys = (curTotal.system >= m_prevTotalCpu.system) ? (curTotal.system - m_prevTotalCpu.system) : 0;

        m_cpuUserPercent = std::clamp((100.0 * static_cast<double>(dUser)) / static_cast<double>(dTotalAll), 0.0, 100.0);
        m_cpuSystemPercent = std::clamp((100.0 * static_cast<double>(dSys)) / static_cast<double>(dTotalAll), 0.0, 100.0);
        m_cpuTotalPercent = std::clamp(m_cpuUserPercent + m_cpuSystemPercent, 0.0, 100.0);

        resizeHistoryBuffer();
        if (!m_cpuHistory.isEmpty()) {
            m_cpuHistory.removeFirst();
        }
        QVariantMap sample;
        sample.insert(QStringLiteral("user"), m_cpuUserPercent);
        sample.insert(QStringLiteral("system"), m_cpuSystemPercent);
        m_cpuHistory.append(sample);

        for (int coreId : coreIds) {
            const CpuTimes &nowCore = curCores[coreId];
            auto prevIt = m_prevCoreCpu.constFind(coreId);
            double usage = 0.0;
            if (prevIt != m_prevCoreCpu.constEnd() && nowCore.total > prevIt->total) {
                const quint64 dCoreTotal = nowCore.total - prevIt->total;
                const quint64 dCoreIdle = (nowCore.idle >= prevIt->idle) ? (nowCore.idle - prevIt->idle) : 0;
                const quint64 dCoreBusy = (dCoreTotal >= dCoreIdle) ? (dCoreTotal - dCoreIdle) : 0;
                usage = std::clamp((100.0 * static_cast<double>(dCoreBusy)) / static_cast<double>(dCoreTotal), 0.0, 100.0);
            }
            coreUsageById.insert(coreId, usage);
        }
    } else {
        for (int coreId : coreIds) {
            coreUsageById.insert(coreId, 0.0);
        }
    }

    m_prevTotalCpu = curTotal;
    m_prevCoreCpu = std::move(curCores);
    m_hasPrevCpu = true;

    // Order core entries by (clusterIndex, coreId) and compute per-cluster averages
    QVector<int> orderedCores = coreIds;
    std::sort(orderedCores.begin(), orderedCores.end(), [&](int a, int b) {
        const int ca = m_coreClusterMap.value(a, 0);
        const int cb = m_coreClusterMap.value(b, 0);
        if (ca != cb) {
            return ca < cb;
        }
        return a < b;
    });

    QVector<double> clusterSum(m_clusterNames.size(), 0.0);
    QVector<int> clusterCount(m_clusterNames.size(), 0);
    QVariantList nextCoreEntries;
    nextCoreEntries.reserve(orderedCores.size());

    for (int coreId : orderedCores) {
        const int clusterIdx = m_coreClusterMap.value(coreId, 0);
        const double usage = coreUsageById.value(coreId, 0.0);
        if (clusterIdx >= 0 && clusterIdx < clusterSum.size()) {
            clusterSum[clusterIdx] += usage;
            clusterCount[clusterIdx] += 1;
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("coreId"), coreId);
        entry.insert(QStringLiteral("usage"), usage);
        entry.insert(QStringLiteral("clusterIndex"), clusterIdx);
        nextCoreEntries.append(entry);
    }

    QVariantList nextClusters;
    for (int i = 0; i < m_clusterNames.size(); ++i) {
        if (clusterCount[i] <= 0) {
            continue;
        }
        QVariantMap c;
        c.insert(QStringLiteral("name"), m_clusterNames.at(i));
        c.insert(QStringLiteral("usage"), clusterSum[i] / static_cast<double>(clusterCount[i]));
        c.insert(QStringLiteral("clusterIndex"), i);
        nextClusters.append(c);
    }
    m_coreEntries = std::move(nextCoreEntries);
    m_coreClusters = std::move(nextClusters);

    // 5. Optional hardware telemetry: CPU frequency & temperature
    if (const auto freq = readCpuFrequencyGHz(m_sysRoot, m_procRoot, coreIds); freq.has_value()) {
        m_hasCpuFreq = true;
        m_cpuFreqGHz = *freq;
    } else {
        m_hasCpuFreq = false;
        m_cpuFreqGHz = 0.0;
    }

    if (const auto temp = readCpuTemperatureC(m_sysRoot); temp.has_value()) {
        m_hasCpuTemp = true;
        m_cpuTempC = *temp;
    } else {
        m_hasCpuTemp = false;
        m_cpuTempC = 0.0;
    }

    // 6. Optional Top 5 processes (only while popup is expanded / collectProcesses is true)
    if (m_collectProcesses) {
        if (!sampleProcesses(dTotalAll, coreIds.size())) {
            return;
        }
    }

    // 7. Intel GPU sysfs probe
    m_gpu = m_gpuProbe.sample(m_sysRoot, m_gpuDeviceIndex, m_uptimeSeconds);

    emit statsChanged();
}

bool SystemStatsBackend::launchApplication(const QString &program, const QStringList &arguments)
{
    if (program.trimmed().isEmpty()) {
        return false;
    }
    return QProcess::startDetached(program, arguments);
}

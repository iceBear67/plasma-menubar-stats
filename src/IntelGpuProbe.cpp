#include "IntelGpuProbe.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <optional>

namespace {

std::optional<QString> readTrimmedFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return std::nullopt;
    }
    return QString::fromUtf8(f.readAll()).trimmed();
}

std::optional<double> readDoubleFile(const QString &path)
{
    const auto text = readTrimmedFile(path);
    if (!text.has_value() || text->isEmpty()) {
        return std::nullopt;
    }
    bool ok = false;
    const double val = text->toDouble(&ok);
    if (!ok) {
        return std::nullopt;
    }
    return val;
}

std::optional<quint64> readUint64File(const QString &path)
{
    const auto text = readTrimmedFile(path);
    if (!text.has_value() || text->isEmpty()) {
        return std::nullopt;
    }
    bool ok = false;
    const quint64 val = text->toULongLong(&ok);
    if (!ok) {
        return std::nullopt;
    }
    return val;
}

std::optional<double> readFirstDoubleFile(const QStringList &paths)
{
    for (const QString &path : paths) {
        if (auto val = readDoubleFile(path); val.has_value()) {
            return val;
        }
    }
    return std::nullopt;
}

std::optional<quint64> readFirstUint64File(const QStringList &paths)
{
    for (const QString &path : paths) {
        if (auto val = readUint64File(path); val.has_value()) {
            return val;
        }
    }
    return std::nullopt;
}

struct DiscoveredIntelCard {
    int cardNumber = 0;
    QString cardName;
    QString cardPath;
    QString driver;
    QString displayName;
};

QString detectDriver(const QString &cardPath)
{
    const auto uevent = readTrimmedFile(cardPath + QStringLiteral("/device/uevent"));
    if (uevent.has_value()) {
        const QStringList lines = uevent->split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            if (line.startsWith(QStringLiteral("DRIVER="))) {
                return line.mid(7).trimmed();
            }
        }
    }
    if (QFileInfo::exists(cardPath + QStringLiteral("/device/tile0/gt0"))) {
        return QStringLiteral("xe");
    }
    if (QFileInfo::exists(cardPath + QStringLiteral("/gt/gt0"))
        || QFileInfo::exists(cardPath + QStringLiteral("/gt_act_freq_mhz"))) {
        return QStringLiteral("i915");
    }
    return QString();
}

std::optional<double> readHwmonTempC(const QString &devicePath)
{
    QDir hwmonRoot(devicePath + QStringLiteral("/hwmon"));
    if (!hwmonRoot.exists()) {
        return std::nullopt;
    }
    const QStringList hwmons = hwmonRoot.entryList({QStringLiteral("hwmon*")}, QDir::Dirs, QDir::Name);
    for (const QString &hwmonName : hwmons) {
        QDir hwmonDir(hwmonRoot.filePath(hwmonName));
        if (auto temp1 = readDoubleFile(hwmonDir.filePath(QStringLiteral("temp1_input"))); temp1.has_value()) {
            return *temp1 / 1000.0;
        }
        const QStringList tempInputs = hwmonDir.entryList({QStringLiteral("temp*_input")}, QDir::Files, QDir::Name);
        for (const QString &tempFile : tempInputs) {
            if (auto tempVal = readDoubleFile(hwmonDir.filePath(tempFile)); tempVal.has_value()) {
                return *tempVal / 1000.0;
            }
        }
    }
    return std::nullopt;
}

} // namespace

void IntelGpuProbe::reset()
{
    m_prevCardPath.clear();
    m_hasPrevIdle = false;
    m_prevIdleMs = 0;
    m_prevUptimeSec = 0.0;
    m_elapsed.invalidate();
}

IntelGpuSnapshot IntelGpuProbe::sample(const QString &sysRoot, int requestedIndex, double uptimeSeconds)
{
    IntelGpuSnapshot snap;
    QDir drmDir(sysRoot + QStringLiteral("/class/drm"));
    if (!drmDir.exists()) {
        reset();
        return snap;
    }

    static const QRegularExpression cardRe(QStringLiteral("^card([0-9]+)$"));
    QList<DiscoveredIntelCard> cards;
    const QStringList entries = drmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        const QRegularExpressionMatch match = cardRe.match(entry);
        if (!match.hasMatch()) {
            continue;
        }
        const QString cardPath = drmDir.filePath(entry);
        const auto vendor = readTrimmedFile(cardPath + QStringLiteral("/device/vendor"));
        if (!vendor.has_value() || vendor->compare(QStringLiteral("0x8086"), Qt::CaseInsensitive) != 0) {
            continue;
        }

        DiscoveredIntelCard card;
        card.cardNumber = match.captured(1).toInt();
        card.cardName = entry;
        card.cardPath = cardPath;
        card.driver = detectDriver(cardPath);

        const auto label = readTrimmedFile(cardPath + QStringLiteral("/device/label"));
        if (label.has_value() && !label->isEmpty()) {
            card.displayName = *label;
        } else if (card.driver == QStringLiteral("xe")) {
            card.displayName = QStringLiteral("Intel Xe");
        } else if (card.driver == QStringLiteral("i915")) {
            card.displayName = QStringLiteral("Intel i915");
        } else {
            card.displayName = QStringLiteral("Intel GPU");
        }
        cards.append(card);
    }

    if (cards.isEmpty()) {
        reset();
        return snap;
    }

    std::sort(cards.begin(), cards.end(), [](const DiscoveredIntelCard &a, const DiscoveredIntelCard &b) {
        return a.cardNumber < b.cardNumber;
    });

    for (const DiscoveredIntelCard &card : cards) {
        snap.availableGpus.append(QStringLiteral("%1 (%2)").arg(card.cardName, card.displayName));
    }

    const int selectedIdx = (requestedIndex >= 0 && requestedIndex < cards.size()) ? requestedIndex : 0;
    const DiscoveredIntelCard &selected = cards.at(selectedIdx);

    if (selected.cardPath != m_prevCardPath) {
        reset();
        m_prevCardPath = selected.cardPath;
    }

    snap.hasGpu = true;
    snap.name = selected.displayName;

    const QString devicePath = selected.cardPath + QStringLiteral("/device");
    const bool isXe = (selected.driver == QStringLiteral("xe"));

    // 1. Utilization: direct gpu_busy_percent if exposed, otherwise RC6 / GT idle residency delta
    if (auto busy = readDoubleFile(devicePath + QStringLiteral("/gpu_busy_percent")); busy.has_value()) {
        snap.hasUtil = true;
        snap.utilPercent = std::clamp(*busy, 0.0, 100.0);
    } else {
        QStringList idlePaths;
        if (isXe) {
            idlePaths << (devicePath + QStringLiteral("/tile0/gt0/gtidle/idle_residency_ms"));
        }
        idlePaths << (selected.cardPath + QStringLiteral("/gt/gt0/rc6_residency_ms"))
                  << (selected.cardPath + QStringLiteral("/power/rc6_residency_ms"));

        if (auto curIdle = readFirstUint64File(idlePaths); curIdle.has_value()) {
            if (m_hasPrevIdle && *curIdle >= m_prevIdleMs) {
                double dtMs = (uptimeSeconds - m_prevUptimeSec) * 1000.0;
                if (dtMs <= 0.0 && m_elapsed.isValid()) {
                    dtMs = static_cast<double>(m_elapsed.elapsed());
                }
                if (dtMs > 0.0) {
                    const double dIdle = static_cast<double>(*curIdle - m_prevIdleMs);
                    snap.hasUtil = true;
                    snap.utilPercent = std::clamp((1.0 - (dIdle / dtMs)) * 100.0, 0.0, 100.0);
                }
            }
            m_hasPrevIdle = true;
            m_prevIdleMs = *curIdle;
            m_prevUptimeSec = uptimeSeconds;
            m_elapsed.restart();
        }
    }

    // 2. Clock frequency (MHz -> GHz)
    QStringList actClockPaths;
    QStringList maxClockPaths;
    if (isXe) {
        actClockPaths << (devicePath + QStringLiteral("/tile0/gt0/freq0/act_freq"));
        maxClockPaths << (devicePath + QStringLiteral("/tile0/gt0/freq0/max_freq"));
    }
    actClockPaths << (selected.cardPath + QStringLiteral("/gt/gt0/rps_act_freq_mhz"))
                  << (selected.cardPath + QStringLiteral("/gt_act_freq_mhz"));
    maxClockPaths << (selected.cardPath + QStringLiteral("/gt/gt0/rps_max_freq_mhz"))
                  << (selected.cardPath + QStringLiteral("/gt_max_freq_mhz"))
                  << (selected.cardPath + QStringLiteral("/gt_RP0_freq_mhz"));

    if (auto actMhz = readFirstDoubleFile(actClockPaths); actMhz.has_value() && *actMhz >= 0.0) {
        snap.hasClock = true;
        snap.clockGHz = *actMhz / 1000.0;
        const auto maxMhz = readFirstDoubleFile(maxClockPaths);
        if (maxMhz.has_value() && *maxMhz > 0.0) {
            snap.maxClockGHz = *maxMhz / 1000.0;
        } else {
            snap.maxClockGHz = std::max(snap.clockGHz, 1.0);
        }
    }

    // 3. Temperature (DRM device hwmon only; no fabricated values)
    if (auto tempC = readHwmonTempC(devicePath); tempC.has_value()) {
        snap.hasTemp = true;
        snap.tempC = *tempC;
    }

    // 4. Discrete VRAM usage if exposed by driver
    const auto vramUsed = readFirstDoubleFile({
        devicePath + QStringLiteral("/mem_info_vram_used"),
        devicePath + QStringLiteral("/lmem_used"),
    });
    const auto vramTotal = readFirstDoubleFile({
        devicePath + QStringLiteral("/mem_info_vram_total"),
        devicePath + QStringLiteral("/lmem_total"),
    });
    if (vramUsed.has_value() && vramTotal.has_value() && *vramTotal > 0.0) {
        snap.hasMem = true;
        snap.memPercent = std::clamp((*vramUsed / *vramTotal) * 100.0, 0.0, 100.0);
    }

    return snap;
}

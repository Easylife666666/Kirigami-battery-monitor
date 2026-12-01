#include "backend.h"

#include "util.h"

#include <QFileInfo>
#include <QSettings>
#include <QTimer>

#include <cmath>

namespace {

int snapWindowHours(int hours)
{
    const QVector<int> allowed{1, 3, 6, 12, 24, 72, 168};
    int best = 24;
    int bestDist = 9999;
    for (int h : allowed) {
        const int d = std::abs(h - hours);
        if (d < bestDist) {
            bestDist = d;
            best = h;
        }
    }
    return best;
}

} // namespace

MonitorBackend::MonitorBackend(const QString &dataDir, int defaultIntervalSec, QObject *parent)
    : QObject(parent)
    , m_store(dataDir)
    , m_dataDir(dataDir)
    , m_defaultInterval(defaultIntervalSec > 0 ? defaultIntervalSec : 300)
    , m_intervalSec(m_defaultInterval)
{
    m_store.ensureDir();

    QSettings ui(m_dataDir + QStringLiteral("/ui.conf"), QSettings::IniFormat);
    m_windowHours = snapWindowHours(ui.value(QStringLiteral("windowHours"), 24).toInt());

    loadFromStore();
    recomputeSummary();

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MonitorBackend::onPollTick);
    m_timer->start(2000);
}

void MonitorBackend::setWindowHours(int hours)
{
    const int snapped = snapWindowHours(hours);
    if (m_windowHours == snapped) return;
    m_windowHours = snapped;

    QSettings ui(m_dataDir + QStringLiteral("/ui.conf"), QSettings::IniFormat);
    ui.setValue(QStringLiteral("windowHours"), m_windowHours);

    recomputeSummary();
    ++m_dataVersion;
    emit dataChanged();
}

void MonitorBackend::reload()
{
    loadFromStore();
    recomputeSummary();
    ++m_dataVersion;
    emit dataChanged();
}

void MonitorBackend::sampleNow()
{
    const BatteryReading r = BatteryReader::read();
    if (r.ok) {
        m_store.setIntervalForHeader(m_intervalSec);
        m_store.append(r.sample);
    }
    reload();
}

void MonitorBackend::setSyncedHoverEpoch(qint64 epoch)
{
    if (m_syncedHoverEpoch == epoch) return;
    m_syncedHoverEpoch = epoch;
    emit syncedHoverEpochChanged();
}

void MonitorBackend::onPollTick()
{
    const QFileInfo fi(m_store.filePath());
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const bool fileChanged = fi.exists() && (fi.lastModified() != m_lastMtime || fi.size() != m_lastSize);
    const bool wallTickDue = (now - m_lastWallTick) >= 30;
    if (fileChanged || wallTickDue) {
        reload();
    }
}

void MonitorBackend::loadFromStore()
{
    const QFileInfo fi(m_store.filePath());
    if (fi.exists()) {
        m_lastMtime = fi.lastModified();
        m_lastSize = fi.size();
        m_intervalSec = m_store.interval();
    } else {
        m_lastMtime = QDateTime();
        m_lastSize = -1;
        m_intervalSec = m_defaultInterval;
    }

    m_store.load(m_samples, 8);
    const qint64 wallNow = QDateTime::currentSecsSinceEpoch();
    m_lastWallTick = wallNow;
    m_nowEpoch = m_samples.isEmpty() ? wallNow : qMax(wallNow, m_samples.last().epoch);
}

void MonitorBackend::recomputeSummary()
{
    const qint64 winSecs = qMax<qint64>(600, windowSecs());
    const qint64 startEpoch = m_nowEpoch - winSecs;
    const qint64 gapThresh = qMax<qint64>(900, qint64(m_intervalSec) * 2);

    QVector<Sample> inWindow;
    const Sample *justBefore = nullptr;
    for (const Sample &s : m_samples) {
        if (!s.valid() || s.epoch > m_nowEpoch) continue;
        if (s.epoch < startEpoch) {
            if (s.epoch >= startEpoch - gapThresh) justBefore = &s;
            continue;
        }
        inWindow << s;
    }

    if (m_samples.isEmpty()) {
        m_capText = QStringLiteral("--");
        m_statusText = QStringLiteral("--");
        m_statusKind = QStringLiteral("other");
        m_offlineText = QStringLiteral("--");
        m_estimateLabel = QStringLiteral("预计续航");
        m_estimateText = QStringLiteral("--");
        m_powerNowText = QStringLiteral("--");
        m_avgDisText = QStringLiteral("--");
        m_avgChgText = QStringLiteral("--");
        m_acText = QStringLiteral("--");
        m_voltNowText = QStringLiteral("--");
        m_energyNowText = QStringLiteral("--");
        m_energyFullText = QStringLiteral("--");
        m_coverageText = QStringLiteral("0% · 0 点");
        return;
    }

    const Sample &latest = m_samples.last();
    m_capText = QStringLiteral("%1%").arg(latest.capacity);
    m_statusText = statusZh(latest.status);
    if (latest.charging()) m_statusKind = QStringLiteral("charging");
    else if (latest.full()) m_statusKind = QStringLiteral("full");
    else if (latest.discharging()) m_statusKind = (latest.capacity <= 15) ? QStringLiteral("low") : QStringLiteral("discharging");
    else m_statusKind = QStringLiteral("other");

    if (latest.charging()) {
        m_estimateLabel = QStringLiteral("预计充满");
        if (latest.powerW() > 0.5 && latest.energyFullWh > latest.energyNowWh && latest.energyNowWh >= 0.0) {
            m_estimateText = fmtHours((latest.energyFullWh - latest.energyNowWh) / latest.powerW());
        } else {
            m_estimateText = QStringLiteral("--");
        }
    } else if (latest.discharging()) {
        m_estimateLabel = QStringLiteral("预计续航");
        if (latest.powerW() > 0.5 && latest.energyNowWh > 0.0) {
            m_estimateText = fmtHours(latest.energyNowWh / latest.powerW());
        } else {
            m_estimateText = QStringLiteral("--");
        }
    } else {
        m_estimateLabel = QStringLiteral("电源状态");
        m_estimateText = statusZh(latest.status);
    }

    m_powerNowText = latest.powerMw > 0 ? QStringLiteral("%1 W").arg(latest.powerW(), 0, 'f', 1) : QStringLiteral("--");
    m_acText = latest.onAc ? QStringLiteral("AC 已接通") : QStringLiteral("电池供电");
    m_voltNowText = latest.voltageMv > 0 ? QStringLiteral("%1 V").arg(latest.voltageV(), 0, 'f', 2) : QStringLiteral("--");
    m_energyNowText = latest.energyNowWh > 0.0 ? QStringLiteral("%1 Wh").arg(latest.energyNowWh, 0, 'f', 2) : QStringLiteral("--");
    m_energyFullText = latest.energyFullWh > 0.0 ? QStringLiteral("%1 Wh").arg(latest.energyFullWh, 0, 'f', 2) : QStringLiteral("--");

    if (inWindow.isEmpty()) {
        m_offlineText = QStringLiteral("--");
        m_avgDisText = QStringLiteral("--");
        m_avgChgText = QStringLiteral("--");
        m_coverageText = QStringLiteral("0% · 0 点");
        return;
    }

    double sumDisW = 0.0;
    int cntDisW = 0;
    double sumChgW = 0.0;
    int cntChgW = 0;
    for (const Sample &s : inWindow) {
        const double pw = s.powerW();
        if (pw > 0.0) {
            if (s.discharging()) {
                sumDisW += pw;
                ++cntDisW;
            } else if (s.charging()) {
                sumChgW += pw;
                ++cntChgW;
            }
        }
    }
    m_avgDisText = cntDisW > 0 ? QStringLiteral("%1 W").arg(sumDisW / cntDisW, 0, 'f', 1) : QStringLiteral("--");
    m_avgChgText = cntChgW > 0 ? QStringLiteral("%1 W").arg(sumChgW / cntChgW, 0, 'f', 1) : QStringLiteral("--");

    QVector<qint64> epochs;
    if (justBefore && (inWindow.first().epoch - justBefore->epoch) <= gapThresh) {
        epochs << startEpoch;
    }
    for (const Sample &s : inWindow) epochs << s.epoch;

    qint64 offlineSecs = 0;
    qint64 coveredSecs = 0;
    qint64 runStart = epochs.first();
    qint64 runPrev = epochs.first();
    for (int i = 1; i < epochs.size(); ++i) {
        const qint64 t = epochs.at(i);
        if (t - runPrev > gapThresh) {
            offlineSecs += (t - runPrev);
            coveredSecs += qMax<qint64>(qMin<qint64>(m_intervalSec, winSecs), runPrev - runStart);
            runStart = t;
        }
        runPrev = t;
    }
    coveredSecs += qMax<qint64>(qMin<qint64>(m_intervalSec, winSecs), runPrev - runStart);

    const double covPct = qBound(0.0, 100.0 * double(coveredSecs) / double(winSecs), 100.0);
    m_offlineText = offlineSecs > 0 ? fmtSpan(offlineSecs) : QStringLiteral("无");
    m_coverageText = QStringLiteral("%1% · %2 点").arg(qRound(covPct)).arg(inWindow.size());
}

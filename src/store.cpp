#include "store.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <algorithm>

namespace {

const char *kHeader = "epoch,capacity,status,on_ac,voltage_mv,power_mw,energy_now_wh,energy_full_wh\n";

Sample parseLine(const QByteArray &raw)
{
    const QString line = QString::fromUtf8(raw).trimmed();
    Sample s;
    if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) return s;
    const QStringList f = line.split(QLatin1Char(','));
    if (f.size() < 8) return s;
    bool ok = false;
    s.epoch = f.at(0).toLongLong(&ok);
    if (!ok || s.epoch <= 0) return s;
    s.capacity = f.at(1).toInt();
    s.status = f.at(2);
    s.onAc = f.at(3).trimmed() == QLatin1String("1");
    s.voltageMv = f.at(4).toInt();
    s.powerMw = f.at(5).toInt();
    s.energyNowWh = f.at(6).toDouble();
    s.energyFullWh = f.at(7).toDouble();
    return s;
}

QByteArray formatLine(const Sample &s)
{
    QString status = s.status.isEmpty() ? QStringLiteral("Unknown") : s.status;
    status.replace(QLatin1Char(','), QLatin1Char(' '));
    return QStringLiteral("%1,%2,%3,%4,%5,%6,%7,%8\n")
        .arg(s.epoch)
        .arg(s.capacity)
        .arg(status)
        .arg(s.onAc ? 1 : 0)
        .arg(s.voltageMv)
        .arg(s.powerMw)
        .arg(QString::number(s.energyNowWh, 'f', 2))
        .arg(QString::number(s.energyFullWh, 'f', 2))
        .toUtf8();
}

} // namespace

SampleStore::SampleStore(QString dir)
    : m_dir(std::move(dir))
{
}

QString SampleStore::filePath() const { return m_dir + QStringLiteral("/battery.csv"); }
QString SampleStore::lockPath() const { return m_dir + QStringLiteral("/collector.lock"); }
QString SampleStore::pidPath() const { return m_dir + QStringLiteral("/collector.pid"); }
QString SampleStore::logPath() const { return m_dir + QStringLiteral("/collector.log"); }
QString SampleStore::statePath() const { return m_dir + QStringLiteral("/collector.state"); }

bool SampleStore::ensureDir() const
{
    QDir d(m_dir);
    if (d.exists()) return true;
    return QDir().mkpath(m_dir);
}

int SampleStore::interval() const
{
    QFile f(filePath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return 300;
    const QByteArray first = f.readLine(200);
    const QString line = QString::fromUtf8(first).trimmed();
    const QString prefix = QStringLiteral("# interval=");
    if (line.startsWith(prefix)) {
        bool ok = false;
        const int v = line.mid(prefix.size()).toInt(&ok);
        if (ok && v >= 1) return v;
    }
    return 300;
}

bool SampleStore::load(QVector<Sample> &out, int maxDays) const
{
    out.clear();
    QFile f(filePath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    const qint64 cutoff = QDateTime::currentSecsSinceEpoch() - qint64(maxDays) * 86400;
    while (!f.atEnd()) {
        const Sample s = parseLine(f.readLine());
        if (!s.valid() || s.epoch < cutoff) continue;
        out << s;
    }

    std::sort(out.begin(), out.end(), [](const Sample &a, const Sample &b) {
        return a.epoch < b.epoch;
    });
    // 去掉重复时间戳（同一秒采了两次）
    out.erase(std::unique(out.begin(), out.end(), [](const Sample &a, const Sample &b) {
                  return a.epoch == b.epoch;
              }),
              out.end());
    return !out.isEmpty();
}

bool SampleStore::append(const Sample &s)
{
    if (!ensureDir()) return false;
    QFile f(filePath());
    const bool fresh = !f.exists() || f.size() == 0;
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return false;
    if (fresh) {
        f.write(QStringLiteral("# interval=%1\n").arg(m_interval).toUtf8());
        f.write(kHeader);
    }
    f.write(formatLine(s));
    f.flush();
    f.close();
    return true;
}

bool SampleStore::writeAll(const QVector<Sample> &samples, int intervalSec)
{
    if (!ensureDir()) return false;
    QSaveFile f(filePath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    f.write(QStringLiteral("# interval=%1\n").arg(intervalSec > 0 ? intervalSec : 300).toUtf8());
    f.write(kHeader);
    for (const Sample &s : samples) f.write(formatLine(s));
    return f.commit();
}

void SampleStore::prune(int keepDays)
{
    QVector<Sample> all;
    if (!load(all, keepDays)) return;
    // load 已按 keepDays 过滤，但只在确实丢掉了数据时才重写
    const qint64 cutoff = QDateTime::currentSecsSinceEpoch() - qint64(keepDays) * 86400;
    QFile f(filePath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    bool needRewrite = false;
    while (!f.atEnd()) {
        const Sample s = parseLine(f.readLine());
        if (s.valid() && s.epoch < cutoff) {
            needRewrite = true;
            break;
        }
    }
    f.close();
    if (needRewrite) writeAll(all, interval());
}

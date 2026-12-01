#include "battery.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>

namespace {

QString slurp(const QString &path, bool *ok = nullptr)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (ok) *ok = false;
        return {};
    }
    if (ok) *ok = true;
    return QString::fromUtf8(f.readAll()).trimmed();
}

bool readInt(const QString &path, qint64 *out)
{
    bool ok = false;
    const QString s = slurp(path, &ok);
    if (!ok || s.isEmpty()) return false;
    bool num = false;
    const qint64 v = s.toLongLong(&num);
    if (!num) return false;
    *out = v;
    return true;
}

// /sys/class/power_supply 下的所有条目
QFileInfoList entries()
{
    QDir dir(QStringLiteral("/sys/class/power_supply"));
    return dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
}

QString typeOf(const QFileInfo &fi)
{
    return slurp(fi.filePath() + QStringLiteral("/type"));
}

bool acOnline()
{
    for (const QFileInfo &fi : entries()) {
        const QString t = typeOf(fi);
        if (t == QLatin1String("Mains") || t == QLatin1String("USB")
            || t == QLatin1String("USB_C")) {
            bool ok = false;
            const QString s = slurp(fi.filePath() + QStringLiteral("/online"), &ok);
            if (ok && s == QLatin1String("1")) return true;
        }
    }
    return false;
}

} // namespace

QStringList BatteryReader::list()
{
    QStringList out;
    for (const QFileInfo &fi : entries()) {
        if (typeOf(fi) == QLatin1String("Battery")) out << fi.fileName();
    }
    return out;
}

BatteryReading BatteryReader::read(const QString &preferred)
{
    BatteryReading r;
    const QStringList bats = list();
    if (bats.isEmpty()) {
        r.error = QStringLiteral("未在 /sys/class/power_supply 找到 type=Battery 的设备");
        return r;
    }

    QString name;
    if (!preferred.isEmpty() && bats.contains(preferred)) {
        name = preferred;
    } else {
        // 优先选 present=1 并且有 capacity 的那块
        for (const QString &b : bats) {
            const QString base = QStringLiteral("/sys/class/power_supply/") + b;
            if (slurp(base + QStringLiteral("/present")) == QLatin1String("1")
                && QFile::exists(base + QStringLiteral("/capacity"))) {
                name = b;
                break;
            }
        }
        if (name.isEmpty()) name = bats.first();
    }

    const QString base = QStringLiteral("/sys/class/power_supply/") + name;
    Sample s;
    s.epoch = QDateTime::currentSecsSinceEpoch();
    s.status = slurp(base + QStringLiteral("/status"));
    if (s.status.isEmpty()) s.status = QStringLiteral("Unknown");
    s.onAc = acOnline();

    qint64 v = 0;
    if (readInt(base + QStringLiteral("/voltage_now"), &v) && v > 0) s.voltageMv = int(v / 1000);
    if (readInt(base + QStringLiteral("/power_now"), &v) && v > 0) {
        s.powerMw = int(v / 1000);
    } else if (readInt(base + QStringLiteral("/current_now"), &v) && v > 0 && s.voltageMv > 0) {
        // µA * µV / 1e6 = µW
        s.powerMw = int(double(v) * double(s.voltageMv) * 1000.0 / 1e6);
    }

    qint64 en = 0, ef = 0;
    if (!readInt(base + QStringLiteral("/energy_now"), &en)) {
        qint64 ch = 0;
        if (readInt(base + QStringLiteral("/charge_now"), &ch) && s.voltageMv > 0)
            en = ch * s.voltageMv / 1000000;  // µAh * µV / 1e6 = µWh
    }
    if (!readInt(base + QStringLiteral("/energy_full"), &ef)) {
        qint64 ch = 0;
        if (readInt(base + QStringLiteral("/charge_full"), &ch) && s.voltageMv > 0)
            ef = ch * s.voltageMv / 1000000;
    }
    if (ef == 0) {
        qint64 ch = 0;
        if (readInt(base + QStringLiteral("/energy_full_design"), &ch)) ef = ch;
    }
    if (en > 0) s.energyNowWh = double(en) / 1e6;
    if (ef > 0) s.energyFullWh = double(ef) / 1e6;

    if (readInt(base + QStringLiteral("/capacity"), &v) && v >= 0) {
        s.capacity = int(v);
    } else if (s.energyNowWh > 0 && s.energyFullWh > 0) {
        s.capacity = int(std::lround(100.0 * s.energyNowWh / s.energyFullWh));
    }

    if (s.capacity < 0) {
        r.error = QStringLiteral("无法从 %1 读取容量").arg(base);
        return r;
    }

    r.ok = true;
    r.sample = s;
    r.source = base;
    return r;
}

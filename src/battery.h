#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

// 一次电池采样
struct Sample {
    qint64 epoch = 0;        // Unix 秒
    int capacity = -1;       // 0..100 (%)
    QString status;          // Charging / Discharging / Full / Not charging / Unknown
    bool onAc = false;       // 是否接着电源
    int voltageMv = -1;      // mV
    int powerMw = -1;        // mW（充电/放电功率，取绝对值）
    double energyNowWh = -1; // Wh
    double energyFullWh = -1;// Wh

    bool valid() const { return epoch > 0 && capacity >= 0; }
    QDateTime time() const { return QDateTime::fromSecsSinceEpoch(epoch); }
    bool charging() const { return status == QLatin1String("Charging"); }
    bool discharging() const { return status == QLatin1String("Discharging"); }
    bool full() const { return status == QLatin1String("Full"); }

    double exactPct() const
    {
        if (energyNowWh > 0.0 && energyFullWh > 0.0) {
            return qBound(0.0, 100.0 * energyNowWh / energyFullWh, 100.0);
        }
        return qBound(0.0, double(capacity), 100.0);
    }

    double powerW() const { return powerMw > 0 ? powerMw / 1000.0 : -1.0; }
    double voltageV() const { return voltageMv > 0 ? voltageMv / 1000.0 : -1.0; }
};

struct BatteryReading {
    bool ok = false;
    Sample sample;
    QString error;
    QString source;  // 例如 /sys/class/power_supply/BAT1
};

// 只读 /sys/class/power_supply 下的数据
class BatteryReader {
public:
    // 所有 type == Battery 的设备名
    static QStringList list();
    // 读取一块电池（preferred 为空则自动挑选）
    static BatteryReading read(const QString &preferred = QString());
};

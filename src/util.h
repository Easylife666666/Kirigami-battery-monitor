#pragma once

#include <QColor>
#include <QString>
#include <QtMath>

// 状态中文名
inline QString statusZh(const QString &s)
{
    if (s == QLatin1String("Charging")) return QStringLiteral("充电中");
    if (s == QLatin1String("Discharging")) return QStringLiteral("放电中");
    if (s == QLatin1String("Full")) return QStringLiteral("已充满");
    if (s == QLatin1String("Not charging")) return QStringLiteral("未充电");
    if (s.isEmpty() || s == QLatin1String("Unknown")) return QStringLiteral("未知");
    return s;
}

inline QColor statusColor(const QString &s)
{
    if (s == QLatin1String("Charging")) return QColor(0x46, 0xd1, 0x8a);
    if (s == QLatin1String("Discharging")) return QColor(0xf5, 0xb3, 0x4a);
    if (s == QLatin1String("Full")) return QColor(0x38, 0xbd, 0xf8);
    return QColor(0x8b, 0x9c, 0xb1);
}

// 秒 -> "3 小时 12 分"
inline QString fmtSpan(qint64 secs)
{
    if (secs < 60) return QStringLiteral("%1 秒").arg(secs);
    qint64 m = secs / 60;
    if (m < 60) return QStringLiteral("%1 分钟").arg(m);
    qint64 h = m / 60;
    m %= 60;
    if (h < 24) {
        if (m == 0) return QStringLiteral("%1 小时").arg(h);
        return QStringLiteral("%1 小时 %2 分").arg(h).arg(m);
    }
    const qint64 d = h / 24;
    h %= 24;
    if (h == 0) return QStringLiteral("%1 天").arg(d);
    return QStringLiteral("%1 天 %2 小时").arg(d).arg(h);
}

// 小时（浮点）-> "1 小时 12 分" / "48 分钟"
inline QString fmtHours(double hours)
{
    if (hours <= 0 || hours > 1000) return QString();
    const qint64 totalMin = qint64(std::lround(hours * 60.0));
    if (totalMin < 60) return QStringLiteral("%1 分钟").arg(totalMin);
    return fmtSpan(totalMin * 60);
}

// 采样间隔 -> "5 分钟" / "30 秒"
inline QString fmtInterval(int sec)
{
    if (sec % 60 == 0) return QStringLiteral("%1 分钟").arg(sec / 60);
    return QStringLiteral("%1 秒").arg(sec);
}

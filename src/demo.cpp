#include "demo.h"

#include "store.h"

#include <QDateTime>
#include <QVector>
#include <cmath>
#include <cstdio>

namespace {

struct Segment {
    qint64 from;      // 相对 now 的秒偏移（负数）
    qint64 to;
    int capFrom;
    int capTo;
    const char *status;
    double wattFrom;
    double wattTo;
};

} // namespace

int writeDemoData(const QString &dataDir, int intervalSec)
{
    if (intervalSec < 1) intervalSec = 300;

    SampleStore store(dataDir);
    if (!store.ensureDir()) {
        std::fprintf(stderr, "无法创建目录 %s\n", qPrintable(dataDir));
        return 1;
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 start = now - 24 * 3600;

    // 放电 9h → 关机 4h → 放电 3h → 休眠 25min → 充电 7h35m
    const QVector<Segment> segs{
        {-24 * 3600, -15 * 3600, 92, 34, "Discharging", 16.5, 19.0},
        {-11 * 3600, -8 * 3600, 31, 19, "Discharging", 14.0, 16.0},
        {-std::lround(7.4 * 3600), 0, 19, 78, "Charging", 22.8, 21.2},
    };

    QVector<Sample> out;
    const qint64 first = ((start + intervalSec - 1) / intervalSec) * intervalSec;
    for (qint64 t = first; t <= now; t += intervalSec) {
        for (const Segment &sg : segs) {
            const qint64 a = now + sg.from;
            const qint64 b = now + sg.to;
            if (t < a || t > b) continue;
            const double span = double(qMax<qint64>(1, b - a));
            const double f = qBound(0.0, double(t - a) / span, 1.0);
            Sample s;
            s.epoch = t;
            s.status = QString::fromLatin1(sg.status);
            s.capacity = int(std::lround(sg.capFrom + (sg.capTo - sg.capFrom) * f));
            s.onAc = s.charging();
            s.powerMw = int(std::lround((sg.wattFrom + (sg.wattTo - sg.wattFrom) * f) * 1000.0));
            s.voltageMv = s.charging()
                              ? int(std::lround((7550 + 650 * f)))
                              : int(std::lround((8050 - 600 * f)));
            s.energyFullWh = 41.47;
            s.energyNowWh = 41.47 * s.capacity / 100.0;
            out << s;
            break;
        }
    }

    if (!store.writeAll(out, intervalSec)) {
        std::fprintf(stderr, "写入演示数据失败\n");
        return 1;
    }
    std::printf("已生成 %d 条演示数据 -> %s\n", int(out.size()), qPrintable(store.filePath()));
    return 0;
}

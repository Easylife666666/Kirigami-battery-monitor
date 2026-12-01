#pragma once

#include <QString>

// 后台采集器：每 interval 秒读一次 /sys 并追加到 CSV。
// 用 flock 保证同一数据目录只有一个实例。
namespace monitor {

bool collectorAlive(const QString &dataDir);
// 采集器是不是跑在 systemd 单元里（读 /proc/<pid>/cgroup），空串表示不是
QString collectorSupervisor(const QString &dataDir);
int runCollector(const QString &dataDir, int intervalSec, bool onceOnly);
bool startCollectorDetached(const QString &dataDir, int intervalSec, QString *err);
bool stopCollector(const QString &dataDir, QString *msg);

} // namespace monitor

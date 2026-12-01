#pragma once

#include <QString>

// 生成一份 24 小时的演示数据（含关机空档、放电、充电），方便无历史数据时看图表效果
int writeDemoData(const QString &dataDir, int intervalSec);

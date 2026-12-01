#pragma once

#include "battery.h"

#include <QString>
#include <QVector>

// CSV 采样存储：<dir>/battery.csv
// 首行注释记录采样间隔，方便图表判断“空档”阈值。
class SampleStore {
public:
    explicit SampleStore(QString dir);

    QString dir() const { return m_dir; }
    QString filePath() const;
    QString lockPath() const;
    QString pidPath() const;
    QString statePath() const;
    QString logPath() const;

    bool ensureDir() const;

    void setIntervalForHeader(int sec) { m_interval = sec; }
    int interval() const;  // 从文件头读，缺省 300

    bool load(QVector<Sample> &out, int maxDays = 8) const;
    bool append(const Sample &s);
    bool writeAll(const QVector<Sample> &samples, int intervalSec);
    void prune(int keepDays);

private:
    QString m_dir;
    int m_interval = 300;
};

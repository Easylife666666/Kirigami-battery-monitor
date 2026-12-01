#pragma once

#include "battery.h"
#include "store.h"

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QVector>

class QTimer;

class MonitorBackend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int windowHours READ windowHours NOTIFY dataChanged)
    Q_PROPERTY(qint64 syncedHoverEpoch READ syncedHoverEpoch NOTIFY syncedHoverEpochChanged)
    Q_PROPERTY(int dataVersion READ dataVersion NOTIFY dataChanged)

    Q_PROPERTY(QString capText READ capText NOTIFY dataChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY dataChanged)
    Q_PROPERTY(QString statusKind READ statusKind NOTIFY dataChanged)
    Q_PROPERTY(QString offlineText READ offlineText NOTIFY dataChanged)
    Q_PROPERTY(QString estimateLabel READ estimateLabel NOTIFY dataChanged)
    Q_PROPERTY(QString estimateText READ estimateText NOTIFY dataChanged)

    Q_PROPERTY(QString powerNowText READ powerNowText NOTIFY dataChanged)
    Q_PROPERTY(QString avgDisText READ avgDisText NOTIFY dataChanged)
    Q_PROPERTY(QString avgChgText READ avgChgText NOTIFY dataChanged)
    Q_PROPERTY(QString acText READ acText NOTIFY dataChanged)

    Q_PROPERTY(QString voltNowText READ voltNowText NOTIFY dataChanged)
    Q_PROPERTY(QString energyNowText READ energyNowText NOTIFY dataChanged)
    Q_PROPERTY(QString energyFullText READ energyFullText NOTIFY dataChanged)
    Q_PROPERTY(QString coverageText READ coverageText NOTIFY dataChanged)

public:
    MonitorBackend(const QString &dataDir, int defaultIntervalSec, QObject *parent = nullptr);

    int windowHours() const { return m_windowHours; }
    qint64 syncedHoverEpoch() const { return m_syncedHoverEpoch; }
    int dataVersion() const { return m_dataVersion; }

    QString capText() const { return m_capText; }
    QString statusText() const { return m_statusText; }
    QString statusKind() const { return m_statusKind; }
    QString offlineText() const { return m_offlineText; }
    QString estimateLabel() const { return m_estimateLabel; }
    QString estimateText() const { return m_estimateText; }

    QString powerNowText() const { return m_powerNowText; }
    QString avgDisText() const { return m_avgDisText; }
    QString avgChgText() const { return m_avgChgText; }
    QString acText() const { return m_acText; }

    QString voltNowText() const { return m_voltNowText; }
    QString energyNowText() const { return m_energyNowText; }
    QString energyFullText() const { return m_energyFullText; }
    QString coverageText() const { return m_coverageText; }

    Q_INVOKABLE void setWindowHours(int hours);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void sampleNow();
    Q_INVOKABLE void setSyncedHoverEpoch(qint64 epoch);

    const QVector<Sample> &samples() const { return m_samples; }
    qint64 nowEpoch() const { return m_nowEpoch; }
    qint64 windowSecs() const { return qint64(m_windowHours) * 3600; }
    int intervalSec() const { return m_intervalSec; }

signals:
    void dataChanged();
    void syncedHoverEpochChanged();

private slots:
    void onPollTick();

private:
    void loadFromStore();
    void recomputeSummary();

    SampleStore m_store;
    QString m_dataDir;
    int m_defaultInterval = 300;
    int m_intervalSec = 300;
    int m_windowHours = 24;
    qint64 m_syncedHoverEpoch = -1;
    int m_dataVersion = 0;

    QVector<Sample> m_samples;
    qint64 m_nowEpoch = 0;
    QDateTime m_lastMtime;
    qint64 m_lastSize = -1;
    qint64 m_lastWallTick = 0;
    QTimer *m_timer = nullptr;

    QString m_capText = QStringLiteral("--");
    QString m_statusText = QStringLiteral("--");
    QString m_statusKind = QStringLiteral("other");
    QString m_offlineText = QStringLiteral("--");
    QString m_estimateLabel = QStringLiteral("预计续航");
    QString m_estimateText = QStringLiteral("--");

    QString m_powerNowText = QStringLiteral("--");
    QString m_avgDisText = QStringLiteral("--");
    QString m_avgChgText = QStringLiteral("--");
    QString m_acText = QStringLiteral("--");

    QString m_voltNowText = QStringLiteral("--");
    QString m_energyNowText = QStringLiteral("--");
    QString m_energyFullText = QStringLiteral("--");
    QString m_coverageText = QStringLiteral("--");
};

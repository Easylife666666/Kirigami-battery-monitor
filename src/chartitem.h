#pragma once

#include "backend.h"

#include <QColor>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVector>

class BatteryChartItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QObject *monitor READ backend WRITE setBackend NOTIFY backendChanged)
    Q_PROPERTY(int dataVersion READ dataVersion WRITE setDataVersion NOTIFY dataVersionChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)

    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor gridColor READ gridColor WRITE setGridColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor positiveColor READ positiveColor WRITE setPositiveColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor neutralColor READ neutralColor WRITE setNeutralColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor highlightColor READ highlightColor WRITE setHighlightColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor negativeColor READ negativeColor WRITE setNegativeColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor voltageColor READ voltageColor WRITE setVoltageColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor bridgeColor READ bridgeColor WRITE setBridgeColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor powerChargeColor READ powerChargeColor WRITE setPowerChargeColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor powerDischargeColor READ powerDischargeColor WRITE setPowerDischargeColor NOTIFY appearanceChanged)

    Q_PROPERTY(qint64 syncedHoverEpoch READ syncedHoverEpoch WRITE setSyncedHoverEpoch NOTIFY syncedHoverEpochChanged)
    Q_PROPERTY(double simulatedHoverRelX READ simulatedHoverRelX WRITE setSimulatedHoverRelX NOTIFY simulatedHoverRelXChanged)

public:
    explicit BatteryChartItem(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    QObject *backend() const { return m_backend; }
    void setBackend(QObject *obj);

    int dataVersion() const { return m_dataVersion; }
    void setDataVersion(int v);

    QString mode() const { return m_mode; }
    void setMode(const QString &m);

    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor &c);

    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &c);

    QColor gridColor() const { return m_gridColor; }
    void setGridColor(const QColor &c);

    QColor positiveColor() const { return m_positiveColor; }
    void setPositiveColor(const QColor &c);

    QColor neutralColor() const { return m_neutralColor; }
    void setNeutralColor(const QColor &c);

    QColor highlightColor() const { return m_highlightColor; }
    void setHighlightColor(const QColor &c);

    QColor negativeColor() const { return m_negativeColor; }
    void setNegativeColor(const QColor &c);

    QColor voltageColor() const { return m_voltageColor; }
    void setVoltageColor(const QColor &c);

    QColor bridgeColor() const { return m_bridgeColor; }
    void setBridgeColor(const QColor &c);

    QColor powerChargeColor() const { return m_powerChargeColor; }
    void setPowerChargeColor(const QColor &c);

    QColor powerDischargeColor() const { return m_powerDischargeColor; }
    void setPowerDischargeColor(const QColor &c);

    qint64 syncedHoverEpoch() const { return m_syncedHoverEpoch; }
    void setSyncedHoverEpoch(qint64 epoch);

    double simulatedHoverRelX() const { return m_simHoverRelX; }
    void setSimulatedHoverRelX(double relX);

signals:
    void backendChanged();
    void dataVersionChanged();
    void modeChanged();
    void appearanceChanged();
    void syncedHoverEpochChanged();
    void simulatedHoverRelXChanged();

protected:
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;

private:
    enum class ChartMode { Battery, Power, Voltage };
    enum class VisualState { Charging, Discharging, Full };

    struct SubRun {
        VisualState state = VisualState::Discharging;
        QVector<Sample> pts;
    };

    struct ContigRun {
        QVector<Sample> allPts;
        QVector<SubRun> subRuns;
    };

    struct Gap {
        Sample from;
        Sample to;
    };

    void rebuildSeries();
    QRectF plotRect() const;
    double xForEpoch(qint64 epoch, const QRectF &pr) const;
    double yForValue(double val, const QRectF &pr) const;
    double valueOf(const Sample &s) const;
    bool hasValidValue(const Sample &s) const;
    QColor colorForState(VisualState st) const;
    QColor powerColorForState(VisualState st) const;
    VisualState stateOf(const Sample &s) const;
    const Sample *nearestSampleToX(double targetX, const QRectF &pr, double maxPx = 42.0) const;
    const Sample *nearestSampleToEpoch(qint64 epoch) const;

    MonitorBackend *m_backend = nullptr;
    int m_dataVersion = -1;
    QString m_mode = QStringLiteral("battery");
    ChartMode m_chartMode = ChartMode::Battery;

    QColor m_backgroundColor = QColor(0x14, 0x16, 0x18);
    QColor m_textColor = QColor(0xef, 0xf0, 0xf1);
    QColor m_gridColor = QColor(0x31, 0x36, 0x3b);
    QColor m_positiveColor = QColor(0x27, 0xae, 0x60);
    QColor m_neutralColor = QColor(0xf6, 0x74, 0x00);
    QColor m_highlightColor = QColor(0x3d, 0xae, 0xe9);
    QColor m_negativeColor = QColor(0xda, 0x44, 0x53);
    QColor m_voltageColor = QColor(0x9b, 0x59, 0xb6);
    QColor m_bridgeColor = QColor(0x7f, 0x8c, 0x8d);
    QColor m_powerChargeColor = QColor(0x38, 0xbd, 0xf8);
    QColor m_powerDischargeColor = QColor(0xec, 0x5f, 0x67);

    qint64 m_nowEpoch = 0;
    qint64 m_startEpoch = 0;
    qint64 m_windowSecs = 86400;
    int m_intervalSec = 300;
    bool m_hasData = false;

    QVector<Sample> m_windowSamples;
    QVector<ContigRun> m_runs;
    QVector<Gap> m_gaps;
    double m_yMin = 0.0;
    double m_yMax = 100.0;
    double m_yStep = 25.0;

    bool m_hoverActive = false;
    double m_hoverX = -1.0;
    qint64 m_syncedHoverEpoch = -1;
    double m_simHoverRelX = -1.0;
};

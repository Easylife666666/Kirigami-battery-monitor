#include "chartitem.h"

#include "util.h"

#include <QFontMetrics>
#include <QGuiApplication>
#include <QHoverEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace {

QPainterPath buildSmoothPath(const QVector<QPointF> &pts)
{
    QPainterPath path;
    const int n = pts.size();
    if (n == 0) return path;
    path.moveTo(pts.first());
    if (n == 1) return path;
    if (n == 2) {
        path.lineTo(pts.at(1));
        return path;
    }

    QVector<double> dx(n - 1);
    QVector<double> dy(n - 1);
    QVector<double> slope(n - 1);
    for (int i = 0; i < n - 1; ++i) {
        dx[i] = pts.at(i + 1).x() - pts.at(i).x();
        dy[i] = pts.at(i + 1).y() - pts.at(i).y();
        slope[i] = (dx[i] > 1e-6) ? (dy[i] / dx[i]) : 0.0;
    }

    QVector<double> m(n, 0.0);
    m[0] = slope[0];
    m[n - 1] = slope[n - 2];
    for (int i = 1; i < n - 1; ++i) {
        if (slope[i - 1] * slope[i] <= 0.0) {
            m[i] = 0.0;
        } else {
            m[i] = 0.5 * (slope[i - 1] + slope[i]);
        }
    }

    for (int i = 0; i < n - 1; ++i) {
        if (std::abs(slope[i]) < 1e-9) {
            m[i] = 0.0;
            m[i + 1] = 0.0;
            continue;
        }
        const double a = m[i] / slope[i];
        const double b = m[i + 1] / slope[i];
        const double h = std::hypot(a, b);
        if (h > 3.0) {
            const double t = 3.0 / h;
            m[i] = t * a * slope[i];
            m[i + 1] = t * b * slope[i];
        }
    }

    for (int i = 0; i < n - 1; ++i) {
        const double h = dx[i];
        if (h <= 1e-6) {
            path.lineTo(pts.at(i + 1));
            continue;
        }
        const QPointF p0 = pts.at(i);
        const QPointF p1 = pts.at(i + 1);
        const QPointF c1(p0.x() + h / 3.0, p0.y() + m[i] * h / 3.0);
        const QPointF c2(p1.x() - h / 3.0, p1.y() - m[i + 1] * h / 3.0);
        path.cubicTo(c1, c2, p1);
    }
    return path;
}

qint64 tickStepForWindow(qint64 windowSecs)
{
    if (windowSecs <= 3600) return 900;
    if (windowSecs <= 3 * 3600) return 1800;
    if (windowSecs <= 6 * 3600) return 3600;
    if (windowSecs <= 12 * 3600) return 7200;
    if (windowSecs <= 24 * 3600) return 14400;
    if (windowSecs <= 72 * 3600) return 43200;
    return 86400;
}

QString formatTickLabel(qint64 epoch, qint64 windowSecs)
{
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(epoch);
    if (windowSecs > 72 * 3600) {
        return dt.toString(QStringLiteral("MM-dd"));
    }
    if (windowSecs > 24 * 3600) {
        if (dt.time().hour() == 0 && dt.time().minute() == 0) {
            return dt.toString(QStringLiteral("MM-dd"));
        }
        return dt.toString(QStringLiteral("HH:mm"));
    }
    return dt.toString(QStringLiteral("HH:mm"));
}

} // namespace

BatteryChartItem::BatteryChartItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setFillColor(Qt::transparent);
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(true);
}

void BatteryChartItem::setBackend(QObject *obj)
{
    auto *b = qobject_cast<MonitorBackend *>(obj);
    if (m_backend == b) return;
    m_backend = b;
    emit backendChanged();
    rebuildSeries();
    update();
}

void BatteryChartItem::setDataVersion(int v)
{
    if (m_dataVersion == v) return;
    m_dataVersion = v;
    emit dataVersionChanged();
    rebuildSeries();
    update();
}

void BatteryChartItem::setMode(const QString &m)
{
    if (m_mode == m) return;
    m_mode = m;
    if (m == QLatin1String("power")) m_chartMode = ChartMode::Power;
    else if (m == QLatin1String("voltage")) m_chartMode = ChartMode::Voltage;
    else m_chartMode = ChartMode::Battery;
    emit modeChanged();
    rebuildSeries();
    update();
}

void BatteryChartItem::setBackgroundColor(const QColor &c)
{
    if (m_backgroundColor == c) return;
    m_backgroundColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setTextColor(const QColor &c)
{
    if (m_textColor == c) return;
    m_textColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setGridColor(const QColor &c)
{
    if (m_gridColor == c) return;
    m_gridColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setPositiveColor(const QColor &c)
{
    if (m_positiveColor == c) return;
    m_positiveColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setNeutralColor(const QColor &c)
{
    if (m_neutralColor == c) return;
    m_neutralColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setHighlightColor(const QColor &c)
{
    if (m_highlightColor == c) return;
    m_highlightColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setNegativeColor(const QColor &c)
{
    if (m_negativeColor == c) return;
    m_negativeColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setVoltageColor(const QColor &c)
{
    if (m_voltageColor == c) return;
    m_voltageColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setBridgeColor(const QColor &c)
{
    if (m_bridgeColor == c) return;
    m_bridgeColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setPowerChargeColor(const QColor &c)
{
    if (m_powerChargeColor == c) return;
    m_powerChargeColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setPowerDischargeColor(const QColor &c)
{
    if (m_powerDischargeColor == c) return;
    m_powerDischargeColor = c;
    emit appearanceChanged();
    update();
}

void BatteryChartItem::setSyncedHoverEpoch(qint64 epoch)
{
    if (m_syncedHoverEpoch == epoch) return;
    m_syncedHoverEpoch = epoch;
    emit syncedHoverEpochChanged();
    update();
}

void BatteryChartItem::setSimulatedHoverRelX(double relX)
{
    if (qFuzzyCompare(m_simHoverRelX + 1.0, relX + 1.0)) return;
    m_simHoverRelX = relX;
    emit simulatedHoverRelXChanged();
    if (m_backend && m_hasData && relX >= 0.0 && relX <= 1.0) {
        const QRectF pr = plotRect();
        const double tx = pr.left() + relX * pr.width();
        if (const Sample *s = nearestSampleToX(tx, pr, 1e9)) {
            m_backend->setSyncedHoverEpoch(s->epoch);
        }
    }
    update();
}

BatteryChartItem::VisualState BatteryChartItem::stateOf(const Sample &s) const
{
    if (s.charging()) return VisualState::Charging;
    if (s.full()) return VisualState::Full;
    return VisualState::Discharging;
}

QColor BatteryChartItem::colorForState(VisualState st) const
{
    switch (st) {
    case VisualState::Charging: return m_positiveColor;
    case VisualState::Full: return m_highlightColor;
    case VisualState::Discharging: return m_neutralColor;
    }
    return m_neutralColor;
}

QColor BatteryChartItem::powerColorForState(VisualState st) const
{
    switch (st) {
    case VisualState::Charging:
    case VisualState::Full:
        return m_powerChargeColor;
    case VisualState::Discharging:
        return m_powerDischargeColor;
    }
    return m_powerDischargeColor;
}

bool BatteryChartItem::hasValidValue(const Sample &s) const
{
    switch (m_chartMode) {
    case ChartMode::Battery: return s.valid();
    case ChartMode::Power: return s.valid() && s.powerMw > 0;
    case ChartMode::Voltage: return s.valid() && s.voltageMv > 0;
    }
    return false;
}

double BatteryChartItem::valueOf(const Sample &s) const
{
    switch (m_chartMode) {
    case ChartMode::Battery: return s.exactPct();
    case ChartMode::Power: return s.powerW();
    case ChartMode::Voltage: return s.voltageV();
    }
    return 0.0;
}

void BatteryChartItem::rebuildSeries()
{
    m_windowSamples.clear();
    m_runs.clear();
    m_gaps.clear();
    m_hasData = false;

    if (m_chartMode == ChartMode::Battery) {
        m_yMin = 0.0;
        m_yMax = 100.0;
        m_yStep = 25.0;
    } else if (m_chartMode == ChartMode::Power) {
        m_yMin = 0.0;
        m_yMax = 30.0;
        m_yStep = 10.0;
    } else {
        m_yMin = 7.0;
        m_yMax = 8.5;
        m_yStep = 0.5;
    }

    if (!m_backend) return;

    const QVector<Sample> &rawSamples = m_backend->samples();
    m_nowEpoch = m_backend->nowEpoch();
    m_windowSecs = qMax<qint64>(600, m_backend->windowSecs());
    m_intervalSec = qBound(30, m_backend->intervalSec(), 7200);
    m_startEpoch = m_nowEpoch - m_windowSecs;

    if (rawSamples.isEmpty() || m_nowEpoch <= m_startEpoch) return;

    const qint64 gapThresh = qMax<qint64>(900, qint64(m_intervalSec) * 2);

    QVector<Sample> inWindow;
    const Sample *justBefore = nullptr;
    for (const Sample &s : rawSamples) {
        if (!s.valid() || s.epoch > m_nowEpoch) continue;
        if (s.epoch < m_startEpoch) {
            if (s.epoch >= m_startEpoch - gapThresh) justBefore = &s;
            continue;
        }
        inWindow << s;
    }
    if (inWindow.isEmpty()) return;

    m_windowSamples = inWindow;
    m_hasData = true;

    double maxW = 0.0;
    double minV = 1e9;
    double maxV = -1e9;
    int cntV = 0;

    for (const Sample &s : inWindow) {
        if (s.powerW() > 0.0) maxW = qMax(maxW, s.powerW());
        if (s.voltageV() > 0.0) {
            minV = qMin(minV, s.voltageV());
            maxV = qMax(maxV, s.voltageV());
            ++cntV;
        }
    }

    if (m_chartMode == ChartMode::Power) {
        const double target = qMax(6.0, maxW * 1.15);
        const double steps[] = {2.0, 3.0, 5.0, 10.0, 15.0, 20.0, 30.0};
        double chosen = 10.0;
        for (double st : steps) {
            if (st * 3.0 >= target) {
                chosen = st;
                break;
            }
        }
        m_yMin = 0.0;
        m_yStep = chosen;
        m_yMax = chosen * 3.0;
    } else if (m_chartMode == ChartMode::Voltage && cntV > 0) {
        double lo = qMax(0.0, std::floor((minV - 0.15) * 2.0) / 2.0);
        double hi = std::ceil((maxV + 0.15) * 2.0) / 2.0;
        if (hi - lo < 1.5) hi = lo + 1.5;
        const double step = std::ceil(((hi - lo) / 3.0) * 2.0) / 2.0;
        m_yMin = lo;
        m_yStep = qMax(0.5, step);
        m_yMax = m_yMin + m_yStep * 3.0;
    }

    QVector<Sample> curveSamples;
    if (justBefore && (inWindow.first().epoch - justBefore->epoch) <= gapThresh) {
        const Sample &a = *justBefore;
        const Sample &b = inWindow.first();
        const double span = double(qMax<qint64>(1, b.epoch - a.epoch));
        const double f = qBound(0.0, double(m_startEpoch - a.epoch) / span, 1.0);
        Sample clipped = b;
        clipped.epoch = m_startEpoch;
        const double pct = a.exactPct() + (b.exactPct() - a.exactPct()) * f;
        clipped.capacity = int(std::lround(pct));
        if (a.energyFullWh > 0.0 && b.energyFullWh > 0.0) {
            clipped.energyFullWh = b.energyFullWh;
            clipped.energyNowWh = clipped.energyFullWh * pct / 100.0;
        }
        if (a.powerMw > 0 && b.powerMw > 0) {
            clipped.powerMw = int(std::lround(a.powerMw + (b.powerMw - a.powerMw) * f));
        }
        if (a.voltageMv > 0 && b.voltageMv > 0) {
            clipped.voltageMv = int(std::lround(a.voltageMv + (b.voltageMv - a.voltageMv) * f));
        }
        curveSamples << clipped;
    }
    curveSamples += inWindow;

    QVector<QVector<Sample>> rawRuns;
    QVector<Sample> curRun;
    for (const Sample &s : curveSamples) {
        if (!curRun.isEmpty() && (s.epoch - curRun.last().epoch) > gapThresh) {
            m_gaps << Gap{curRun.last(), s};
            rawRuns << curRun;
            curRun.clear();
        }
        curRun << s;
    }
    if (!curRun.isEmpty()) rawRuns << curRun;

    for (const auto &run : rawRuns) {
        ContigRun cr;
        cr.allPts = run;
        if (run.isEmpty()) continue;

        if (m_chartMode == ChartMode::Battery || m_chartMode == ChartMode::Power) {
            SubRun sub;
            sub.state = stateOf(run.first());
            sub.pts << run.first();
            for (int i = 1; i < run.size(); ++i) {
                const Sample &s = run.at(i);
                const VisualState st = stateOf(s);
                if (st != sub.state) {
                    sub.pts << s;
                    cr.subRuns << sub;
                    sub = SubRun{};
                    sub.state = st;
                    sub.pts << run.at(i - 1) << s;
                } else {
                    sub.pts << s;
                }
            }
            cr.subRuns << sub;
        } else {
            SubRun sub;
            sub.pts = run;
            cr.subRuns << sub;
        }
        m_runs << cr;
    }
}

QRectF BatteryChartItem::plotRect() const
{
    const double left = 46.0;
    const double right = 10.0;
    const double top = 8.0;
    const double bottom = 22.0;
    return QRectF(left, top, qMax(10.0, width() - left - right), qMax(10.0, height() - top - bottom));
}

double BatteryChartItem::xForEpoch(qint64 epoch, const QRectF &pr) const
{
    const double span = double(qMax<qint64>(1, m_nowEpoch - m_startEpoch));
    const double f = double(epoch - m_startEpoch) / span;
    return pr.left() + f * pr.width();
}

double BatteryChartItem::yForValue(double val, const QRectF &pr) const
{
    const double span = qMax(1e-6, m_yMax - m_yMin);
    const double f = qBound(0.0, (val - m_yMin) / span, 1.0);
    return pr.bottom() - f * pr.height();
}

const Sample *BatteryChartItem::nearestSampleToX(double targetX, const QRectF &pr, double maxPx) const
{
    const Sample *nearest = nullptr;
    double bestDist = 1e18;
    for (const Sample &s : m_windowSamples) {
        if (!hasValidValue(s)) continue;
        const double sx = xForEpoch(s.epoch, pr);
        const double d = std::abs(sx - targetX);
        if (d < bestDist) {
            bestDist = d;
            nearest = &s;
        }
    }
    return (bestDist <= maxPx) ? nearest : nullptr;
}

const Sample *BatteryChartItem::nearestSampleToEpoch(qint64 epoch) const
{
    if (epoch <= 0) return nullptr;
    const Sample *nearest = nullptr;
    qint64 bestDist = 1LL << 60;
    const qint64 maxDiff = qMax<qint64>(900, qint64(m_intervalSec) * 2);
    for (const Sample &s : m_windowSamples) {
        if (!hasValidValue(s)) continue;
        const qint64 d = std::abs(s.epoch - epoch);
        if (d < bestDist) {
            bestDist = d;
            nearest = &s;
        }
    }
    return (bestDist <= maxDiff) ? nearest : nullptr;
}

void BatteryChartItem::hoverMoveEvent(QHoverEvent *event)
{
    m_hoverActive = true;
    m_hoverX = event->position().x();
    const QRectF pr = plotRect();
    if (m_backend && m_hoverX >= pr.left() && m_hoverX <= pr.right()) {
        bool inGap = false;
        for (const Gap &g : m_gaps) {
            const double gx1 = xForEpoch(g.from.epoch, pr);
            const double gx2 = xForEpoch(g.to.epoch, pr);
            if (gx2 - gx1 >= 10.0 && m_hoverX > gx1 + 3.0 && m_hoverX < gx2 - 3.0) {
                inGap = true;
                break;
            }
        }
        if (inGap) {
            const double frac = qBound(0.0, (m_hoverX - pr.left()) / pr.width(), 1.0);
            const qint64 approxEpoch = m_startEpoch + qint64(std::llround(frac * double(m_nowEpoch - m_startEpoch)));
            m_backend->setSyncedHoverEpoch(approxEpoch);
        } else if (const Sample *s = nearestSampleToX(m_hoverX, pr)) {
            m_backend->setSyncedHoverEpoch(s->epoch);
        } else {
            m_backend->setSyncedHoverEpoch(-1);
        }
    } else if (m_backend) {
        m_backend->setSyncedHoverEpoch(-1);
    }
    update();
}

void BatteryChartItem::hoverLeaveEvent(QHoverEvent *event)
{
    Q_UNUSED(event);
    m_hoverActive = false;
    if (m_backend) m_backend->setSyncedHoverEpoch(-1);
    update();
}

void BatteryChartItem::paint(QPainter *p)
{
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF pr = plotRect();

    QFont smallFont = QGuiApplication::font();
    const double basePt = smallFont.pointSizeF() > 0.0 ? smallFont.pointSizeF() : 10.0;
    smallFont.setPointSizeF(basePt * 0.85);
    const QFontMetrics fm(smallFont);
    p->setFont(smallFont);

    QColor yLabelCol = m_textColor;
    yLabelCol.setAlphaF(0.75);
    QColor xLabelCol = m_textColor;
    xLabelCol.setAlphaF(0.65);

    // 1. Horizontal gridlines only
    const int stepsCount = qMax(1, int(std::lround((m_yMax - m_yMin) / m_yStep)));
    for (int i = 0; i <= stepsCount; ++i) {
        const double val = m_yMin + i * m_yStep;
        const double y = yForValue(val, pr);
        p->setPen(QPen(m_gridColor, 1.0));
        p->drawLine(QPointF(pr.left(), y), QPointF(pr.right(), y));

        QString lbl;
        if (m_chartMode == ChartMode::Battery) {
            lbl = QStringLiteral("%1%").arg(qRound(val));
        } else if (m_chartMode == ChartMode::Power) {
            lbl = QStringLiteral("%1 W").arg(qRound(val));
        } else {
            lbl = QStringLiteral("%1 V").arg(val, 0, 'f', 1);
        }

        p->setPen(yLabelCol);
        p->drawText(QRectF(0.0, y - 9.0, pr.left() - 5.0, 18.0), Qt::AlignRight | Qt::AlignVCenter, lbl);
    }

    // 2. X-axis local clock labels
    const qint64 step = tickStepForWindow(m_windowSecs);
    const qint64 off = QDateTime::fromSecsSinceEpoch(m_nowEpoch).offsetFromUtc();
    const qint64 firstTick = ((m_startEpoch + off + step - 1) / step) * step - off;

    const QString nowText = QStringLiteral("现在");
    const double nowW = fm.horizontalAdvance(nowText);
    const double nowLeft = pr.right() - nowW;

    p->setPen(yLabelCol);
    p->drawText(QRectF(nowLeft - 4.0, pr.bottom() + 3.0, nowW + 4.0, 17.0),
                Qt::AlignRight | Qt::AlignVCenter, nowText);

    double lastLabelRight = pr.left() - 100.0;
    for (qint64 t = firstTick; t < m_nowEpoch; t += step) {
        const double x = xForEpoch(t, pr);
        if (x < pr.left() + 8.0 || x > pr.right() - 8.0) continue;

        const QString lbl = formatTickLabel(t, m_windowSecs);
        const double lw = fm.horizontalAdvance(lbl);
        const double lx = qBound(pr.left(), x - lw * 0.5, pr.right() - lw);
        if (lx <= lastLabelRight + 10.0) continue;
        if (lx + lw >= nowLeft - 10.0) continue;

        p->setPen(xLabelCol);
        p->drawText(QRectF(lx, pr.bottom() + 3.0, lw + 2.0, 17.0),
                    Qt::AlignHCenter | Qt::AlignVCenter, lbl);
        lastLabelRight = lx + lw;
    }

    if (!m_hasData) {
        p->setPen(xLabelCol);
        p->drawText(pr, Qt::AlignCenter, QStringLiteral("当前时间窗口内暂无采样数据"));
        return;
    }

    // 3. Calm offline gap tint
    p->save();
    p->setClipRect(pr);
    QColor gapTint = m_textColor;
    gapTint.setAlphaF(0.045);
    for (const Gap &g : m_gaps) {
        const double x1 = xForEpoch(g.from.epoch, pr);
        const double x2 = xForEpoch(g.to.epoch, pr);
        if (x2 - x1 < 1.5) continue;
        p->fillRect(QRectF(x1, pr.top(), x2 - x1, pr.height()), gapTint);
    }
    p->restore();

    // 4. Curves & calm translucent fills
    p->save();
    p->setClipRect(pr.adjusted(0.0, -2.0, 0.0, 2.0));

    for (const ContigRun &cr : m_runs) {
        for (const SubRun &sub : cr.subRuns) {
            QVector<QPointF> pts;
            pts.reserve(sub.pts.size());
            for (const Sample &s : sub.pts) {
                if (!hasValidValue(s)) continue;
                pts << QPointF(xForEpoch(s.epoch, pr), yForValue(valueOf(s), pr));
            }
            if (pts.size() < 2) continue;

            QPainterPath linePath = buildSmoothPath(pts);
            QPainterPath areaPath = linePath;
            areaPath.lineTo(pts.last().x(), pr.bottom());
            areaPath.lineTo(pts.first().x(), pr.bottom());
            areaPath.closeSubpath();

            QColor baseCol = m_highlightColor;
            if (m_chartMode == ChartMode::Battery) baseCol = colorForState(sub.state);
            else if (m_chartMode == ChartMode::Power) baseCol = powerColorForState(sub.state);
            else if (m_chartMode == ChartMode::Voltage) baseCol = m_voltageColor;

            QColor topCol = baseCol;
            topCol.setAlphaF(0.16);
            QColor botCol = baseCol;
            botCol.setAlphaF(0.05);

            QLinearGradient grad(0.0, pr.top(), 0.0, pr.bottom());
            grad.setColorAt(0.0, topCol);
            grad.setColorAt(1.0, botCol);
            p->fillPath(areaPath, grad);
        }
    }

    if (m_chartMode == ChartMode::Battery && !m_gaps.isEmpty()) {
        QPen bridgePen(m_bridgeColor, 1.3, Qt::CustomDashLine, Qt::RoundCap);
        bridgePen.setDashPattern({4.0, 4.0});
        p->setPen(bridgePen);
        p->setBrush(Qt::NoBrush);
        for (const Gap &g : m_gaps) {
            const QPointF a(xForEpoch(g.from.epoch, pr), yForValue(valueOf(g.from), pr));
            const QPointF b(xForEpoch(g.to.epoch, pr), yForValue(valueOf(g.to), pr));
            p->drawLine(a, b);
        }
    }

    for (const ContigRun &cr : m_runs) {
        for (const SubRun &sub : cr.subRuns) {
            QVector<QPointF> pts;
            pts.reserve(sub.pts.size());
            for (const Sample &s : sub.pts) {
                if (!hasValidValue(s)) continue;
                pts << QPointF(xForEpoch(s.epoch, pr), yForValue(valueOf(s), pr));
            }
            if (pts.size() < 2) continue;

            QColor strokeCol = m_highlightColor;
            if (m_chartMode == ChartMode::Battery) strokeCol = colorForState(sub.state);
            else if (m_chartMode == ChartMode::Power) strokeCol = powerColorForState(sub.state);
            else if (m_chartMode == ChartMode::Voltage) strokeCol = m_voltageColor;

            p->setPen(QPen(strokeCol, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->setBrush(Qt::NoBrush);
            p->drawPath(buildSmoothPath(pts));
        }
    }
    p->restore();

    // 5. Hover & synchronized crosshair
    bool directHover = false;
    double targetX = -1.0;
    if (m_simHoverRelX >= 0.0 && m_simHoverRelX <= 1.0) {
        directHover = true;
        targetX = pr.left() + m_simHoverRelX * pr.width();
    } else if (m_hoverActive && m_hoverX >= pr.left() && m_hoverX <= pr.right()) {
        directHover = true;
        targetX = m_hoverX;
    }

    if (!directHover && m_syncedHoverEpoch <= 0) return;

    if (directHover) {
        const Gap *hoveredGap = nullptr;
        for (const Gap &g : m_gaps) {
            const double gx1 = xForEpoch(g.from.epoch, pr);
            const double gx2 = xForEpoch(g.to.epoch, pr);
            if (gx2 - gx1 >= 10.0 && targetX > gx1 + 3.0 && targetX < gx2 - 3.0) {
                hoveredGap = &g;
                break;
            }
        }

        const Sample *nearest = hoveredGap ? nullptr : nearestSampleToX(targetX, pr);
        if (!hoveredGap && !nearest) return;

        double crossX = targetX;
        QString line1, line2, line3;
        QColor dotColor = m_bridgeColor;

        if (hoveredGap) {
            const qint64 span = hoveredGap->to.epoch - hoveredGap->from.epoch;
            line1 = QStringLiteral("离线 / 休眠时段");
            line2 = QStringLiteral("%1 → %2")
                        .arg(hoveredGap->from.time().toString(QStringLiteral("MM-dd HH:mm")),
                             hoveredGap->to.time().toString(QStringLiteral("HH:mm")));
            line3 = QStringLiteral("持续 %1 · 电量 %2% → %3%")
                        .arg(fmtSpan(span))
                        .arg(hoveredGap->from.capacity)
                        .arg(hoveredGap->to.capacity);
        } else {
            crossX = xForEpoch(nearest->epoch, pr);
            const double sy = yForValue(valueOf(*nearest), pr);
            if (m_chartMode == ChartMode::Battery) dotColor = colorForState(stateOf(*nearest));
            else if (m_chartMode == ChartMode::Power) dotColor = powerColorForState(stateOf(*nearest));
            else if (m_chartMode == ChartMode::Voltage) dotColor = m_voltageColor;
            else dotColor = m_highlightColor;

            p->setPen(QPen(m_backgroundColor, 1.5));
            p->setBrush(dotColor);
            p->drawEllipse(QPointF(crossX, sy), 3.5, 3.5);

            line1 = nearest->time().toString(QStringLiteral("MM-dd HH:mm"));
            if (m_chartMode == ChartMode::Battery) {
                line2 = QStringLiteral("%1%  ·  %2")
                            .arg(nearest->exactPct(), 0, 'f', 1)
                            .arg(statusZh(nearest->status));
                QStringList sub;
                if (nearest->powerMw > 0) sub << QStringLiteral("%1 W").arg(nearest->powerW(), 0, 'f', 1);
                if (nearest->voltageMv > 0) sub << QStringLiteral("%1 V").arg(nearest->voltageV(), 0, 'f', 2);
                sub << (nearest->onAc ? QStringLiteral("AC 已接通") : QStringLiteral("电池供电"));
                line3 = sub.join(QStringLiteral("  ·  "));
            } else if (m_chartMode == ChartMode::Power) {
                line2 = QStringLiteral("%1 W  ·  %2")
                            .arg(nearest->powerW(), 0, 'f', 1)
                            .arg(statusZh(nearest->status));
                line3 = QStringLiteral("电量 %1%  ·  %2")
                            .arg(nearest->capacity)
                            .arg(nearest->onAc ? QStringLiteral("AC 已接通") : QStringLiteral("电池供电"));
            } else {
                line2 = QStringLiteral("%1 V  ·  %2 / %3 Wh")
                            .arg(nearest->voltageV(), 0, 'f', 2)
                            .arg(nearest->energyNowWh, 0, 'f', 2)
                            .arg(nearest->energyFullWh, 0, 'f', 2);
                line3 = QStringLiteral("电量 %1%  ·  %2")
                            .arg(nearest->capacity)
                            .arg(statusZh(nearest->status));
            }
        }

        QColor chCol = m_textColor;
        chCol.setAlphaF(0.40);
        p->setPen(QPen(chCol, 1.0, Qt::DashLine));
        p->drawLine(QPointF(crossX, pr.top()), QPointF(crossX, pr.bottom()));

        QFont tf1 = QGuiApplication::font();
        const double tipBase = tf1.pointSizeF() > 0.0 ? tf1.pointSizeF() : 10.0;
        tf1.setPointSizeF(tipBase * 0.85);
        QFont tf2 = tf1;
        tf2.setPointSizeF(tipBase * 0.96);
        tf2.setBold(true);

        const QFontMetrics fm1(tf1);
        const QFontMetrics fm2(tf2);
        const double padX = 10.0;
        const double padY = 6.0;
        const double dotOffset = 11.0;
        const double boxW = std::max({double(fm1.horizontalAdvance(line1)),
                                      dotOffset + double(fm2.horizontalAdvance(line2)),
                                      double(fm1.horizontalAdvance(line3))})
                            + padX * 2.0;
        const double l1H = fm1.height();
        const double l2H = fm2.height();
        const double gapY = 2.0;
        const double boxH = padY * 2.0 + l1H + l2H + l1H + gapY * 2.0;

        double tipX = crossX + 12.0;
        if (tipX + boxW > pr.right() - 4.0) tipX = crossX - 12.0 - boxW;
        tipX = qBound(pr.left() + 4.0, tipX, pr.right() - boxW - 4.0);

        double tipY = pr.top() + 6.0;
        if (nearest) {
            const double sy = yForValue(valueOf(*nearest), pr);
            tipY = qBound(pr.top() + 4.0, sy - boxH * 0.5, pr.bottom() - boxH - 4.0);
        }

        QColor tipBg = m_backgroundColor;
        tipBg.setAlphaF(0.95);
        p->setPen(QPen(m_gridColor, 1.0));
        p->setBrush(tipBg);
        p->drawRoundedRect(QRectF(tipX, tipY, boxW, boxH), 4.0, 4.0);

        double cy = tipY + padY;
        p->setFont(tf1);
        p->setPen(yLabelCol);
        p->drawText(QRectF(tipX + padX, cy, boxW - padX * 2.0, l1H), Qt::AlignLeft | Qt::AlignVCenter, line1);
        cy += l1H + gapY;

        p->setPen(Qt::NoPen);
        p->setBrush(dotColor);
        p->drawEllipse(QPointF(tipX + padX + 3.5, cy + l2H * 0.5), 3.5, 3.5);

        p->setFont(tf2);
        p->setPen(m_textColor);
        p->drawText(QRectF(tipX + padX + dotOffset, cy, boxW - padX * 2.0 - dotOffset, l2H),
                    Qt::AlignLeft | Qt::AlignVCenter, line2);
        cy += l2H + gapY;

        p->setFont(tf1);
        p->setPen(yLabelCol);
        p->drawText(QRectF(tipX + padX, cy, boxW - padX * 2.0, l1H), Qt::AlignLeft | Qt::AlignVCenter, line3);
        return;
    }

    // Synced hover from sibling chart
    if (m_syncedHoverEpoch >= m_startEpoch && m_syncedHoverEpoch <= m_nowEpoch) {
        bool inGap = false;
        for (const Gap &g : m_gaps) {
            if (m_syncedHoverEpoch > g.from.epoch && m_syncedHoverEpoch < g.to.epoch) {
                inGap = true;
                break;
            }
        }
        const double crossX = xForEpoch(m_syncedHoverEpoch, pr);
        QColor chCol = m_textColor;
        chCol.setAlphaF(0.35);
        p->setPen(QPen(chCol, 1.0, Qt::DashLine));
        p->drawLine(QPointF(crossX, pr.top()), QPointF(crossX, pr.bottom()));

        if (inGap) return;

        const Sample *nearest = nearestSampleToEpoch(m_syncedHoverEpoch);
        if (!nearest) return;

        const double sx = xForEpoch(nearest->epoch, pr);
        const double sy = yForValue(valueOf(*nearest), pr);
        QColor dotColor = m_highlightColor;
        if (m_chartMode == ChartMode::Battery) dotColor = colorForState(stateOf(*nearest));
        else if (m_chartMode == ChartMode::Power) dotColor = powerColorForState(stateOf(*nearest));
        else if (m_chartMode == ChartMode::Voltage) dotColor = m_voltageColor;

        p->setPen(QPen(m_backgroundColor, 1.5));
        p->setBrush(dotColor);
        p->drawEllipse(QPointF(sx, sy), 3.2, 3.2);

        QString chip;
        if (m_chartMode == ChartMode::Battery) chip = QStringLiteral("%1%").arg(nearest->exactPct(), 0, 'f', 1);
        else if (m_chartMode == ChartMode::Power) chip = QStringLiteral("%1 W").arg(nearest->powerW(), 0, 'f', 1);
        else chip = QStringLiteral("%1 V").arg(nearest->voltageV(), 0, 'f', 2);

        QFont cf = smallFont;
        cf.setBold(true);
        const QFontMetrics cfm(cf);
        const double cw = cfm.horizontalAdvance(chip) + 12.0;
        const double ch = cfm.height() + 5.0;
        double cx = sx + 10.0;
        if (cx + cw > pr.right() - 4.0) cx = sx - 10.0 - cw;
        cx = qBound(pr.left() + 4.0, cx, pr.right() - cw - 4.0);
        const double cy = qBound(pr.top() + 4.0, sy - ch * 0.5, pr.bottom() - ch - 4.0);

        QColor chipBg = m_backgroundColor;
        chipBg.setAlphaF(0.95);
        const QRectF chipRect(cx, cy, cw, ch);
        p->setPen(QPen(m_gridColor, 1.0));
        p->setBrush(chipBg);
        p->drawRoundedRect(chipRect, 3.0, 3.0);
        p->setFont(cf);
        p->setPen(m_textColor);
        p->drawText(chipRect, Qt::AlignCenter, chip);
    }
}

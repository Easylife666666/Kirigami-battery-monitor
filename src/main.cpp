#include "backend.h"
#include "chartitem.h"
#include "collector.h"
#include "demo.h"
#include "store.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QIcon>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QStyleHints>
#include <QTimer>

#include <cstdio>

#ifndef BM_DATA_DIR
#define BM_DATA_DIR "."
#endif
#ifndef BM_VERSION
#define BM_VERSION "dev"
#endif

namespace {

QString defaultDataDir()
{
    const QByteArray env = qgetenv("BATTERY_MONITOR_DATA");
    if (!env.isEmpty()) return QString::fromLocal8Bit(env);
    return QStringLiteral(BM_DATA_DIR);
}

QPalette makeBreezeDarkPalette()
{
    QPalette p;
    const QColor window(0x1b, 0x1e, 0x20);
    const QColor base(0x14, 0x16, 0x18);
    const QColor altBase(0x23, 0x26, 0x29);
    const QColor btn(0x23, 0x26, 0x29);
    const QColor text(0xef, 0xf0, 0xf1);
    const QColor disabledText(0x73, 0x7b, 0x83);
    const QColor highlight(0x3d, 0xae, 0xe9);
    const QColor mid(0x31, 0x36, 0x3b);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, altBase);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, btn);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, highlight);
    p.setColor(QPalette::Mid, mid);
    p.setColor(QPalette::Midlight, altBase);
    p.setColor(QPalette::Dark, base);
    p.setColor(QPalette::Shadow, QColor(0x0d, 0x0e, 0x10));
    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return p;
}

QPalette makeBreezeLightPalette()
{
    QPalette p;
    const QColor window(0xef, 0xf0, 0xf1);
    const QColor base(0xfc, 0xfc, 0xfc);
    const QColor altBase(0xf7, 0xf7, 0xf7);
    const QColor btn(0xef, 0xf0, 0xf1);
    const QColor text(0x23, 0x26, 0x29);
    const QColor disabledText(0x95, 0x9b, 0xa2);
    const QColor highlight(0x3d, 0xae, 0xe9);
    const QColor mid(0xbd, 0xc3, 0xc7);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, base);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, btn);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, QColor(0x29, 0x80, 0xb9));
    p.setColor(QPalette::Mid, mid);
    p.setColor(QPalette::Midlight, altBase);
    p.setColor(QPalette::Dark, QColor(0x95, 0x9b, 0xa2));
    p.setColor(QPalette::Shadow, QColor(0x76, 0x79, 0x7c));
    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return p;
}

} // namespace

int main(int argc, char **argv)
{
    bool headless = false;
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a == "--collect" || a == "--once" || a == "--stop" || a == "--demo"
            || a == "--help" || a == "-h" || a == "--help-all" || a == "--version" || a == "-v") {
            headless = true;
        }
    }

    QScopedPointer<QCoreApplication> app(
        headless ? static_cast<QCoreApplication *>(new QCoreApplication(argc, argv))
                 : static_cast<QCoreApplication *>(new QApplication(argc, argv)));

    QCoreApplication::setApplicationName(QStringLiteral("battery-monitor"));
    QCoreApplication::setApplicationVersion(QStringLiteral(BM_VERSION));
    if (auto *g = qobject_cast<QApplication *>(app.data())) {
        g->setApplicationDisplayName(QStringLiteral("电池监视"));
        g->setWindowIcon(QIcon::fromTheme(QStringLiteral("battery")));
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
            QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
        }
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("电池监视：每 5 分钟采样一次 /sys 电量，在 KDE Kirigami 界面中展示电量、功率与电压趋势。"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption oCollect(QStringLiteral("collect"), QStringLiteral("后台采集模式（无限循环）"));
    QCommandLineOption oOnce(QStringLiteral("once"), QStringLiteral("立即采样一次然后退出"));
    QCommandLineOption oStop(QStringLiteral("stop"), QStringLiteral("停止正在运行的后台采集器"));
    QCommandLineOption oInterval({QStringLiteral("i"), QStringLiteral("interval")},
                                 QStringLiteral("采样间隔（秒），默认 300"), QStringLiteral("sec"),
                                 QStringLiteral("300"));
    QCommandLineOption oDataDir({QStringLiteral("d"), QStringLiteral("data-dir")},
                                QStringLiteral("数据目录，默认 %1").arg(defaultDataDir()),
                                QStringLiteral("dir"));
    QCommandLineOption oDemo(QStringLiteral("demo"), QStringLiteral("生成 24 小时演示数据后退出"));
    QCommandLineOption oNoDaemon(QStringLiteral("no-daemon"), QStringLiteral("不自动拉起后台采集器"));
    QCommandLineOption oShot(QStringLiteral("screenshot"), QStringLiteral("渲染窗口并保存 PNG 后退出"),
                             QStringLiteral("png"));
    QCommandLineOption oSize(QStringLiteral("size"), QStringLiteral("窗口尺寸，如 980x760"),
                             QStringLiteral("WxH"));
    QCommandLineOption oWindow(QStringLiteral("window"),
                               QStringLiteral("初始显示窗口小时数（1/3/6/12/24/72/168）"),
                               QStringLiteral("hours"));
    QCommandLineOption oTheme(QStringLiteral("theme"),
                              QStringLiteral("主题模式：system / dark / light（默认 system）"),
                              QStringLiteral("mode"), QStringLiteral("system"));
    QCommandLineOption oHover(QStringLiteral("hover"),
                              QStringLiteral("固定悬停相对横坐标 0..1（截图自检用）"),
                              QStringLiteral("relX"));
    parser.addOptions(
        {oCollect, oOnce, oStop, oInterval, oDataDir, oDemo, oNoDaemon, oShot, oSize, oWindow, oTheme, oHover});
    parser.process(*app);

    QString dataDir = parser.isSet(oDataDir) ? parser.value(oDataDir) : defaultDataDir();
    dataDir = QDir(dataDir).absolutePath();
    bool intervalOk = false;
    int interval = parser.value(oInterval).toInt(&intervalOk);
    if (!intervalOk || interval < 1) interval = 300;

    if (parser.isSet(oStop)) {
        QString msg;
        const bool ok = monitor::stopCollector(dataDir, &msg);
        std::printf("%s%s\n", ok ? "已停止采集器" : "停止失败：", qPrintable(msg));
        return ok ? 0 : 1;
    }

    if (parser.isSet(oDemo)) {
        return writeDemoData(dataDir, interval);
    }

    if (parser.isSet(oOnce) || parser.isSet(oCollect)) {
        return monitor::runCollector(dataDir, interval, parser.isSet(oOnce));
    }

    // ---------- 图形界面 ----------
    auto *guiApp = qobject_cast<QApplication *>(app.data());
    const QString themeStr = parser.value(oTheme).toLower();
    if (guiApp) {
        if (themeStr == QLatin1String("dark")) {
            guiApp->setProperty("KDE_COLOR_SCHEME_PATH",
                                QStringLiteral("/usr/share/color-schemes/BreezeDark.colors"));
            guiApp->styleHints()->setColorScheme(Qt::ColorScheme::Dark);
            guiApp->setPalette(makeBreezeDarkPalette());
            QIcon::setThemeName(QStringLiteral("breeze-dark"));
        } else if (themeStr == QLatin1String("light")) {
            guiApp->setProperty("KDE_COLOR_SCHEME_PATH",
                                QStringLiteral("/usr/share/color-schemes/BreezeLight.colors"));
            guiApp->styleHints()->setColorScheme(Qt::ColorScheme::Light);
            guiApp->setPalette(makeBreezeLightPalette());
            QIcon::setThemeName(QStringLiteral("breeze"));
        }
    }

    const QString shot = parser.value(oShot);
    if (!parser.isSet(oNoDaemon) && shot.isEmpty() && !monitor::collectorAlive(dataDir)) {
        QString err;
        if (!monitor::startCollectorDetached(dataDir, interval, &err) && !err.isEmpty()) {
            qWarning("battery-monitor: %s", qPrintable(err));
        }
    }

    qmlRegisterType<BatteryChartItem>("BatteryMonitor", 1, 0, "BatteryChartItem");

    MonitorBackend backend(dataDir, interval);
    if (parser.isSet(oWindow)) {
        backend.setWindowHours(parser.value(oWindow).toInt());
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        std::fprintf(stderr, "加载 qrc:/qml/Main.qml 失败\n");
        return 1;
    }

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!win) {
        std::fprintf(stderr, "根对象不是 QQuickWindow\n");
        return 1;
    }

    if (parser.isSet(oSize)) {
        const QStringList wh = parser.value(oSize).split(QLatin1Char('x'));
        if (wh.size() == 2) win->resize(wh.at(0).toInt(), wh.at(1).toInt());
    }
    if (parser.isSet(oHover)) {
        bool ok = false;
        const double rx = parser.value(oHover).toDouble(&ok);
        if (ok) win->setProperty("initialHoverRelX", rx);
    }

    if (!shot.isEmpty()) {
        QTimer::singleShot(350, win, [win, shot]() {
            const QImage img = win->grabWindow();
            const bool ok = !img.isNull() && img.save(shot);
            std::printf("截图 %s -> %s (%dx%d)\n", ok ? "成功" : "失败", qPrintable(shot),
                        img.width(), img.height());
            QCoreApplication::quit();
        });
    }

    return app->exec();
}

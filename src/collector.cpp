#include "collector.h"

#include "battery.h"
#include "store.h"
#include "util.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QProcess>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <ctime>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace monitor {
namespace {

volatile sig_atomic_t g_stop = 0;

void onSignal(int)
{
    g_stop = 1;
}

QByteArray q(const QString &s) { return QFile::encodeName(s); }

void logLine(const QString &path, const QString &msg)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    const QString line = QStringLiteral("%1 [%2] %3\n")
                             .arg(QDateTime::currentDateTime().toString(Qt::ISODate))
                             .arg(QCoreApplication::applicationPid())
                             .arg(msg);
    f.write(line.toUtf8());
    f.flush();
}

void rotateLog(const QString &path, qint64 maxBytes)
{
    QFile f(path);
    if (f.exists() && f.size() > maxBytes) f.remove();
}

// 打开并尝试加锁；成功返回 fd（调用方负责 close），别人持锁返回 -1
int tryLock(const QString &lockPath)
{
    const int fd = ::open(q(lockPath).constData(), O_RDWR | O_CREAT, 0644);
    if (fd < 0) return -1;
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

void sleepOneSecond()
{
    struct timespec ts{1, 0};
    ::nanosleep(&ts, nullptr);
}

} // namespace

bool collectorAlive(const QString &dataDir)
{
    SampleStore store(dataDir);
    store.ensureDir();
    const int fd = tryLock(store.lockPath());
    if (fd < 0) return true;  // 打不开或已被占用：当作在运行/状态未知
    ::flock(fd, LOCK_UN);
    ::close(fd);
    return false;
}

namespace {

// systemd 会把 INVOCATION_ID 塞进环境；再看一眼 cgroup 兜底
QString detectSupervisor()
{
    if (!qEnvironmentVariableIsEmpty("INVOCATION_ID")) return QStringLiteral("systemd");
    QFile cg(QStringLiteral("/proc/self/cgroup"));
    if (cg.open(QIODevice::ReadOnly | QIODevice::Text)
        && QString::fromUtf8(cg.readAll()).contains(QLatin1String(".service")))
        return QStringLiteral("systemd");
    return QStringLiteral("detached");
}

void writeState(const QString &path, qint64 pid, const QString &supervisor)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return;
    const QString text = QStringLiteral("pid=%1\nsupervisor=%2\nsince=%3\n")
                             .arg(pid)
                             .arg(supervisor)
                             .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
    f.write(text.toUtf8());
    f.close();
}

} // namespace

QString collectorSupervisor(const QString &dataDir)
{
    SampleStore store(dataDir);
    QFile f(store.statePath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    const QString text = QString::fromUtf8(f.readAll());
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("supervisor="))) {
            const QString v = line.mid(11).trimmed();
            return v == QLatin1String("systemd") ? QStringLiteral("systemd") : QString();
        }
    }
    return {};
}

int runCollector(const QString &dataDir, int intervalSec, bool onceOnly)
{
    if (intervalSec < 1) intervalSec = 300;
    SampleStore store(dataDir);
    store.setIntervalForHeader(intervalSec);
    if (!store.ensureDir()) {
        std::fprintf(stderr, "无法创建数据目录: %s\n", qPrintable(dataDir));
        return 1;
    }

    // 单次采样：不占锁，直接被 GUI 的“立即采样”调用
    if (onceOnly) {
        const BatteryReading r = BatteryReader::read();
        if (!r.ok) {
            std::fprintf(stderr, "读取电池失败: %s\n", qPrintable(r.error));
            return 1;
        }
        if (!store.append(r.sample)) {
            std::fprintf(stderr, "写入 CSV 失败: %s\n", qPrintable(store.filePath()));
            return 1;
        }
        std::printf("%s  %3d%%  %-12s  %s\n", qPrintable(r.sample.time().toString("HH:mm:ss")),
                    r.sample.capacity, qPrintable(r.sample.status), qPrintable(r.source));
        return 0;
    }

    const int fd = tryLock(store.lockPath());
    if (fd < 0) {
        std::fprintf(stderr, "采集器已在运行（%s 被占用）\n", qPrintable(store.lockPath()));
        return 2;
    }

    {
        QFile pid(store.pidPath());
        if (pid.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            pid.write(QByteArray::number(QCoreApplication::applicationPid()));
            pid.close();
        }
    }

    struct sigaction sa;
    std::memset(&sa, 0, sizeof(sa));
    sa.sa_handler = onSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    ::sigaction(SIGTERM, &sa, nullptr);
    ::sigaction(SIGINT, &sa, nullptr);
    ::signal(SIGPIPE, SIG_IGN);

    const QString supervisor = detectSupervisor();
    writeState(store.statePath(), QCoreApplication::applicationPid(), supervisor);

    rotateLog(store.logPath(), 512 * 1024);
    logLine(store.logPath(),
            QStringLiteral("采集器启动，间隔 %1 秒，托管方 %2").arg(intervalSec).arg(supervisor));
    store.prune(8);

    while (!g_stop) {
        const BatteryReading r = BatteryReader::read();
        if (r.ok) {
            store.append(r.sample);
            logLine(store.logPath(), QString::number(r.sample.capacity) + QStringLiteral("% ") + r.sample.status);
        } else {
            logLine(store.logPath(), QStringLiteral("采样失败: %1").arg(r.error));
        }

        // 对齐到整 5 分钟（或整 interval 秒），折线更整齐
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const qint64 next = ((now / intervalSec) + 1) * intervalSec;
        while (!g_stop) {
            const qint64 left = next - QDateTime::currentSecsSinceEpoch();
            if (left <= 0) break;
            sleepOneSecond();
        }
        store.prune(8);  // 内部只在真的过期时才重写，很便宜
    }

    logLine(store.logPath(), QStringLiteral("采集器退出"));
    QFile::remove(store.pidPath());
    QFile::remove(store.statePath());
    ::flock(fd, LOCK_UN);
    ::close(fd);
    return 0;
}

bool startCollectorDetached(const QString &dataDir, int intervalSec, QString *err)
{
    const QStringList args{
        QStringLiteral("--collect"),
        QStringLiteral("--interval"), QString::number(intervalSec),
        QStringLiteral("--data-dir"), dataDir,
    };
    qint64 pid = 0;
    const bool ok = QProcess::startDetached(QCoreApplication::applicationFilePath(), args,
                                            QString(), &pid);
    if (!ok && err) *err = QStringLiteral("无法启动采集器进程");
    return ok;
}

bool stopCollector(const QString &dataDir, QString *msg)
{
    SampleStore store(dataDir);
    if (!collectorAlive(dataDir)) {
        if (msg) *msg = QStringLiteral("采集器未在运行");
        return false;
    }
    QFile f(store.pidPath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (msg) *msg = QStringLiteral("找不到 pid 文件，无法停止采集器");
        return false;
    }
    const qint64 pid = f.readAll().trimmed().toLongLong();
    f.close();
    if (pid <= 0) {
        if (msg) *msg = QStringLiteral("pid 文件内容无效");
        return false;
    }
    if (::kill(pid_t(pid), SIGTERM) != 0) {
        if (msg) *msg = QStringLiteral("发送 SIGTERM 失败（errno=%1）").arg(errno);
        return false;
    }
    for (int i = 0; i < 50; ++i) {
        if (!collectorAlive(dataDir)) return true;
        struct timespec ts{0, 100 * 1000 * 1000};
        ::nanosleep(&ts, nullptr);
    }
    if (msg)
        *msg = QStringLiteral("采集器仍在运行，可能由 systemd 托管；试试 ./service.sh stop");
    return false;
}

} // namespace monitor

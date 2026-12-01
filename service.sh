#!/usr/bin/env bash
# 把采集器跑成“临时 systemd 服务”（transient unit）
#
#   ./service.sh start | stop | restart | status | logs | data
#
# 关于授权（重要）：
#   * 优先用「用户级」临时 unit（systemd-run --user / systemctl --user），不需要密码。
#     但这要求当前 shell 能连上 user bus（真实桌面会话里通常可以；容器/bwrap 沙箱里不行）。
#   * 连不上 user bus 时才退回「系统级」unit，这一步会弹一次 polkit 授权密码框。
#     为避免连续弹框，系统级路径的 start/stop 默认要求交互确认；
#     非交互环境必须显式 BM_ASSUME_YES=1 才会继续。
#   * status / logs / data 是纯只读操作，任何时候都不弹框。
#
# 临时性：unit 只存在于 /run/systemd/transient/，重启后自动消失，
#         不会往 /etc/systemd 或 ~/.config/systemd 写任何文件。
set -uo pipefail
cd "$(dirname "$0")"

UNIT="battery-monitor"
BIN="$PWD/build/battery-monitor"
DATA="${BM_DATA_DIR:-$PWD/data}"
INTERVAL="${BM_INTERVAL:-300}"

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"

user_bus_ok() { systemctl --user show-environment >/dev/null 2>&1; }

# 系统级路径的确认闸门：避免一次操作炸出一堆密码框
confirm_system_scope() {
    echo "当前连不上用户级 systemd（user bus 不可用），只能用 system 级临时 unit，" >&2
    echo "这一步桌面会弹出 1 次 polkit 授权密码框。" >&2
    if [ "${BM_ASSUME_YES:-0}" = "1" ]; then return 0; fi
    if [ -t 0 ]; then
        local ans
        read -r -p "继续？[y/N] " ans
        case "$ans" in y|Y|yes|YES) return 0 ;; *) echo "已取消" >&2; return 1 ;; esac
    fi
    echo "非交互环境，已取消。确实要授权请：BM_ASSUME_YES=1 $0 start" >&2
    return 1
}

# 只读探测：有没有采集器正在持锁（不会改动任何状态、不需要授权）
collector_running() {
    mkdir -p "$DATA" 2>/dev/null
    if flock -n "$DATA/collector.lock" -c true 2>/dev/null; then return 1; fi
    return 0
}

is_active() {
    if user_bus_ok; then systemctl --user is-active --quiet "$UNIT" 2>/dev/null
    else systemctl is-active --quiet "$UNIT" 2>/dev/null; fi
}

do_start() {
    [ -x "$BIN" ] || { echo "找不到 $BIN，请先 ./build.sh" >&2; exit 1; }

    if collector_running; then
        local pid
        pid=$(sed -n 's/^pid=//p' "$DATA/collector.state" 2>/dev/null)
        echo "已有采集器在运行（pid ${pid:-?}），不用重复启动"
        exit 0
    fi

    if user_bus_ok; then
        # 不需要密码：用户级临时 unit
        systemd-run --user --unit="$UNIT" \
            --description="Battery monitor: 每 ${INTERVAL} 秒采样 /sys 电量（临时 unit）" \
            --property=Restart=on-failure --property=RestartSec=15 --property=Nice=10 \
            --working-directory="$PWD" \
            -- "$BIN" --collect --interval "$INTERVAL" --data-dir "$DATA" || exit 1
    else
        confirm_system_scope || exit 1
        systemd-run --system --unit="$UNIT" \
            --description="Battery monitor: 每 ${INTERVAL} 秒采样 /sys 电量（临时 unit，重启后消失）" \
            --uid="$(id -un)" --gid="$(id -gn)" \
            --property=Restart=on-failure --property=RestartSec=15 --property=Nice=10 \
            --working-directory="$PWD" \
            -- "$BIN" --collect --interval "$INTERVAL" --data-dir "$DATA" || exit 1
    fi

    sleep 1
    if is_active; then
        echo "已作为临时服务启动；数据目录 $DATA"
    else
        echo "启动失败，看看：$0 logs" >&2
        exit 1
    fi
}

do_stop() {
    if user_bus_ok; then
        if systemctl --user stop "$UNIT" 2>/dev/null; then
            echo "已停止 $UNIT（用户级）"
        else
            echo "$UNIT 当前未运行"
        fi
        systemctl --user reset-failed "$UNIT" 2>/dev/null
    else
        if ! systemctl is-active --quiet "$UNIT" 2>/dev/null; then
            echo "$UNIT 当前未运行（无需授权）"
            return 0
        fi
        confirm_system_scope || exit 1
        systemctl stop "$UNIT" && echo "已停止 $UNIT（系统级）"
        systemctl reset-failed "$UNIT" 2>/dev/null
    fi
}

case "${1:-status}" in
  start)   do_start ;;
  stop)    do_stop ;;
  restart) do_stop; sleep 1; do_start ;;
  status)
    if user_bus_ok; then
        systemctl --user status "$UNIT" --no-pager --lines=10 2>&1 | head -30
    else
        systemctl status "$UNIT" --no-pager --lines=10 2>&1 | head -30
    fi
    echo "--- 采集器状态文件 ---"
    cat "$DATA/collector.state" 2>/dev/null || echo "（无：采集器没在跑）"
    ;;
  logs)
    if user_bus_ok; then
        journalctl --user -u "$UNIT" --no-pager -n "${2:-40}"
    else
        journalctl -u "$UNIT" --no-pager -n "${2:-40}"
    fi
    echo "--- 采集器自己的日志 ---"
    tail -n "${2:-40}" "$DATA/collector.log" 2>/dev/null || true
    ;;
  data)
    tail -n "${2:-6}" "$DATA/battery.csv" 2>/dev/null || echo "还没有数据：$DATA/battery.csv"
    ;;
  *)
    echo "用法: $0 {start|stop|restart|status|logs [行数]|data [行数]}" >&2
    exit 1
    ;;
esac

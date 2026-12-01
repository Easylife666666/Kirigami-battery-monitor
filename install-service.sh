#!/usr/bin/env bash
# 安装为「持久 systemd 服务」：开机自启、不依赖登录。
#
#   ./install-service.sh           # 会弹 1 次 polkit 授权（写 /etc + enable）
#   ./install-service.sh --check   # 只看状态，不要授权
#   ./uninstall-service.sh         # 卸载
#
# unit 模板在本目录的 battery-monitor.service，安装时复制到
# /etc/systemd/system/battery-monitor.service。
set -uo pipefail
SELF="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")"
cd "$(dirname "$0")"

UNIT="battery-monitor.service"
SRC="$PWD/battery-monitor.service"
DST="/etc/systemd/system/$UNIT"
DATA="${BM_DATA_DIR:-$PWD/data}"

if [ "${1:-}" = "--check" ]; then
    echo "unit 文件：$([ -f "$DST" ] && echo "已安装 ($DST)" || echo "未安装")"
    systemctl is-enabled "$UNIT" 2>&1 | sed 's/^/自启状态：/'
    systemctl is-active "$UNIT" 2>&1 | sed 's/^/运行状态：/'
    echo "采集器状态：$(cat "$DATA/collector.state" 2>/dev/null | tr '\n' ' ' || echo 无)"
    exit 0
fi

if [ "$(id -u)" -ne 0 ]; then
    [ -f "$SRC" ] || { echo "找不到 unit 模板：$SRC" >&2; exit 1; }
    echo "需要 root 安装 systemd 服务，接下来会弹出 1 次 polkit 授权框…" >&2
    exec systemd-run --system --wait --pipe \
        --description="安装 battery-monitor 持久服务" \
        -- /bin/sh "$SELF" --as-root
fi

[ "${1:-}" = "--as-root" ] || { echo "内部参数用法错误" >&2; exit 1; }

echo "== 1/5 复制 unit 文件"
install -Dm644 "$SRC" "$DST" || exit 1

echo "== 2/5 停掉同名的临时 unit（如果还在跑）"
systemctl stop "$UNIT" 2>/dev/null && echo "   已停止临时 unit" || echo "   没有在跑的临时 unit"
rm -f "/run/systemd/transient/$UNIT"   # 清掉 transient 定义，否则它会遮蔽 /etc 里的同名 unit

echo "== 3/5 daemon-reload"
systemctl daemon-reload || exit 1

echo "== 4/5 设为开机自启并立即启动"
systemctl enable --now "$UNIT" || exit 1

echo "== 5/5 校验"
sleep 1
systemctl is-enabled --quiet "$UNIT" && echo "   开机自启：enabled" || echo "   开机自启：FAILED"
if systemctl is-active --quiet "$UNIT"; then
    echo "   服务状态：active"
    echo "   实际加载的 unit：$(systemctl show -p FragmentPath --value "$UNIT")"
else
    echo "   服务状态：未启动，最近日志：" >&2
    journalctl -u "$UNIT" --no-pager -n 15 >&2
    exit 1
fi
echo
echo "装好了。以后开机自动采集；手动管理用："
echo "  systemctl status|restart|stop $UNIT"
echo "  journalctl -u $UNIT -f"

#!/usr/bin/env bash
# 卸载持久 systemd 服务（会弹 1 次授权）
#   ./uninstall-service.sh           # 卸载并停掉
#   ./uninstall-service.sh --keep-running   # 卸载自启，但保持采集器在跑（改回临时 unit）
set -uo pipefail
SELF="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")"
cd "$(dirname "$0")"

UNIT="battery-monitor.service"
DST="/etc/systemd/system/$UNIT"

if [ "$(id -u)" -ne 0 ]; then
    echo "需要 root 卸载，接下来会弹出 1 次 polkit 授权框…" >&2
    exec systemd-run --system --wait --pipe \
        --description="卸载 battery-monitor 持久服务" \
        -- /bin/sh "$SELF" --as-root "$@"
fi

shift || true
KEEP=0
[ "${1:-}" = "--keep-running" ] && KEEP=1

systemctl disable --now "$UNIT" 2>/dev/null && echo "已停止并取消自启" || echo "服务本来就没在跑"
rm -f "$DST"
systemctl daemon-reload
systemctl reset-failed "$UNIT" 2>/dev/null
echo "已删除 $DST"

if [ $KEEP -eq 1 ]; then
    echo "改为临时 unit 继续跑 5 分钟采样："
    "$PWD/service.sh" start
fi

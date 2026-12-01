# battery-monitor

KDE Plasma 6 Kirigami 风格的电池监控工具：后台每 5 分钟从 `/sys/class/power_supply/` 采集一次数据并写入本地 `data/battery.csv`，界面自上而下展示 **电量**、**功率**、**电压与能量** 三组联动历史曲线。

> **兼容性与环境说明**：
> - 本工具直接读取内核 `/sys/class/power_supply/` 下的属性文件获取电量、功率、电压与电源状态。不同笔记本厂商/内核驱动暴露的节点名、字段或单位可能存在差异，部分机型可能需要按本机 `/sys/class/power_supply/` 实际情况微调 `src/battery.cpp` 后重新编译。
> - `battery-monitor.service`、`battery-monitor.desktop` 与 `battery-monitor-collector.desktop` 中包含当前环境的用户名与绝对路径（如 `User`/`Group`、`WorkingDirectory`、`ExecStart`/`Exec`/`Path`），在其他机器或目录安装前请先替换为自己的用户名与实际路径。

![界面预览](docs/screenshot.png)

## 编译

依赖 Qt 6（Core / Gui / Widgets / Qml / Quick / QuickControls2）、CMake、g++，以及运行期模块 `org.kde.kirigami` 与 `qqc2-desktop-style`（Plasma 桌面默认自带）。

```bash
./build.sh
```

编译产物：`build/battery-monitor`。

## 运行与常用参数

```bash
./build/battery-monitor                 # 启动图形界面（自动确保后台采集器运行）
./build/battery-monitor --once          # 立即采样一次
./build/battery-monitor --window 24     # 指定初始时间窗口：1 / 3 / 6 / 12 / 24 / 72 / 168 小时
./build/battery-monitor --collect       # 前台/后台采集循环（默认间隔 300 秒）
./build/battery-monitor --stop          # 停止非 systemd 托管的采集器
./build/battery-monitor --demo          # 向当前数据目录生成 24 小时演示数据
```

常用附加选项：
- `-i, --interval <秒>`：采样间隔（默认 `300`）
- `-d, --data-dir <目录>`：数据目录（默认 `./data`，也可用环境变量 `BATTERY_MONITOR_DATA` 覆盖）
- `--no-daemon`：仅打开界面，不自动拉起采集器
- `--theme <system|dark|light>`：覆盖主题色（默认跟随系统）

## 后台服务管理

- **持久 systemd 服务（开机自启）**：
  ```bash
  ./install-service.sh          # 安装并启用 battery-monitor.service
  ./install-service.sh --check  # 查看服务与采集器状态（免授权）
  ./uninstall-service.sh        # 卸载服务
  ```
- **临时 systemd unit（不写入 `/etc`）**：
  ```bash
  ./service.sh start | stop | restart | status | logs | data
  ```

## 数据与目录说明

- `data/battery.csv`：纯文本采样记录，自动保留最近 8 天；首行 `# interval=300` 记录采样间隔，关机或休眠形成的内部空档在电量图上以虚线桥接。
- `data/ui.conf`：记录界面上次选择的时间窗口。

```text
battery-monitor/
├── build.sh / CMakeLists.txt
├── src/                   # 主程序源码（含 Main.qml / ChartCard.qml / LegendItem.qml）
├── battery-monitor.service
├── install-service.sh / uninstall-service.sh / service.sh
├── battery-monitor.desktop / battery-monitor-collector.desktop
└── data/                  # 运行期采集数据（已忽略于 Git）
```

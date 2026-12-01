import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: app

    property real initialHoverRelX: -1.0

    width: Kirigami.Units.gridUnit * 54
    height: Kirigami.Units.gridUnit * 43
    minimumWidth: Kirigami.Units.gridUnit * 34
    minimumHeight: Kirigami.Units.gridUnit * 27

    title: "电池监视"

    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.ToolBar

    readonly property color powerChargeColor: Kirigami.Theme.backgroundColor.hslLightness < 0.5 ? "#38BDF8" : "#0EA5E9"
    readonly property color powerDischargeColor: Kirigami.Theme.backgroundColor.hslLightness < 0.5 ? "#EC5F67" : "#E04F58"

    function powerNowColor() {
        switch (backend.statusKind) {
        case "charging":
        case "full":
            return powerChargeColor
        case "discharging":
        case "low":
            return powerDischargeColor
        default:
            return Kirigami.Theme.highlightColor
        }
    }

    function statusLegendColor() {
        switch (backend.statusKind) {
        case "charging": return Kirigami.Theme.positiveTextColor
        case "full": return Kirigami.Theme.highlightColor
        case "low": return Kirigami.Theme.negativeTextColor
        case "discharging": return Kirigami.Theme.neutralTextColor
        default: return Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.45)
        }
    }

    pageStack.initialPage: Kirigami.ScrollablePage {
        id: mainPage
        title: "电池监视"

        leftPadding: 2 * Kirigami.Units.largeSpacing
        rightPadding: 2 * Kirigami.Units.largeSpacing
        topPadding: 2 * Kirigami.Units.largeSpacing
        bottomPadding: 2 * Kirigami.Units.largeSpacing

        actions: [
            Kirigami.Action {
                id: windowAction
                text: "时间范围"
                displayComponent: QQC2.ComboBox {
                    id: windowCombo
                    implicitWidth: Kirigami.Units.gridUnit * 7
                    textRole: "label"
                    valueRole: "hours"
                    model: [
                        { label: "1 小时", hours: 1 },
                        { label: "3 小时", hours: 3 },
                        { label: "6 小时", hours: 6 },
                        { label: "12 小时", hours: 12 },
                        { label: "24 小时", hours: 24 },
                        { label: "3 天", hours: 72 },
                        { label: "7 天", hours: 168 }
                    ]
                    Component.onCompleted: syncIndex()
                    Connections {
                        target: backend
                        function onDataChanged() { windowCombo.syncIndex() }
                    }
                    function syncIndex() {
                        const idx = indexOfValue(backend.windowHours)
                        if (idx >= 0 && idx !== currentIndex) currentIndex = idx
                    }
                    onActivated: backend.setWindowHours(currentValue)
                }
            },
            Kirigami.Action {
                text: "立即采样"
                icon.name: "list-add"
                displayHint: Kirigami.DisplayHint.AlwaysHide
                onTriggered: backend.sampleNow()
            },
            Kirigami.Action {
                text: "刷新"
                icon.name: "view-refresh"
                displayHint: Kirigami.DisplayHint.AlwaysHide
                onTriggered: backend.reload()
            }
        ]

        ColumnLayout {
            width: parent.width
            spacing: 2 * Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.fillWidth: true
                level: 2
                text: "电量"
            }

            ChartCard {
                id: batteryCard
                mode: "battery"
                chartHeight: 174
                simulatedHoverRelX: app.initialHoverRelX
                legendModel: [
                    { name: "当前电量", color: Kirigami.Theme.highlightColor, value: backend.capText },
                    { name: "状态", color: app.statusLegendColor(), value: backend.statusText },
                    { name: "离线", color: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.45), value: backend.offlineText },
                    { name: backend.estimateLabel, color: Kirigami.Theme.positiveTextColor, value: backend.estimateText }
                ]
            }

            Kirigami.Heading {
                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.smallSpacing
                level: 2
                text: "功率"
            }

            ChartCard {
                id: powerCard
                mode: "power"
                chartHeight: 132
                legendModel: [
                    { name: "当前功率", color: app.powerNowColor(), value: backend.powerNowText },
                    { name: "平均放电", color: app.powerDischargeColor, value: backend.avgDisText },
                    { name: "平均充电", color: app.powerChargeColor, value: backend.avgChgText },
                    { name: "电源", color: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.45), value: backend.acText }
                ]
            }

            Kirigami.Heading {
                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.smallSpacing
                level: 2
                text: "电压与能量"
            }

            ChartCard {
                id: voltageCard
                mode: "voltage"
                chartHeight: 122
                legendModel: [
                    { name: "当前电压", color: Kirigami.Theme.backgroundColor.hslLightness < 0.5 ? "#9b59b6" : "#8e44ad", value: backend.voltNowText },
                    { name: "剩余能量", color: Kirigami.Theme.highlightColor, value: backend.energyNowText },
                    { name: "满充容量", color: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.45), value: backend.energyFullText },
                    { name: "覆盖率", color: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.45), value: backend.coverageText }
                ]
            }
        }
    }
}

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import BatteryMonitor 1.0

Kirigami.AbstractCard {
    id: card

    property string mode: "battery"
    property int chartHeight: 160
    property var legendModel: []
    property alias simulatedHoverRelX: chart.simulatedHoverRelX

    Layout.fillWidth: true
    topPadding: Kirigami.Units.largeSpacing
    bottomPadding: Kirigami.Units.largeSpacing
    leftPadding: Kirigami.Units.largeSpacing
    rightPadding: Kirigami.Units.largeSpacing

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        BatteryChartItem {
            id: chart
            Layout.fillWidth: true
            Layout.preferredHeight: card.chartHeight

            monitor: backend
            dataVersion: backend.dataVersion
            mode: card.mode
            syncedHoverEpoch: backend.syncedHoverEpoch

            backgroundColor: Kirigami.Theme.backgroundColor
            textColor: Kirigami.Theme.textColor
            gridColor: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.2)
            positiveColor: Kirigami.Theme.positiveTextColor
            neutralColor: Kirigami.Theme.neutralTextColor
            highlightColor: Kirigami.Theme.highlightColor
            negativeColor: Kirigami.Theme.negativeTextColor
            voltageColor: Kirigami.Theme.backgroundColor.hslLightness < 0.5 ? "#9b59b6" : "#8e44ad"
            bridgeColor: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.45)
            powerChargeColor: Kirigami.Theme.backgroundColor.hslLightness < 0.5 ? "#38BDF8" : "#0EA5E9"
            powerDischargeColor: Kirigami.Theme.backgroundColor.hslLightness < 0.5 ? "#EC5F67" : "#E04F58"
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.gridUnit

            Repeater {
                model: card.legendModel
                delegate: LegendItem {
                    required property var modelData
                    name: modelData.name
                    itemColor: modelData.color
                    value: modelData.value
                }
            }

            Item {
                Layout.fillWidth: true
            }
        }
    }
}

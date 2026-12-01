import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Item {
    id: root

    property string name: ""
    property color itemColor: Kirigami.Theme.highlightColor
    property string value: "--"

    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight

    Layout.fillWidth: true
    Layout.maximumWidth: Kirigami.Units.gridUnit * 15
    Layout.minimumHeight: row.implicitHeight

    FontMetrics {
        id: fm
        font: nameLabel.font
    }

    RowLayout {
        id: row
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        Rectangle {
            Layout.preferredWidth: Kirigami.Units.cornerRadius
            Layout.preferredHeight: fm.height
            color: root.itemColor
        }

        QQC2.Label {
            id: nameLabel
            Layout.fillWidth: true
            Layout.preferredHeight: fm.height
            text: root.name
            textFormat: Text.PlainText
            elide: Text.ElideRight
            verticalAlignment: Qt.AlignVCenter
        }

        QQC2.Label {
            id: valueLabel
            Layout.preferredHeight: fm.height
            text: root.value
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Qt.AlignVCenter
        }
    }
}

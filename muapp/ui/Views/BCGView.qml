import QtQuick
import QtQuick.Layouts
import HuskarUI.Basic
import MuApp

Item {
    id: root

    property real currentHeartRate: -1
    property real currentSbp: -1
    property real currentDbp: -1

    property string heartTitle: currentHeartRate > 0
        ? qsTr("BCG 呼吸波 %1 bpm").arg(Number(currentHeartRate).toFixed(1))
        : qsTr("BCG 呼吸波")

    property string bpTitle: (currentSbp > 0 && currentDbp > 0)
        ? "<div align='center'>"
        + qsTr("BCG 血压")
        + "<br/>"
        + "<span style='font-size:8px;'>"
        + qsTr("收缩压 %1 mmHg").arg(Number(currentSbp).toFixed(1))
        + "</span>"
        + "<span style='font-size:8px;'>"
        + qsTr("舒张压 %1 mmHg").arg(Number(currentDbp).toFixed(1))
        + "</span>"
        + "</div>"
        : qsTr("BCG 血压")

    Rectangle {
        anchors.fill: parent
        color: HusTheme.HusCard.colorBg
        border.color: HusTheme.isDark
            ? HusTheme.HusCard.colorBorderDark
            : HusTheme.HusCard.colorBorder
        opacity: 0.8
        radius: 10
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        SingleLineChart {
            id: bcgHeartChart
            marginLeft: -10
            marginRight: 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            titleText: root.heartTitle
            lineColor: "red"
        }

        MultiLineChart {
            id: bpChart
            marginLeft: -10
            Layout.fillWidth: true
            Layout.fillHeight: true

            titleText: root.bpTitle
            titleFormat: Text.RichText
            lineNames: ["收缩压", "舒张压"]
        }
    }

    function updateFrame(frame) {
        if (!frame)
            return

        const heartPoint = frame.heartWavePoint
        const sbpPoint = frame.sbpPoint
        const dbpPoint = frame.dbpPoint

        if (heartPoint && heartPoint.x > 0) {
            bcgHeartChart.append_point(heartPoint)
        }

        if (sbpPoint && dbpPoint && sbpPoint.x > 0 && dbpPoint.x > 0) {
            bpChart.append_point(sbpPoint, dbpPoint)
        }

        if (frame.heartRate !== undefined && frame.heartRate > 0) {
            currentHeartRate = frame.heartRate
        }

        if (frame.sbp !== undefined && frame.sbp > 0) {
            currentSbp = frame.sbp
        }

        if (frame.dbp !== undefined && frame.dbp > 0) {
            currentDbp = frame.dbp
        }
    }

    function resetView() {
        bcgHeartChart.resetChart()
        bpChart.resetChart()

        currentHeartRate = -1
        currentSbp = -1
        currentDbp = -1
    }
}
import QtQuick
import QtQuick.Layouts
import HuskarUI.Basic
import MuApp

Item {
    id: root

    property real currentHeartRate: -1
    property real currentSpo2: -1

    Rectangle {
        id: background
        anchors.fill: parent
        color: HusTheme.HusCard.colorBg
        border.color: HusTheme.isDark ? HusTheme.HusCard.colorBorderDark : HusTheme.HusCard.colorBorder
        opacity: 0.8
        radius: 10
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 0

        SingleLineChart {
            id: heartChart
            marginLeft: -10
            marginRight: 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            titleText: root.currentHeartRate > 0
                ? qsTr("rPPG 心率波形  %1 BPM").arg(Number(root.currentHeartRate).toFixed(1))
                : qsTr("rPPG 心率波形")
            lineColor: "red"
        }

        SingleLineChart {
            id: spo2Chart
            marginLeft: -10
            marginRight: 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            titleText: root.currentSpo2 > 0
                ? qsTr("rPPG 血氧 SpO2  %1").arg(Number(root.currentSpo2).toFixed(1) + "%")
                : qsTr("rPPG 血氧 SpO2")
            lineColor: "deepskyblue"

            minY: 90
            maxY: 100
            minYRange: 5
            yLabelFormat: "%.1f"
        }
    }

    function updateFrame(frame) {
        if (!frame)
            return

        if (frame.heartWavePoint && frame.heartWavePoint.x > 0)
            heartChart.append_point(frame.heartWavePoint)

        if (frame.spo2Point && frame.spo2Point.x > 0)
            spo2Chart.append_point(frame.spo2Point)

        const hr = Number(frame.heartRate)
        if (Number.isFinite(hr) && hr > 0) {
            currentHeartRate = hr
        }

        const spo2 = Number(frame.spo2)
        if (Number.isFinite(spo2) && spo2 > 0) {
            currentSpo2 = spo2
        }
    }

    function resetView() {
        if (heartChart.resetChart)
            heartChart.resetChart()
        if (spo2Chart.resetChart)
            spo2Chart.resetChart()

        currentHeartRate = -1
        currentSpo2 = -1
    }
}
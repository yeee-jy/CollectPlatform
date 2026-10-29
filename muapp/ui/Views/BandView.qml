import QtQuick
import QtQuick.Layouts
import HuskarUI.Basic
import MuApp

Item {
    id: root

    Rectangle {
        id: background
        anchors.fill: parent
        color: HusTheme.HusCard.colorBg
        border.color: HusTheme.isDark ? HusTheme.HusCard.colorBorderDark : HusTheme.HusCard.colorBorder
        opacity: 0.8
        radius: 10
    }

    RowLayout  {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 0

        SingleLineChart {
            id: gsrChart
            marginLeft: -10
            marginRight: 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            // 这里原来写 "PPG 皮电 GSR"，容易误导
            // 这个图实际画的是 frame.gsrPoint
            titleText: qsTr("皮肤电 GSR")
            lineColor: "green"

            // 不建议 maxY 写死 0.01，否则数据稍大就被压扁/看不到
            // 如果你的 GSR 单位确认是 μS，并且数值确实在 0~0.01，可以再改回去
            minY: 0
            minYRange: 0.01
            yLabelFormat: "%.3f"
        }

        MultiLineChart {
            id: accChart
            marginLeft: -10
            Layout.fillWidth: true
            Layout.fillHeight: true

            titleText: qsTr("加速度 ACC")
            titleFormat: Text.RichText
            lineNames: ["X", "Y", "Z"]
        }
    }

    function updateFrame(frame) {
        if (!frame)
            return

        // 第一张图：GSR / 皮肤电
        if (frame.gsrPoint && frame.gsrPoint.x > 0) {
            gsrChart.append_point(frame.gsrPoint)
        }

        // 第二张图：三轴加速度
        if (frame.accXPoint && frame.accYPoint && frame.accZPoint) {
            accChart.append_point(frame.accXPoint, frame.accYPoint, frame.accZPoint)
        }
    }

    function resetView() {
        gsrChart.resetChart()
        accChart.resetChart()
    }
}
import QtQuick
import QtQuick.Layouts
import HuskarUI.Basic
import MuApp

MuPage {
    title: "实时采集"
    titleIconSource: HusIcon.DotChartOutlined

    // =========================================================
    // 在线状态：根据 __summary__ 订阅判断
    // =========================================================

    // 超过多少毫秒没收到该学生的 summary，就认为离线
    property int onlineTimeoutMs: 5000

    // 每个学生最后一次收到 summary 的时间
    property var lastSummaryTimeMap: ({})

    ListModel {
        id: stuModel

        ListElement { studentId: "10001"; name: "Student 1"; status: "离线" }
        ListElement { studentId: "10002"; name: "Student 2"; status: "离线" }
        ListElement { studentId: "10003"; name: "Student 3"; status: "离线" }
        ListElement { studentId: "10004"; name: "Student 4"; status: "离线" }
        ListElement { studentId: "10005"; name: "Student 5"; status: "离线" }
        ListElement { studentId: "10006"; name: "Student 6"; status: "离线" }
        ListElement { studentId: "10007"; name: "Student 7"; status: "离线" }
        ListElement { studentId: "10008"; name: "Student 8"; status: "离线" }
    }

    function nowMs() {
        return Date.now()
    }

    function findStudentIndex(studentId) {
        var sid = String(studentId)

        for (var i = 0; i < stuModel.count; ++i) {
            if (stuModel.get(i).studentId === sid)
                return i
        }

        return -1
    }

    function setStudentStatus(studentId, status) {
        var idx = findStudentIndex(studentId)
        if (idx < 0)
            return

        if (stuModel.get(idx).status !== status)
            stuModel.setProperty(idx, "status", status)
    }

    function markStudentSummaryAlive(studentId) {
        if (studentId === undefined || studentId === null)
            return

        var sid = String(studentId)

        if (sid === "" || sid === "unknown" || sid === "__summary__")
            return

        if (findStudentIndex(sid) < 0)
            return

        lastSummaryTimeMap[sid] = nowMs()
        setStudentStatus(sid, "在线")
    }

    function refreshStudentOnlineStatus() {
        var now = nowMs()

        for (var i = 0; i < stuModel.count; ++i) {
            var sid = stuModel.get(i).studentId
            var lastTime = lastSummaryTimeMap[sid]

            if (summaryOnlineService.status !== DataStreamService.Online) {
                stuModel.setProperty(i, "status", "离线")
                continue
            }

            if (lastTime === undefined || lastTime === null) {
                stuModel.setProperty(i, "status", "离线")
                continue
            }

            if (now - lastTime > onlineTimeoutMs) {
                stuModel.setProperty(i, "status", "离线")
            } else {
                stuModel.setProperty(i, "status", "在线")
            }
        }
    }

    Timer {
        id: onlineRefreshTimer
        interval: 1000
        repeat: true
        running: true

        onTriggered: {
            refreshStudentOnlineStatus()
        }
    }

    function resetMonitorViews() {
        bcgViewController.reset()
        mmwavViewController.reset()
        rppgViewController.reset()
        bandViewController.reset()
    }

    function selectStudent(studentId, index) {
        listView.currentIndex = index
        resetMonitorViews()

        // 这里只控制右侧实时图表，仍然是单人订阅
        monitorService.subStudentId = studentId
    }

    ListView {
        id: listView
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: statusBar.top
        width: 150

        model: stuModel
        delegate: stuDelegate

        highlight: Rectangle {
            radius: 10
            color: "lightsteelblue"
        }

        highlightMoveDuration: HusTheme.animationEnabled ? HusTheme.Primary.durationFast : 0
        focus: true
        clip: true
    }

    Component {
        id: stuDelegate

        Item {
            id: stuItem

            required property string studentId
            required property string name
            required property string status
            required property int index

            property int contentHeight: 30
            property int padding: 8

            width: listView.width
            height: contentHeight + 2 * padding

            Row {
                width: parent.width
                height: parent.height
                padding: parent.padding
                spacing: 8

                HusAvatar {
                    id: stuAvatar
                    size: stuItem.contentHeight
                    iconSource: HusIcon.UserOutlined
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter

                    HusText {
                        text: stuItem.name
                        font.bold: true
                    }

                    Row {
                        spacing: 4

                        Rectangle {
                            width: stuStatusText.height / 2
                            height: stuStatusText.height / 2
                            radius: width / 2
                            color: stuItem.status === "在线" ? "green" : "gray"
                            anchors.verticalCenter: parent.verticalCenter
                        }

                        HusText {
                            id: stuStatusText
                            text: stuItem.status
                        }
                    }
                }
            }

            MouseArea {
                anchors.fill: parent

                onClicked: {
                    selectStudent(stuItem.studentId, stuItem.index)
                }
            }
        }
    }

    RowLayout {
        id: statusBar
        anchors.left: listView.left
        anchors.right: listView.right
        anchors.bottom: parent.bottom
        height: 36

        HusSpin {
            Layout.alignment: Qt.AlignVCenter
            spinning: monitorService.status === DataStreamService.Connecting
            sizeHint: "small"
        }

        HusText {
            id: statusText
            Layout.alignment: Qt.AlignVCenter

            text: {
                switch (monitorService.status) {
                    case DataStreamService.Offline:
                        return "服务已断开"
                    case DataStreamService.Online:
                        return "服务已连接"
                    case DataStreamService.Connecting:
                        return "服务已断开，连接中..."
                }
                return ""
            }
        }
    }

    Item {
        id: monitorPanel
        anchors.left: listView.right
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 10

        property int cardRadius: 10
        property int titleBarHeight: 42
        property color cardBorderColor: "#d9d9d9"
        property color cardBgColor: "#ffffff"
        property color titleBgColor: "#f5f5f5"

        GridLayout {
            anchors.fill: parent
            columns: 2
            rowSpacing: 10
            columnSpacing: 10

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 1
                radius: monitorPanel.cardRadius
                color: monitorPanel.cardBgColor
                border.color: monitorPanel.cardBorderColor
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: monitorPanel.titleBarHeight
                        color: monitorPanel.titleBgColor

                        HusText {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            text: "PPG"
                            font.bold: true
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: monitorPanel.cardBorderColor
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        BandView {
                            id: viewPPG
                            anchors.fill: parent
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 1
                radius: monitorPanel.cardRadius
                color: monitorPanel.cardBgColor
                border.color: monitorPanel.cardBorderColor
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: monitorPanel.titleBarHeight
                        color: monitorPanel.titleBgColor

                        HusText {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            text: "BCG"
                            font.bold: true
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: monitorPanel.cardBorderColor
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        BCGView {
                            id: viewBCG
                            anchors.fill: parent
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 1
                radius: monitorPanel.cardRadius
                color: monitorPanel.cardBgColor
                border.color: monitorPanel.cardBorderColor
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: monitorPanel.titleBarHeight
                        color: monitorPanel.titleBgColor

                        HusText {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            text: "MMWAVE"
                            font.bold: true
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: monitorPanel.cardBorderColor
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        MMWAVView {
                            id: viewmmWAV
                            anchors.fill: parent
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 1
                radius: monitorPanel.cardRadius
                color: monitorPanel.cardBgColor
                border.color: monitorPanel.cardBorderColor
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: monitorPanel.titleBarHeight
                        color: monitorPanel.titleBgColor

                        HusText {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            text: "RPPG"
                            font.bold: true
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: monitorPanel.cardBorderColor
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        RPPGView {
                            id: viewrPPG
                            anchors.fill: parent
                        }
                    }
                }
            }
        }
    }

    BandViewController {
        id: bandViewController

        onFrameUpdated: (frame) => {
            viewPPG.updateFrame(frame)
        }

        onResetRequested: {
            viewPPG.resetView()
        }
    }

    BcgViewController {
        id: bcgViewController

        onFrameUpdated: (frame) => {
            viewBCG.updateFrame(frame)
        }

        onResetRequested: {
            viewBCG.resetView()
        }
    }

    MmwavViewController {
        id: mmwavViewController

        onFrameUpdated: (frame) => {
            viewmmWAV.updateFrame(frame)
        }

        onResetRequested: {
            viewmmWAV.resetView()
        }
    }

    RppgViewController {
        id: rppgViewController

        onFrameUpdated: (frame) => {
            viewrPPG.updateFrame(frame)
        }

        onResetRequested: {
            viewrPPG.resetView()
        }
    }

    // =========================================================
    // 右侧实时图表服务：单人订阅
    // 只负责当前点击学生的图表显示
    // 不用它判断左侧在线状态
    // =========================================================
    DataStreamService {
        id: monitorService
        subStudentId: "10001"

        onWristbandJsonReceived: (data, studentId) => {
            bandViewController.pushJsonData(data, studentId)
        }

        onBcgReceived: (data, studentId) => {
            bcgViewController.pushData(data, studentId)
        }

        onMmwavReceived: (data, studentId) => {
            mmwavViewController.pushMmwavData(data, studentId)
        }

        onRppgReceived: (data, studentId) => {
            rppgViewController.pushData(data, studentId)
        }

        onConnectTimesChanged: (times) => {
            if (times === 5) {
                AppController.notify.error(
                    "无法连接数据服务",
                    "连接异常，请检查网络或联系管理员。",
                    60000,
                    "datastream-service-connection-error"
                )
            } else if (times === 0) {
                AppController.notify.close("datastream-service-connection-error")
            }
        }
    }

    // =========================================================
    // 在线状态服务：汇总订阅
    // 只负责判断谁在线
    // 不负责右侧图表
    // =========================================================
    DataStreamService {
        id: summaryOnlineService
        subStudentId: "__summary__"

        // 如果你的 DataStreamService 支持枚举 All，可以打开这一行：
        // subDataType: DataStreamService.All

        onSummaryReceived: (data) => {
            var sid = data.student_id

            // console.log(
            //     "[OnlineSummary]",
            //     "student_id=", sid,
            //     "data_type=", data.data_type
            // )

            markStudentSummaryAlive(sid)
        }

        onStatusChanged: {
            refreshStudentOnlineStatus()
        }
    }

    Component.onCompleted: {
        if (stuModel.count > 0) {
            selectStudent(stuModel.get(0).studentId, 0)
        }

        refreshStudentOnlineStatus()
    }
}
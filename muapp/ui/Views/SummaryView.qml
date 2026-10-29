import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import HuskarUI.Basic

Item {
    id: root

    property var controller

    // =====================================================
    // IBI 同步参数统一配置
    // GroupSync 和 LagSpread 共用这两个参数
    // =====================================================
    property int ibiWindowSize: 20     // 滑动窗口大小
    property int ibiStepSize: 5        // 滑动步长：1 表示每来一个新值就更新一次窗口均值

    // =====================================================
    // 基础工具函数
    // =====================================================
    function clamp01(v) {
        var n = Number(v)
        if (isNaN(n))
            return 0.0
        return Math.max(0.0, Math.min(1.0, n))
    }

    function toNumber(v, fallback) {
        var n = Number(v)
        if (isNaN(n))
            return fallback
        return n
    }

    function normalizeValue(v) {
        return v === undefined || v === null ? "" : String(v).trim()
    }

    function hasPhysioValue(v) {
        var s = normalizeValue(v)
        return s !== "" && s !== "0" && s !== "0.0" && s !== "0.00" && s !== "-"
    }

    function hasCommonValue(v) {
        var s = normalizeValue(v)
        return s !== "" && s !== "-"
    }

    function normalizedIbiWindowSize() {
        var n = Math.floor(Number(root.ibiWindowSize))
        if (isNaN(n) || n < 1)
            return 1
        return n
    }

    function normalizedIbiStepSize() {
        var n = Math.floor(Number(root.ibiStepSize))
        if (isNaN(n) || n < 1)
            return 1
        return n
    }

    function smoothStep(current, target, alpha, maxStep, snapZone) {
        var diff = target - current

        if (Math.abs(diff) < snapZone)
            return target

        var step = diff * alpha

        if (step > maxStep)
            step = maxStep
        else if (step < -maxStep)
            step = -maxStep

        return current + step
    }

    function pushWindowSample(buffer, value, windowSize) {
        var buf = buffer.slice()
        buf.push(value)

        while (buf.length > windowSize) {
            buf.shift()
        }

        return buf
    }

    function avgWindow(buffer, fallback) {
        if (!buffer || buffer.length <= 0)
            return fallback

        var sum = 0.0
        for (var i = 0; i < buffer.length; ++i) {
            sum += Number(buffer[i])
        }

        return sum / buffer.length
    }

    // =====================================================
    // 默认学生数据
    // =====================================================
    property var defaultPhysioData: [
        { studentId: "10001", name: "Student 1", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10002", name: "Student 2", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10003", name: "Student 3", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10004", name: "Student 4", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10005", name: "Student 5", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10006", name: "Student 6", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10007", name: "Student 7", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" },
        { studentId: "10008", name: "Student 8", respiration: "0", heartRate: "0", diastolic: "0", systolic: "0" }
    ]

    property var defaultEmotionData: [
        { studentId: "10001", name: "Student 1", result: "-" },
        { studentId: "10002", name: "Student 2", result: "-" },
        { studentId: "10003", name: "Student 3", result: "-" },
        { studentId: "10004", name: "Student 4", result: "-" },
        { studentId: "10005", name: "Student 5", result: "-" },
        { studentId: "10006", name: "Student 6", result: "-" },
        { studentId: "10007", name: "Student 7", result: "-" },
        { studentId: "10008", name: "Student 8", result: "-" }
    ]

    property var defaultCognitionData: [
        { studentId: "10001", name: "Student 1", fatigue: "-" },
        { studentId: "10002", name: "Student 2", fatigue: "-" },
        { studentId: "10003", name: "Student 3", fatigue: "-" },
        { studentId: "10004", name: "Student 4", fatigue: "-" },
        { studentId: "10005", name: "Student 5", fatigue: "-" },
        { studentId: "10006", name: "Student 6", fatigue: "-" },
        { studentId: "10007", name: "Student 7", fatigue: "-" },
        { studentId: "10008", name: "Student 8", fatigue: "-" }
    ]

    property var physioData: controller && controller.physioData !== undefined
        ? controller.physioData
        : defaultPhysioData

    property var emotionData: controller && controller.emotionData !== undefined
        ? controller.emotionData
        : defaultEmotionData

    property var cognitionData: controller && controller.cognitionData !== undefined
        ? controller.cognitionData
        : defaultCognitionData

    // =====================================================
    // GroupSync：共用 IBI 滑动窗口大小和步长
    // =====================================================
    property real rawSyncValue: {
        if (!controller || controller.groupSync === undefined || controller.groupSync === null)
            return 0.0
        return clamp01(controller.groupSync)
    }

    property var syncWindowBuffer: []
    property real syncTargetValue: 0.0
    property real displaySyncValue: 0.0
    property real lastSampledRawSyncValue: -1.0
    property int syncStepCounter: 0

    property real syncSmoothAlpha: 0.045
    property real syncMaxStep: 0.008
    property real syncSnapZone: 0.0005

    property int syncPercent: Math.round(displaySyncValue * 100)

    function resetSyncBuffer() {
        root.syncWindowBuffer = []
        root.syncTargetValue = root.rawSyncValue
        root.displaySyncValue = root.rawSyncValue
        root.lastSampledRawSyncValue = -1.0
        root.syncStepCounter = 0

        if (syncRing)
            syncRing.requestPaint()
    }

    function pushSyncSample(value) {
        var v = clamp01(value)
        var windowSize = normalizedIbiWindowSize()
        var stepSize = normalizedIbiStepSize()

        root.syncWindowBuffer = pushWindowSample(root.syncWindowBuffer, v, windowSize)
        root.syncStepCounter += 1

        // 窗口还没填满时，每次都更新，避免前期一直显示 0
        // 窗口填满后，按 ibiStepSize 更新
        if (root.syncWindowBuffer.length < windowSize || root.syncStepCounter >= stepSize) {
            root.syncTargetValue = avgWindow(root.syncWindowBuffer, v)
            root.syncStepCounter = 0
        }
    }

    // =====================================================
    // LagSpread：共用 IBI 滑动窗口大小和步长
    // =====================================================
    property real rawLagSpreadValue: {
        if (!controller || controller.lagSpread === undefined || controller.lagSpread === null)
            return 0.0

        var v = Number(controller.lagSpread)
        if (isNaN(v))
            return 0.0

        return Math.max(0.0, v)
    }

    property var lagWindowBuffer: []
    property real lagTargetValue: 0.0
    property real displayLagSpreadValue: 0.0
    property real lastSampledRawLagSpreadValue: -1.0
    property int lagStepCounter: 0

    property real lagSmoothAlpha: 0.045
    property real lagMaxStep: 0.008
    property real lagSnapZone: 0.0005

    function resetLagBuffer() {
        root.lagWindowBuffer = []
        root.lagTargetValue = root.rawLagSpreadValue
        root.displayLagSpreadValue = root.rawLagSpreadValue
        root.lastSampledRawLagSpreadValue = -1.0
        root.lagStepCounter = 0
    }

    function pushLagSample(value) {
        var v = Number(value)
        if (isNaN(v))
            return

        v = Math.max(0.0, v)

        var windowSize = normalizedIbiWindowSize()
        var stepSize = normalizedIbiStepSize()

        root.lagWindowBuffer = pushWindowSample(root.lagWindowBuffer, v, windowSize)
        root.lagStepCounter += 1

        // 窗口还没填满时，每次都更新
        // 窗口填满后，按 ibiStepSize 更新
        if (root.lagWindowBuffer.length < windowSize || root.lagStepCounter >= stepSize) {
            root.lagTargetValue = avgWindow(root.lagWindowBuffer, v)
            root.lagStepCounter = 0
        }
    }

    // =====================================================
    // Participation：按“非无人/有人信号”数量计算
    // =====================================================
    function boolValue(v) {
        if (v === true)
            return true

        if (v === false)
            return false

        if (v === 1 || v === "1")
            return true

        if (v === 0 || v === "0")
            return false

        var s = String(v).toLowerCase().trim()

        if (s === "true" || s === "yes" || s === "online" || s === "present" || s === "有人")
            return true

        if (s === "false" || s === "no" || s === "offline" || s === "absent" || s === "无人")
            return false

        return null
    }

    function isNoHumanText(v) {
        if (v === undefined || v === null)
            return false

        var s = String(v).trim()
        var lower = s.toLowerCase()

        return s.indexOf("无人") >= 0 ||
            s.indexOf("没人") >= 0 ||
            lower.indexOf("no human") >= 0 ||
            lower.indexOf("empty") >= 0 ||
            lower.indexOf("absent") >= 0 ||
            lower.indexOf("none") >= 0
    }

    function isHumanText(v) {
        if (v === undefined || v === null)
            return false

        var s = String(v).trim()
        var lower = s.toLowerCase()

        if (isNoHumanText(v))
            return false

        return s.indexOf("有人") >= 0 ||
            lower.indexOf("human") >= 0 ||
            lower.indexOf("present") >= 0 ||
            lower.indexOf("occupied") >= 0
    }

    function getPhysioItemByStudentId(studentId) {
        var list = physioData || []
        var sid = String(studentId)

        for (var i = 0; i < list.length; ++i) {
            var item = list[i]
            if (item && item.studentId !== undefined && String(item.studentId) === sid)
                return item
        }

        return null
    }

    function itemIsHumanPresent(item) {
        if (!item)
            return false

        var keys = [
            "is_human_present",
            "isHumanPresent",
            "human_present",
            "humanPresent",
            "hasHuman",
            "present",
            "occupancy",
            "isPresent"
        ]

        for (var i = 0; i < keys.length; ++i) {
            var k = keys[i]

            if (item[k] !== undefined && item[k] !== null) {
                var b = boolValue(item[k])
                if (b !== null)
                    return b

                if (isNoHumanText(item[k]))
                    return false

                if (isHumanText(item[k]))
                    return true
            }
        }

        var textKeys = [
            "state",
            "status",
            "humanState",
            "presence",
            "presenceState",
            "fatigue_state",
            "fatigueState"
        ]

        for (var j = 0; j < textKeys.length; ++j) {
            var tk = textKeys[j]
            if (item[tk] !== undefined && item[tk] !== null) {
                if (isNoHumanText(item[tk]))
                    return false

                if (isHumanText(item[tk]))
                    return true
            }
        }

        if (hasPhysioValue(item.respiration))
            return true
        if (hasPhysioValue(item.heartRate))
            return true
        if (hasPhysioValue(item.diastolic))
            return true
        if (hasPhysioValue(item.systolic))
            return true

        return false
    }

    property int totalStudentCount: defaultPhysioData.length

    property int presentStudentCount: {
        var count = 0

        for (var i = 0; i < defaultPhysioData.length; ++i) {
            var sid = defaultPhysioData[i].studentId
            var item = getPhysioItemByStudentId(sid)

            if (itemIsHumanPresent(item))
                count += 1
        }

        return count
    }

    property real participationValue: {
        if (totalStudentCount <= 0)
            return 0.0

        return Math.max(0.0, Math.min(1.0, presentStudentCount / totalStudentCount))
    }

    property int participationPercent: Math.round(participationValue * 100)

    // =====================================================
    // 数据变化监听 + 兜底轮询
    // =====================================================
    Connections {
        target: root.controller
        ignoreUnknownSignals: true

        function onGroupSyncChanged() {
            root.lastSampledRawSyncValue = root.rawSyncValue
            root.pushSyncSample(root.rawSyncValue)
        }

        function onLagSpreadChanged() {
            root.lastSampledRawLagSpreadValue = root.rawLagSpreadValue
            root.pushLagSample(root.rawLagSpreadValue)
        }
    }

    Timer {
        id: syncLagSampleTimer
        interval: 200
        repeat: true
        running: true

        onTriggered: {
            var sv = root.rawSyncValue
            if (root.lastSampledRawSyncValue < 0 ||
                Math.abs(sv - root.lastSampledRawSyncValue) > 0.000001) {
                root.lastSampledRawSyncValue = sv
                root.pushSyncSample(sv)
            }

            var lv = root.rawLagSpreadValue
            if (root.lastSampledRawLagSpreadValue < 0 ||
                Math.abs(lv - root.lastSampledRawLagSpreadValue) > 0.000001) {
                root.lastSampledRawLagSpreadValue = lv
                root.pushLagSample(lv)
            }
        }
    }

    Timer {
        id: syncLagSmoothTimer
        interval: 33
        repeat: true
        running: true

        onTriggered: {
            root.displaySyncValue = smoothStep(
                root.displaySyncValue,
                root.syncTargetValue,
                root.syncSmoothAlpha,
                root.syncMaxStep,
                root.syncSnapZone
            )

            root.displayLagSpreadValue = smoothStep(
                root.displayLagSpreadValue,
                root.lagTargetValue,
                root.lagSmoothAlpha,
                root.lagMaxStep,
                root.lagSnapZone
            )

            syncRing.requestPaint()
        }
    }

    onControllerChanged: {
        resetSyncBuffer()
        resetLagBuffer()
    }

    onIbiWindowSizeChanged: {
        resetSyncBuffer()
        resetLagBuffer()
    }

    onIbiStepSizeChanged: {
        root.syncStepCounter = 0
        root.lagStepCounter = 0
    }

    Component.onCompleted: {
        resetSyncBuffer()
        resetLagBuffer()
    }

    // =====================================================
    // 文本、颜色判断
    // =====================================================
    function syncStatusText(v) {
        if (v >= 0.75) return "高同步"
        if (v >= 0.45) return "中同步"
        return "低同步"
    }

    function syncTrendText(v) {
        if (v >= 0.75) return "稳定"
        if (v >= 0.45) return "波动"
        return "需关注"
    }

    function syncColor(v) {
        if (v >= 0.75) return "#52c41a"
        if (v >= 0.45) return "#faad14"
        return "#ff4d4f"
    }

    readonly property int colGap: 8
    readonly property int respWidth: 90
    readonly property int heartWidth: 90
    readonly property int diaWidth: 100
    readonly property int sysWidth: 100
    readonly property int emotionWidth: 110
    readonly property int fatigueWidth: 100

    function fixedColumnsWidth() {
        return respWidth + heartWidth + diaWidth + sysWidth
            + emotionWidth + fatigueWidth
    }

    function studentColumnWidth(totalWidth) {
        return Math.max(220, totalWidth - fixedColumnsWidth() - colGap * 6)
    }

    function findEmotion(studentId, name, index) {
        for (var i = 0; i < emotionData.length; ++i) {
            var item = emotionData[i]
            if ((item.studentId !== undefined && item.studentId === studentId) ||
                (item.name !== undefined && item.name === name)) {
                return item
            }
        }
        return index < emotionData.length ? emotionData[index] : null
    }

    function findCognition(studentId, name, index) {
        for (var i = 0; i < cognitionData.length; ++i) {
            var item = cognitionData[i]
            if ((item.studentId !== undefined && item.studentId === studentId) ||
                (item.name !== undefined && item.name === name)) {
                return item
            }
        }
        return index < cognitionData.length ? cognitionData[index] : null
    }

    function rowHasData(p, e, c) {
        if (p) {
            if (itemIsHumanPresent(p)) return true
            if (hasPhysioValue(p.respiration)) return true
            if (hasPhysioValue(p.heartRate)) return true
            if (hasPhysioValue(p.diastolic)) return true
            if (hasPhysioValue(p.systolic)) return true
        }

        if (e && hasCommonValue(e.result)) return true

        if (c) {
            if (hasCommonValue(c.fatigue)) return true
        }

        return false
    }

    property var mergedStudentData: {
        var physioList = physioData || []
        var emotionList = emotionData || []
        var cognitionList = cognitionData || []
        var maxLen = Math.max(physioList.length, emotionList.length, cognitionList.length)
        var result = []

        for (var i = 0; i < maxLen; ++i) {
            var p = i < physioList.length ? physioList[i] : {}
            var studentId = p.studentId !== undefined ? p.studentId : ""
            var name = p.name !== undefined ? p.name : ""

            var e = findEmotion(studentId, name, i)
            var c = findCognition(studentId, name, i)

            if ((!name || name === "") && e && e.name !== undefined)
                name = e.name
            if ((!name || name === "") && c && c.name !== undefined)
                name = c.name

            if ((!studentId || studentId === "") && e && e.studentId !== undefined)
                studentId = e.studentId
            if ((!studentId || studentId === "") && c && c.studentId !== undefined)
                studentId = c.studentId

            result.push({
                studentId: studentId,
                name: name,
                respiration: p.respiration !== undefined ? p.respiration : "0",
                heartRate: p.heartRate !== undefined ? p.heartRate : "0",
                diastolic: p.diastolic !== undefined ? p.diastolic : "0",
                systolic: p.systolic !== undefined ? p.systolic : "0",
                emotionResult: e && e.result !== undefined ? e.result : "-",
                fatigue: c && c.fatigue !== undefined ? c.fatigue : "-",
                hasData: rowHasData(p, e, c)
            })
        }

        return result
    }

    Rectangle {
        anchors.fill: parent
        color: "#f5f5f5"
        border.color: "#d9d9d9"
        radius: 10
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 8
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 24
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        ColumnLayout {
            id: contentColumn
            width: flick.width - 16
            spacing: 12

            HusText {
                text: "结果展示"
                font.pixelSize: 24
                font.bold: true
            }

            Rectangle {
                Layout.fillWidth: true
                height: 4
                color: "#8c8c8c"
                radius: 2
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                HusText {
                    text: "1. 学生综合数据表"
                    font.pixelSize: 18
                    font.bold: true
                }

                Rectangle {
                    Layout.fillWidth: true
                    color: "#ffffff"
                    border.color: "#d9d9d9"
                    radius: 8
                    implicitHeight: tableBody.implicitHeight + 24

                    Column {
                        id: tableBody
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 6

                        Rectangle {
                            width: parent.width
                            height: 42
                            color: "#fafafa"
                            border.color: "#d9d9d9"
                            radius: 6

                            Row {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: root.colGap

                                Rectangle {
                                    width: root.studentColumnWidth(tableBody.width - 24)
                                    height: parent.height
                                    color: "transparent"

                                    HusText {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 4
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: "学生"
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    width: root.respWidth
                                    height: parent.height
                                    color: "transparent"
                                    HusText {
                                        anchors.centerIn: parent
                                        text: "呼吸"
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    width: root.heartWidth
                                    height: parent.height
                                    color: "transparent"
                                    HusText {
                                        anchors.centerIn: parent
                                        text: "心率"
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    width: root.diaWidth
                                    height: parent.height
                                    color: "transparent"
                                    HusText {
                                        anchors.centerIn: parent
                                        text: "舒张压"
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    width: root.sysWidth
                                    height: parent.height
                                    color: "transparent"
                                    HusText {
                                        anchors.centerIn: parent
                                        text: "收缩压"
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    width: root.emotionWidth
                                    height: parent.height
                                    color: "transparent"
                                    HusText {
                                        anchors.centerIn: parent
                                        text: "情绪"
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    width: root.fatigueWidth
                                    height: parent.height
                                    color: "transparent"
                                    HusText {
                                        anchors.centerIn: parent
                                        text: "疲劳"
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        Repeater {
                            model: root.mergedStudentData

                            delegate: Rectangle {
                                width: tableBody.width
                                height: 48
                                color: index % 2 === 0 ? "#ffffff" : "#fafafa"
                                border.color: "#e8e8e8"
                                radius: 6

                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: root.colGap

                                    Rectangle {
                                        id: studentCell
                                        width: root.studentColumnWidth(tableBody.width - 24)
                                        height: parent.height
                                        color: "transparent"

                                        Row {
                                            anchors.left: parent.left
                                            anchors.leftMargin: 4
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 10

                                            Rectangle {
                                                id: idBadge
                                                width: 94
                                                height: 32
                                                radius: 16
                                                color: modelData.hasData ? "#d9f7be" : "#f0f0f0"
                                                border.color: modelData.hasData ? "#95de64" : "#d9d9d9"

                                                HusText {
                                                    anchors.centerIn: parent
                                                    text: String(modelData.studentId ?? "")
                                                    font.bold: true
                                                }
                                            }

                                            HusText {
                                                width: studentCell.width - idBadge.width - 24
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: String(modelData.name ?? "")
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }

                                    Rectangle {
                                        width: root.respWidth
                                        height: parent.height
                                        color: "transparent"
                                        HusText {
                                            anchors.centerIn: parent
                                            text: String(modelData.respiration ?? "0")
                                        }
                                    }

                                    Rectangle {
                                        width: root.heartWidth
                                        height: parent.height
                                        color: "transparent"
                                        HusText {
                                            anchors.centerIn: parent
                                            text: String(modelData.heartRate ?? "0")
                                        }
                                    }

                                    Rectangle {
                                        width: root.diaWidth
                                        height: parent.height
                                        color: "transparent"
                                        HusText {
                                            anchors.centerIn: parent
                                            text: String(modelData.diastolic ?? "0")
                                        }
                                    }

                                    Rectangle {
                                        width: root.sysWidth
                                        height: parent.height
                                        color: "transparent"
                                        HusText {
                                            anchors.centerIn: parent
                                            text: String(modelData.systolic ?? "0")
                                        }
                                    }

                                    Rectangle {
                                        width: root.emotionWidth
                                        height: parent.height
                                        color: "transparent"

                                        Rectangle {
                                            width: 88
                                            height: 30
                                            radius: 15
                                            anchors.centerIn: parent
                                            color: hasCommonValue(modelData.emotionResult) ? "#d9f7be" : "#f0f0f0"
                                            border.color: hasCommonValue(modelData.emotionResult) ? "#95de64" : "#d9d9d9"

                                            HusText {
                                                anchors.centerIn: parent
                                                text: String(modelData.emotionResult ?? "-")
                                                font.bold: true
                                            }
                                        }
                                    }

                                    Rectangle {
                                        width: root.fatigueWidth
                                        height: parent.height
                                        color: "transparent"

                                        Rectangle {
                                            width: 88
                                            height: 30
                                            radius: 15
                                            anchors.centerIn: parent
                                            color: hasCommonValue(modelData.fatigue) ? "#fff7e6" : "#f0f0f0"
                                            border.color: hasCommonValue(modelData.fatigue) ? "#ffd591" : "#d9d9d9"

                                            HusText {
                                                anchors.centerIn: parent
                                                text: String(modelData.fatigue ?? "-")
                                                font.bold: true
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 4
                color: "#8c8c8c"
                radius: 2
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                HusText {
                    text: "2. 生理同步状态"
                    font.pixelSize: 18
                    font.bold: true
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 220
                    color: "#ffffff"
                    border.color: "#d9d9d9"
                    radius: 8

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 20
                        spacing: 28

                        Item {
                            Layout.preferredWidth: 180
                            Layout.preferredHeight: 180

                            Canvas {
                                id: syncRing
                                anchors.fill: parent

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()

                                    var w = width
                                    var h = height
                                    var cx = w / 2
                                    var cy = h / 2
                                    var radius = Math.min(w, h) / 2 - 16
                                    var lineWidth = 14

                                    var startAngle = -Math.PI / 2
                                    var endAngle = startAngle + Math.PI * 2 * root.displaySyncValue

                                    ctx.beginPath()
                                    ctx.lineWidth = lineWidth
                                    ctx.strokeStyle = "#f0f0f0"
                                    ctx.arc(cx, cy, radius, 0, Math.PI * 2, false)
                                    ctx.stroke()

                                    ctx.beginPath()
                                    ctx.lineWidth = lineWidth
                                    ctx.lineCap = "round"
                                    ctx.strokeStyle = root.syncColor(root.displaySyncValue)
                                    ctx.arc(cx, cy, radius, startAngle, endAngle, false)
                                    ctx.stroke()
                                }

                                Connections {
                                    target: root
                                    function onDisplaySyncValueChanged() {
                                        syncRing.requestPaint()
                                    }
                                }

                                Component.onCompleted: requestPaint()
                            }

                            Column {
                                anchors.centerIn: parent
                                spacing: 4

                                HusText {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: root.syncPercent + "%"
                                    font.pixelSize: 30
                                    font.bold: true
                                    color: root.syncColor(root.displaySyncValue)
                                }

                                HusText {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "GroupSync"
                                    font.pixelSize: 14
                                    color: "#8c8c8c"
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 14

                            RowLayout {
                                spacing: 12

                                HusText {
                                    text: "同步状态："
                                    font.pixelSize: 16
                                    font.bold: true
                                }

                                Rectangle {
                                    width: 110
                                    height: 34
                                    radius: 17
                                    color: root.syncColor(root.displaySyncValue)

                                    HusText {
                                        anchors.centerIn: parent
                                        text: root.syncStatusText(root.displaySyncValue)
                                        color: "white"
                                        font.bold: true
                                    }
                                }
                            }

                            HusText {
                                text: "同步指数：" + root.displaySyncValue.toFixed(3)
                                font.pixelSize: 15
                            }

                            HusText {
                                text: "快慢分散程度：" + root.displayLagSpreadValue.toFixed(3)
                                font.pixelSize: 15
                            }

                            // HusText {
                            //     text: "参与比例：" + 100 + "%（" + root.presentStudentCount + "/" + 4 + "）"
                            //     font.pixelSize: 15
                            // }

                            // HusText {
                            //     text: "趋势：" + root.syncTrendText(root.displaySyncValue)
                            //     font.pixelSize: 15
                            //     color: "#595959"
                            // }
                        }
                    }
                }
            }

            Item {
                width: 1
                height: 12
            }
        }
    }
}
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HuskarUI.Basic
import MuApp

HusWindow {
    id: app

    minimumWidth: 1400
    minimumHeight: 600
    width: 1400
    height: 800
    visible: true
    title: Qt.application.displayName

    captionBar.color: HusTheme.Primary.colorFillTertiary
    captionBar.showThemeButton: true

    Item {
        id: content
        anchors.left: parent.left
        anchors.top: app.captionBar.bottom
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        MenuButton {
            id: navModeButton
            anchors.left: navMenu.left
            anchors.top: parent.top
            anchors.right: navMenu.right
            anchors.margins: 5
            anchors.rightMargin: 8
            iconSource: HusIcon.MenuOutlined

            onClicked: navMenu.changeCompactMode()
        }

        HusMenu {
            id: navMenu
            defaultMenuWidth: 200
            anchors.left: parent.left
            anchors.top: navModeButton.bottom
            anchors.topMargin: -5
            anchors.bottom: settingButton.top
            showToolTip: compactMode === HusMenu.Mode_Compact
            defaultSelectedKeys: ["realtime"]
            initModel: app.getNavMenuModel()

            onClickMenu: (deep, key, keyPath, data) => {
                console.debug("onClickMenu", deep, key, keyPath, JSON.stringify(data))
                if (data && data.source)
                    app.loadPage(data.source)
            }

            function changeCompactMode() {
                if (compactMode === HusMenu.Mode_Compact)
                    compactMode = HusMenu.Mode_Relaxed
                else
                    compactMode = HusMenu.Mode_Compact
            }
        }

        HusDivider {
            height: 1
            anchors.left: navMenu.left
            anchors.right: navMenu.right
            anchors.bottom: settingButton.top
            anchors.margins: 5
        }

        MenuButton {
            id: settingButton
            anchors.left: navMenu.left
            anchors.right: navMenu.right
            anchors.bottom: parent.bottom
            anchors.margins: 5
            anchors.rightMargin: 8
            text: qsTr("设置")
            iconSource: HusIcon.SettingOutlined
            isCompact: navMenu.compactMode === HusMenu.Mode_Compact

            onClicked: {
                // HusMenu 没有 clearSelectedMenu()，置空 selectedKey 以取消当前选中项
                navMenu.selectedKey = ""
                app.loadPage("ui/Pages/SettingPage.qml")
            }
        }

        Item {
            id: container
            anchors.left: navMenu.right
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 8
            anchors.leftMargin: 0
            clip: true

            Rectangle {
                anchors.fill: parent
                color: HusTheme.HusCard.colorBg
                border.color: HusTheme.HusCard.colorBorder
                opacity: 0.6
                radius: 10
            }

            Loader {
                id: containerLoader
                anchors.fill: parent
            }
        }
    }

    HusMessage {
        id: toast
        z: 999
        parent: app.captionBar
        width: parent.width
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.bottom

        Connections {
            target: AppController

            function onRequestShowMessage(msg) {
                toast.open(msg)
            }

            function onRequestCloseMessage(key) {
                toast.close(key)
            }

            function onRequestSetMessageProperty(key, property, value) {
                toast.setProperty(key, property, value)
            }
        }
    }

    HusNotification {
        id: notify
        parent: Overlay.overlay
        anchors.fill: parent
        anchors.topMargin: captionBar.height
        position: HusNotification.Position_TopRight

        Connections {
            target: AppController

            function onRequestShowNotification(msg) {
                notify.open(msg)
            }

            function onRequestCloseNotification(key) {
                notify.close(key)
            }

            function onRequestSetNotificationProperty(key, property, value) {
                notify.setProperty(key, property, value)
            }
        }
    }

    /*
        第二个窗口：结果展示窗口
        程序运行时会和主窗口一起弹出。

        注意：
        transientParent: null
        modality: Qt.NonModal
        flags: Qt.Window ...

        这几项用于保证它是独立顶层窗口。
        最小化后可以从任务栏正常恢复。
    */
    HusWindow {
        id: summaryWindow

        width: 1100
        height: 760
        minimumWidth: 900
        minimumHeight: 560
        visible: true
        title: qsTr("结果展示")

        transientParent: null
        modality: Qt.NonModal

        flags: Qt.Window
            | Qt.WindowTitleHint
            | Qt.WindowSystemMenuHint
            | Qt.WindowMinimizeButtonHint
            | Qt.WindowMaximizeButtonHint
            | Qt.WindowCloseButtonHint

        captionBar.color: HusTheme.Primary.colorFillTertiary
        captionBar.showThemeButton: true

        Item {
            id: summaryContent
            anchors.left: parent.left
            anchors.top: summaryWindow.captionBar.bottom
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 8

            SummaryView {
                id: summaryView
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: summaryStatusBar.top
                anchors.bottomMargin: 8

                controller: summaryController
            }

            RowLayout {
                id: summaryStatusBar
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 36
                spacing: 8

                HusSpin {
                    Layout.alignment: Qt.AlignVCenter
                    spinning: summaryService.status === DataStreamService.Connecting
                    sizeHint: "small"
                }

                HusText {
                    Layout.alignment: Qt.AlignVCenter

                    text: {
                        switch (summaryService.status) {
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
        }

        SummaryController {
            id: summaryController
            dataStreamService: summaryService
        }

        DataStreamService {
            id: summaryService
            subStudentId: "__summary__"

            onStatusChanged: (status) => {
                console.log("[SummaryWindow] service status changed:", status)
            }

            onConnectTimesChanged: (times) => {
                console.log("[SummaryWindow] connect times:", times)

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

        Component.onCompleted: {
            summaryController.reset()
            summaryService.subStudentId = "__summary__"
        }
    }

    Component.onCompleted: {
        setWindowEffect()
        HusTheme.darkMode = MuSettingsMgr.appDarkMode
        navMenu.compactMode = MuSettingsMgr.navMenuCompactMode

        // 一启动就加载实时采集页面，这样实时曲线页面的 DataStreamService 会立即创建并订阅 10001
        app.loadPage("ui/Pages/RealtimePage.qml")

        // 如果你想默认打开主页，改回这一行：
        // app.loadPage("ui/Pages/HomePage.qml")
    }

    Component.onDestruction: {
        MuSettingsMgr.appDarkMode = HusTheme.darkMode
        MuSettingsMgr.navMenuCompactMode = navMenu.compactMode
    }

    component MenuButton: HusButton {
        id: __menuBtn

        property int iconSize: HusTheme.HusMenu.fontSize
        property var iconSource: 0 ?? ""
        property int iconSpacing: 8
        property bool isCompact: false

        effectEnabled: false
        colorBorder: "transparent"
        colorBg: hovered ? HusTheme.HusMenu.colorBgHover : HusTheme.HusMenu.colorBg
        horizontalPadding: 12
        verticalPadding: 10
        radiusBg: HusRadius { all: HusTheme.HusMenu.radiusMenuBg }

        contentItem: RowLayout {
            spacing: parent.iconSpacing

            HusIconText {
                color: HusTheme.Primary.colorTextBase
                iconSize: __menuBtn.iconSize
                iconSource: __menuBtn.iconSource
            }

            HusText {
                Layout.alignment: Qt.AlignVCenter
                Layout.fillWidth: true
                text: __menuBtn.text
                visible: !__menuBtn.isCompact
            }
        }
    }

    function setWindowEffect() {
        if (Qt.platform.os === "windows") {
            if (setSpecialEffect(HusWindow.Win_MicaAlt)) return
            if (setSpecialEffect(HusWindow.Win_Mica)) return
            if (setSpecialEffect(HusWindow.Win_AcrylicMaterial)) return
            setSpecialEffect(HusWindow.Win_DwmBlur)
        } else if (Qt.platform.os === "osx") {
            setSpecialEffect(HusWindow.Mac_BlurEffect)
        }
    }

    function getNavMenuModel() {
        return [
            {
                key: "home",
                label: qsTr("主页"),
                iconSource: HusIcon.HomeOutlined,
                source: "ui/Pages/HomePage.qml"
            },
            {
                key: "realtime",
                label: qsTr("实时采集"),
                iconSource: HusIcon.FundProjectionScreenOutlined,
                source: "ui/Pages/RealtimePage.qml"
            },
            {
                key: "offline",
                label: qsTr("离线分析"),
                iconSource: HusIcon.DotChartOutlined,
                source: "ui/Pages/OfflinePage.qml"
            },
            {
                key: "storage",
                label: qsTr("存储库"),
                iconSource: HusIcon.CloudOutlined,
                source: "ui/Pages/StoragePage.qml"
            },
            {
                key: "videorealtime",
                label: qsTr("实时视频采集"),
                iconSource: HusIcon.FundProjectionScreenOutlined,
                source: "ui/Pages/VideoRealTime.qml"
            }
        ]
    }

    function loadPage(source) {
        if (containerLoader.source !== source) {
            containerLoader.source = source
        }
    }
}
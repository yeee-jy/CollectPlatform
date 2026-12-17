cmake_minimum_required(VERSION 3.20)

if (NOT APP_VERSION)
    set(APP_VERSION "0.1.0")
endif()

project(MuApp VERSION ${APP_VERSION} LANGUAGES CXX)
set(TARGET_OUTPUT_NAME "Multimodal App")

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)

# ========== 修复：新增 QuickControls2 ==========
find_package(Qt6 COMPONENTS Core WebSockets Quick Qml Graphs QuickControls2 REQUIRED)
find_package(HuskarUI REQUIRED)
qt_standard_project_setup(REQUIRES 6.5)

# ===== FFmpeg + librtmp（统一走 pkg-config）=====
find_package(PkgConfig REQUIRED)

pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavcodec
    libavformat
    libavutil
    libswscale
    libswresample
    libavdevice
)

pkg_check_modules(librtmp REQUIRED IMPORTED_TARGET librtmp)

set(FFMPEG_LIBS PkgConfig::FFMPEG)
set(LIBRTMP_LIBS PkgConfig::librtmp)
# ===== END =====

set(CPP_FILES
    main.cpp
)

qt_add_resources(RESOURCES resources/resources.qrc)

qt_add_executable(${PROJECT_NAME}
    ${CPP_FILES} ${RESOURCES}
)

qt_policy(SET QTP0004 NEW)

set(QML_FILES
    App.qml
    AppController.qml
    ui/Components/MuPage.qml
    ui/Components/MuScrollablePage.qml
    ui/Components/MuPanel.qml
    ui/Components/Charts/MuDateTimeAxis.qml
    ui/Components/Charts/MuValueAxis.qml
    ui/Components/Charts/MuGraphsTheme.qml
    ui/Components/Charts/MuLineSeries.qml
    ui/Components/Charts/SingleLineChart.qml
    ui/Components/Charts/MultiLineChart.qml
    ui/Components/Charts/util.js
    ui/Views/EEGView.qml
    ui/Views/BandView.qml
    ui/Views/MMWAVView.qml
    ui/Views/BCGView.qml
    ui/Views/RPPGView.qml
    ui/Views/SummaryView.qml
    ui/Views/EmotionResultCard.qml
    ui/Pages/HomePage.qml
    ui/Pages/RealtimePage.qml
    ui/Pages/OfflinePage.qml
    ui/Pages/StoragePage.qml
    ui/Pages/SettingPage.qml
    ui/Pages/VideoRealTime.qml
)

set(QML_CPP_FILES
    src/models/MinMaxQueue.h src/models/MinMaxQueue.cpp
    src/models/BandViewFrame.h src/models/BandViewFrame.cpp
    src/models/EmotionModel.h src/models/EmotionModel.cpp
    src/models/EEGViewFrame.h src/models/EEGViewFrame.cpp
    src/models/BcgViewFrame.cpp src/models/BcgViewFrame.h
    src/models/MmWavViewFrame.cpp src/models/MmWavViewFrame.h
    src/models/RppgViewFrame.cpp src/models/RppgViewFrame.h
    src/controllers/MmwavViewController.cpp src/controllers/MmwavViewController.h
    src/controllers/RppgViewController.cpp src/controllers/RppgViewController.h
    src/controllers/SummaryController.cpp src/controllers/SummaryController.h
    src/services/MuSettingsMgr.h src/services/MuSettingsMgr.cpp
    src/services/DataStreamService.h src/services/DataStreamService.cpp
    src/controllers/BandViewController.h src/controllers/BandViewController.cpp
    src/controllers/BcgViewController.h src/controllers/BcgViewController.cpp
    src/controllers/EEGViewController.h src/controllers/EEGViewController.cpp
    src/VideoRealTime/framequeue.h src/VideoRealTime/framequeue.cpp
    src/VideoRealTime/H264Decoder.cpp src/VideoRealTime/H264Decoder.h
    src/VideoRealTime/mediabase.h
    src/VideoRealTime/packetqueue.cpp src/VideoRealTime/packetqueue.h
    src/VideoRealTime/PullWork.cpp src/VideoRealTime/PullWork.h
    src/VideoRealTime/RTMPBase.cpp src/VideoRealTime/RTMPBase.h
    src/VideoRealTime/RTMPPlayer.cpp src/VideoRealTime/RTMPPlayer.h
    src/VideoRealTime/TimesUtil.h
    src/VideoRealTime/Video_View.cpp src/VideoRealTime/Video_View.h
    src/VideoRealTime/VideoDecodeLoop.cpp src/VideoRealTime/VideoDecodeLoop.h
    src/VideoRealTime/VideoPaintedItem.h
)

set(CXX_SOURCE_FILES
    src/services/network/WebsocketClient.h src/services/network/WebsocketClient.cpp
    src/services/network/WebsocketMgr.h src/services/network/WebsocketMgr.cpp
)

set_source_files_properties(AppController.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(${PROJECT_NAME}
    URI MuApp
    VERSION 1.0
    QML_FILES ${QML_FILES}
    SOURCES ${QML_CPP_FILES}
)

# ========== 新增：QML模块依赖导出，辅助windeployqt识别 ==========
qt_import_qml_plugins(${PROJECT_NAME})

target_sources(${PROJECT_NAME} PRIVATE
    ${CXX_SOURCE_FILES}
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services
    ${CMAKE_CURRENT_SOURCE_DIR}/src/controllers
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    APP_VERSION="${APP_VERSION}"
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:QT_QML_DEBUG>
)

set(APP_PACKAGE_DIR ${APP_OUTPUT_DIRECTORY}/muapp)

set_target_properties(${PROJECT_NAME} PROPERTIES
    OUTPUT_NAME ${TARGET_OUTPUT_NAME}
    RUNTIME_OUTPUT_DIRECTORY ${APP_PACKAGE_DIR}
    MACOSX_BUNDLE_GUI_IDENTIFIER "edu.perlab.MuApp"
    MACOSX_BUNDLE_COPYRIGHT "Copyright©2025 CCNU PerLab. All rights reserved."
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE FALSE # 如果使用CLion / VS Code等IDE进行调试时无法看到js console输出，则需要屏蔽此属性
)

# ========== 修复：链接 QuickControls2 ==========
target_link_libraries(${PROJECT_NAME}
    PRIVATE Qt6::Core Qt6::WebSockets Qt6::Quick Qt6::Qml Qt6::Graphs Qt6::QuickControls2 HuskarUI::Basic PlatformCommon
    ${FFMPEG_LIBS} ${LIBRTMP_LIBS}
)

if (WIN32)
    set(DEBUG_SUFFIX $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:d>)
    set(THIRD_DLIBS
        ${HuskarUI_DIR}/../../../bin/HuskarUIBasic${DEBUG_SUFFIX}.dll
    )

    # 依赖部署必须挂在可执行文件的 POST_BUILD 上：
    # 以前只放在独立的 Deploy_ 目标里，用 CLion / VS Code 这类 IDE 只构建 MuApp
    # 目标（或该目标被跳过）时 windeployqt 根本不会运行，输出目录里的
    # qml/QtQuick/Controls 就是残缺的，启动时报
    #   module "QtQuick.Controls" plugin "qtquickcontrols2plugin" not found
    find_program(QT_DEPLOY_QT NAMES windeployqt)
    if (NOT QT_DEPLOY_QT)
        set(QT_DEPLOY_QT "${QT6_INSTALL_PREFIX}/bin/windeployqt${CMAKE_EXECUTABLE_SUFFIX}")
    endif()
    if (NOT EXISTS "${QT_DEPLOY_QT}")
        message(FATAL_ERROR "未找到 windeployqt：请把 Qt 的 bin 目录加入 PATH，或用 -DQT_DEPLOY_QT=<path> 指定")
    endif()

    set(QT_DEPLOY_ARGS
        ${APP_PACKAGE_DIR}/${TARGET_OUTPUT_NAME}.exe
        # 必须用 IF 表达式保证这里永远产出一个非空参数：
        # 之前用两个独立的 $<CONFIG> 表达式，空的那一个会变成 "" 传进命令行，
        # windeployqt 把它当成文件路径直接报 `"" does not exist` 并中止部署，
        # 导致输出目录的 QML 模块停在旧状态（QtQuick.Controls 缺 plugin）。
        $<IF:$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>,--debug,--release>
        --qmldir=${CMAKE_CURRENT_SOURCE_DIR}
        --no-widgets
        --translations en,zh_CN
        --translationdir i18n
    )

    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Copy 3rd party QML modules ..."
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${HuskarUI_QML_IMPORT_PATH} ${APP_PACKAGE_DIR}/qml
        COMMAND ${CMAKE_COMMAND} -E echo "Copy Qt6 dependencies ..."
        COMMAND ${QT_DEPLOY_QT} ${QT_DEPLOY_ARGS}
        COMMAND ${CMAKE_COMMAND} -E echo "Copy 3rd party dependencies ..."
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${THIRD_DLIBS} ${APP_PACKAGE_DIR}
        WORKING_DIRECTORY ${APP_PACKAGE_DIR}
        COMMENT "Deploying dependencies for ${PROJECT_NAME} ..."
        VERBATIM
    )

    # 手动“强制重新部署”：cmake --build <build-dir> --target Deploy_MuApp
    # （比如手工删过输出目录里的文件、或换了 Qt 版本想重新拷一遍时用）
    add_custom_target(Deploy_${PROJECT_NAME}
        COMMAND ${CMAKE_COMMAND} -E echo "Copy 3rd party QML modules ..."
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${HuskarUI_QML_IMPORT_PATH} ${APP_PACKAGE_DIR}/qml
        COMMAND ${CMAKE_COMMAND} -E echo "Copy Qt6 dependencies ..."
        COMMAND ${QT_DEPLOY_QT} ${QT_DEPLOY_ARGS}
        COMMAND ${CMAKE_COMMAND} -E echo "Copy 3rd party dependencies ..."
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${THIRD_DLIBS} ${APP_PACKAGE_DIR}
        COMMENT "Re-deploying dependencies for ${PROJECT_NAME} ..."
        WORKING_DIRECTORY ${APP_PACKAGE_DIR}
        DEPENDS ${PROJECT_NAME}
        VERBATIM
    )
elseif(APPLE)
    add_custom_command(
        TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${HuskarUI_QML_IMPORT_PATH} ${APP_PACKAGE_DIR}/${TARGET_OUTPUT_NAME}.app/Contents/Resources/qml
    )

    find_program(QT_DEPLOY_QT NAMES macdeployqt)
    set(QT_DEPLOY_ARGS
        ${APP_PACKAGE_DIR}/${TARGET_OUTPUT_NAME}.app
        $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-no-strip>
        -qmldir=${CMAKE_CURRENT_SOURCE_DIR}
        -appstore-compliant
    )
    add_custom_target(Deploy_${PROJECT_NAME} ALL
        COMMAND ${CMAKE_COMMAND} -E echo "Copy Qt6 dependencies ..."
        COMMAND ${QT_DEPLOY_QT} ${QT_DEPLOY_ARGS}
        COMMENT "Deploying dependencies for ${PROJECT_NAME} after build ..."
        WORKING_DIRECTORY ${APP_PACKAGE_DIR}
        DEPENDS ${PROJECT_NAME}
    )
endif()

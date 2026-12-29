cmake_minimum_required(VERSION 3.19)

project(FGS VERSION 1.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    enable_language(OBJCXX)
endif()

# 双平台 Universal 构建需要官方多架构 Qt；使用 Homebrew Qt 时请注释掉
# set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(NOT CMAKE_PREFIX_PATH)
    if(DEFINED ENV{QT_DIR} AND NOT "$ENV{QT_DIR}" STREQUAL "")
        list(APPEND CMAKE_PREFIX_PATH "$ENV{QT_DIR}")
    elseif(DEFINED ENV{QT_ROOT_DIR} AND NOT "$ENV{QT_ROOT_DIR}" STREQUAL "")
        list(APPEND CMAKE_PREFIX_PATH "$ENV{QT_ROOT_DIR}")
    endif()
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Gui PrintSupport Network)
find_package(Qt6 6.4 QUIET COMPONENTS Svg)

qt_standard_project_setup()

set(FLOWGRAPH_SOURCES
    src/main.cpp
    src/core/ViewTransform.h
    src/core/Shapes.h
    src/core/Shapes.cpp
    src/core/Style.h
    src/core/ShapeItem.h
    src/core/ShapeItem.cpp
    src/core/Page.h
    src/core/Page.cpp
    src/core/Flowchart.h
    src/core/Flowchart.cpp
    src/core/AiActions.h
    src/core/AiActions.cpp
    src/core/Document.h
    src/core/Document.cpp
    src/core/Connector.h
    src/core/Connector.cpp
    src/command/Command.h
    src/command/CommandStack.h
    src/command/CommandStack.cpp
    src/command/Commands.h
    src/command/Commands.cpp
    src/io/DocumentIO.h
    src/io/DocumentIO.cpp
    src/io/ImageExporter.h
    src/io/ImageExporter.cpp
    src/io/GifExporter.h
    src/io/GifExporter.cpp
    src/io/PdfExporter.h
    src/io/PdfExporter.cpp
    src/io/SvgExporter.h
    src/io/SvgExporter.cpp
    src/io/SvgImporter.h
    src/io/SvgImporter.cpp
    src/render/PageRenderer.h
    src/render/PageRenderer.cpp
    src/ui/component/popup/ContextMenu.h
    src/ui/component/popup/ContextMenu.cpp
    src/ui/component/popup/Dialog.h
    src/ui/component/popup/Dialog.cpp
    src/ui/component/ai/AiTypes.h
    src/ui/component/ai/AiMarkdown.h
    src/ui/component/ai/AiMarkdown.cpp
    src/ui/component/ai/AiHistoryStore.h
    src/ui/component/ai/AiHistoryStore.cpp
    src/ui/component/ai/AiService.h
    src/ui/component/ai/AiService.cpp
    src/ui/component/ai/AiAssistantPanel.h
    src/ui/component/ai/AiAssistantPanel.cpp
    src/ui/component/icon/SvgIcon.h
    src/ui/component/icon/SvgIcon.cpp
    src/ui/component/container/Card.h
    src/ui/component/container/Card.cpp
    src/ui/component/button/IconButton.h
    src/ui/component/button/IconButton.cpp
    src/ui/component/button/DropdownButton.h
    src/ui/component/button/DropdownButton.cpp
    src/ui/component/icon/IconFactory.h
    src/ui/component/icon/IconFactory.cpp
    src/ui/component/tab/NavTabBar.h
    src/ui/component/tab/NavTabBar.cpp
    src/ui/component/container/RibbonPanel.h
    src/ui/component/container/RibbonPanel.cpp
    src/ui/component/widget/SearchBox.h
    src/ui/component/widget/SearchBox.cpp
    src/ui/component/widget/ShapePalette.h
    src/ui/component/widget/ShapePalette.cpp
    src/ui/component/window/FramelessWindow.h
    src/ui/component/window/FramelessWindow.cpp
    src/ui/component/container/CanvasBoard.h
    src/ui/component/container/CanvasBoard.cpp
    src/ui/component/tab/DocumentTabBar.h
    src/ui/component/tab/DocumentTabBar.cpp
    src/ui/component/popup/ColorPickerDialog.h
    src/ui/component/popup/ColorPickerDialog.cpp
    src/ui/component/editor/PropertyPanel.h
    src/ui/component/editor/PropertyPanel.cpp
    src/ui/component/editor/Canvas.h
    src/ui/component/editor/Canvas.cpp
    src/ui/view/HomePage.h
    src/ui/view/HomePage.cpp
    src/ui/view/LoginPage.h
    src/ui/view/LoginPage.cpp
    src/ui/view/MainWindow.h
    src/ui/view/MainWindow.cpp
    resources/resources.qrc
)

qt_add_executable(FGS
    MACOSX_BUNDLE
    ${FLOWGRAPH_SOURCES}
)

target_include_directories(FGS PRIVATE src)

target_link_libraries(FGS PRIVATE
    Qt6::Widgets
    Qt6::Gui
    Qt6::PrintSupport
    Qt6::Network
)
if(TARGET Qt6::Svg)
    target_link_libraries(FGS PRIVATE Qt6::Svg)
    target_compile_definitions(FGS PRIVATE FLOWGRAPH_HAS_QT_SVG=1)
endif()
if(WIN32)
    target_link_libraries(FGS PRIVATE dwmapi)
endif()

set_target_properties(FGS PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "FGS"
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.flowgraph"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_ICON_FILE "FGS.icns"
    WIN32_EXECUTABLE TRUE
)

if(APPLE)
    set(APP_ICON "${CMAKE_SOURCE_DIR}/resources/icons/app/FGS.icns")
    set_source_files_properties(${APP_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    target_sources(FGS PRIVATE ${APP_ICON}
        src/ui/component/window/MacWindowObserver.h
        src/ui/component/window/MacWindowObserver.mm)
    set_target_properties(FGS PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/cmake/Info.plist.in")
endif()

if(WIN32)
    target_sources(FGS PRIVATE resources/icons/app/FGS.rc)
    option(FLOWGRAPH_DEPLOY_QT "Windows 构建后自动运行 windeployqt，使 exe 可直接运行/调试" ON)
    if(FLOWGRAPH_DEPLOY_QT AND TARGET Qt6::windeployqt)
        add_custom_command(TARGET FGS POST_BUILD
            COMMAND Qt6::windeployqt --no-translations $<TARGET_FILE:FGS>
            COMMENT "windeployqt: 部署 Qt 运行库到 $<TARGET_FILE_DIR:FGS>"
        )
    endif()
endif()

if(MSVC)
    target_compile_options(FGS PRIVATE /utf-8)
endif()

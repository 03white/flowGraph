cmake_minimum_required(VERSION 3.19)

project(FlowGraph VERSION 1.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Gui PrintSupport)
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
    src/io/PdfExporter.h
    src/io/PdfExporter.cpp
    src/io/SvgExporter.h
    src/io/SvgExporter.cpp
    src/io/SvgImporter.h
    src/io/SvgImporter.cpp
    src/render/PageRenderer.h
    src/render/PageRenderer.cpp
    src/component/ContextMenu.h
    src/component/ContextMenu.cpp
    src/component/Dialog.h
    src/component/Dialog.cpp
    src/component/SvgIcon.h
    src/component/SvgIcon.cpp
    src/component/Card.h
    src/component/Card.cpp
    src/component/IconButton.h
    src/component/IconButton.cpp
    src/component/IconFactory.h
    src/component/IconFactory.cpp
    src/component/NavTabBar.h
    src/component/NavTabBar.cpp
    src/component/RibbonPanel.h
    src/component/RibbonPanel.cpp
    src/component/SearchBox.h
    src/component/SearchBox.cpp
    src/component/ShapePalette.h
    src/component/ShapePalette.cpp
    src/component/FramelessWindow.h
    src/component/FramelessWindow.cpp
    src/component/CanvasBoard.h
    src/component/CanvasBoard.cpp
    src/component/DocumentTabBar.h
    src/component/DocumentTabBar.cpp
    src/component/ColorPickerDialog.h
    src/component/ColorPickerDialog.cpp
    src/ui/PropertyPanel.h
    src/ui/PropertyPanel.cpp
    src/ui/Canvas.h
    src/ui/Canvas.cpp
    src/view/HomePage.h
    src/view/HomePage.cpp
    src/view/LoginPage.h
    src/view/LoginPage.cpp
    src/view/MainWindow.h
    src/view/MainWindow.cpp
    resources/resources.qrc
)

qt_add_executable(FlowGraph
    MACOSX_BUNDLE
    ${FLOWGRAPH_SOURCES}
)

target_include_directories(FlowGraph PRIVATE src)

target_link_libraries(FlowGraph PRIVATE
    Qt6::Widgets
    Qt6::Gui
    Qt6::PrintSupport
)
if(TARGET Qt6::Svg)
    target_link_libraries(FlowGraph PRIVATE Qt6::Svg)
    target_compile_definitions(FlowGraph PRIVATE FLOWGRAPH_HAS_QT_SVG=1)
endif()
if(WIN32)
    target_link_libraries(FlowGraph PRIVATE dwmapi)
endif()

set_target_properties(FlowGraph PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "FlowGraph"
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.flowgraph"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_ICON_FILE "FlowGraph.icns"
    WIN32_EXECUTABLE TRUE
)

if(APPLE)
    set(APP_ICON "${CMAKE_SOURCE_DIR}/resources/icons/app/FlowGraph.icns")
    set_source_files_properties(${APP_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    target_sources(FlowGraph PRIVATE ${APP_ICON})
    set_target_properties(FlowGraph PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/cmake/Info.plist.in")
endif()

if(WIN32)
    target_sources(FlowGraph PRIVATE resources/icons/app/FlowGraph.rc)
    option(FLOWGRAPH_DEPLOY_QT "Windows 构建后自动运行 windeployqt，使 exe 可直接运行/调试" ON)
    if(FLOWGRAPH_DEPLOY_QT AND TARGET Qt6::windeployqt)
        add_custom_command(TARGET FlowGraph POST_BUILD
            COMMAND Qt6::windeployqt --no-translations $<TARGET_FILE:FlowGraph>
            COMMENT "windeployqt: 部署 Qt 运行库到 $<TARGET_FILE_DIR:FlowGraph>"
        )
    endif()
endif()

if(MSVC)
    target_compile_options(FlowGraph PRIVATE /utf-8)
endif()

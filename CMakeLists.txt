cmake_minimum_required(VERSION 3.19)

project(FlowGraph VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 双平台 Universal 构建需要官方多架构 Qt；使用 Homebrew Qt 时请注释掉
# set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Gui PrintSupport)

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
    src/ui/Card.h
    src/ui/Card.cpp
    src/ui/IconButton.h
    src/ui/IconButton.cpp
    src/ui/IconFactory.h
    src/ui/IconFactory.cpp
    src/ui/NavTabBar.h
    src/ui/NavTabBar.cpp
    src/ui/RibbonPanel.h
    src/ui/RibbonPanel.cpp
    src/ui/SearchBox.h
    src/ui/SearchBox.cpp
    src/ui/ShapePalette.h
    src/ui/ShapePalette.cpp
    src/ui/FramelessWindow.h
    src/ui/FramelessWindow.cpp
    src/ui/CanvasBoard.h
    src/ui/CanvasBoard.cpp
    src/ui/ColorPickerDialog.h
    src/ui/ColorPickerDialog.cpp
    src/ui/PropertyPanel.h
    src/ui/PropertyPanel.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/Canvas.h
    src/ui/Canvas.cpp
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
endif()

if(MSVC)
    target_compile_options(FlowGraph PRIVATE /utf-8)
endif()

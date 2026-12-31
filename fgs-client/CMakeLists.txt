cmake_minimum_required(VERSION 3.19)

project(FGS VERSION 1.7.0 LANGUAGES CXX)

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

# ========== 核心库：领域模型、命令栈、IO、渲染（不依赖 Widgets / UI） ==========
file(GLOB_RECURSE FGS_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/command/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/command/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/io/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/io/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/render/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/render/*.h"
)

add_library(fgs-core STATIC ${FGS_CORE_SOURCES})
target_include_directories(fgs-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(fgs-core PUBLIC
    Qt6::Gui
    Qt6::PrintSupport
)
if(TARGET Qt6::Svg)
    target_link_libraries(fgs-core PUBLIC Qt6::Svg)
    target_compile_definitions(fgs-core PUBLIC FLOWGRAPH_HAS_QT_SVG=1)
endif()

# ========== 应用库：设置、存储、网络、服务、AI（不依赖 Widgets / UI） ==========
file(GLOB_RECURSE FGS_APP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app/ClientContext.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app/ClientContext.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app/controllers/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app/controllers/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/http/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/http/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/http/interceptors/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/http/interceptors/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/auth/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/auth/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/settings/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/settings/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/service/auth/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/service/auth/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/service/ai/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/service/ai/*.h"
)

add_library(fgs-app STATIC ${FGS_APP_SOURCES})
target_include_directories(fgs-app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(fgs-app PUBLIC
    fgs-core
    Qt6::Network
)

# ========== 桌面客户端可执行程序 ==========
file(GLOB_RECURSE FGS_UI_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.h"
)

set(FGS_EXEC_SOURCES
    src/main.cpp
    src/app/CliRunner.cpp
    src/app/CliRunner.h
    src/ui/theme/Theme.h
    ${FGS_UI_SOURCES}
    resources/resources.qrc
)

qt_add_executable(FGS
    MACOSX_BUNDLE
    ${FGS_EXEC_SOURCES}
)

target_include_directories(FGS PRIVATE src)

target_link_libraries(FGS PRIVATE
    fgs-app
    fgs-core
    Qt6::Widgets
    Qt6::Gui
    Qt6::PrintSupport
    Qt6::Network
)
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
    target_compile_options(fgs-core PRIVATE /utf-8)
    target_compile_options(fgs-app PRIVATE /utf-8)
    target_compile_options(FGS PRIVATE /utf-8)
endif()

# ========== 核心库独立测试目标 ==========
add_executable(fgs-tests
    src/tests/CoreSmokeTest.cpp
)
target_link_libraries(fgs-tests PRIVATE fgs-core Qt6::Core)

enable_testing()
add_test(NAME fgs-tests COMMAND fgs-tests)

# ========== 网络层与 AuthService 冒烟测试 ==========
add_executable(fgs-net-tests
    src/tests/NetSmokeTest.cpp
)
target_link_libraries(fgs-net-tests PRIVATE fgs-app Qt6::Core Qt6::Network)
add_test(NAME fgs-net-tests COMMAND fgs-net-tests)

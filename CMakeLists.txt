cmake_minimum_required(VERSION 3.21)
project(RXOptimizer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(RXOptimizer WIN32
    src/main.cpp
    src/MainWindow.h
    src/Widgets.h
    src/Theme.h
    src/Optimizer.h
    src/SystemMonitor.h
    src/Profiles.h
    src/Crosshair.h
    src/CrosshairPage.h
    src/Tweaks.h
    src/TweaksPage.h
    app.rc
)
set_target_properties(RXOptimizer PROPERTIES OUTPUT_NAME "2RXOptimizer")

target_compile_definitions(RXOptimizer PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

target_link_libraries(RXOptimizer PRIVATE
    Qt6::Widgets Qt6::Network
    iphlpapi pdh psapi advapi32 user32 shell32 ws2_32)

if(MSVC)
    # UTF-8 исходники (русские строки) + запрос прав администратора при запуске
    target_compile_options(RXOptimizer PRIVATE /utf-8)
    target_link_options(RXOptimizer PRIVATE
        "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()

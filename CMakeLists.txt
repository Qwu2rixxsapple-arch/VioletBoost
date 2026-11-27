cmake_minimum_required(VERSION 3.21)
project(VioletBoost LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(VioletBoost WIN32
    src/main.cpp
    src/MainWindow.h
    src/Optimizer.h
    src/SystemMonitor.h
    src/Theme.h
    src/Profiles.h
    app.rc
)

target_compile_definitions(VioletBoost PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

target_link_libraries(VioletBoost PRIVATE
    Qt6::Widgets Qt6::Network
    iphlpapi pdh psapi advapi32 user32 shell32 ws2_32)

if(MSVC)
    # UTF-8 исходники (русские строки) + запрос прав администратора при запуске
    target_compile_options(VioletBoost PRIVATE /utf-8)
    target_link_options(VioletBoost PRIVATE
        "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()

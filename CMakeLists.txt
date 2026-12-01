cmake_minimum_required(VERSION 3.16)
project(battery-monitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickControls2)

add_executable(battery-monitor
    src/main.cpp
    src/battery.cpp
    src/store.cpp
    src/collector.cpp
    src/demo.cpp
    src/backend.cpp
    src/chartitem.cpp
)

target_link_libraries(battery-monitor PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

qt_add_resources(battery-monitor "appqml"
    PREFIX "/qml"
    BASE "src"
    FILES
        src/Main.qml
        src/ChartCard.qml
        src/LegendItem.qml
)

# 数据保留在工作区 data/ 目录
target_compile_definitions(battery-monitor PRIVATE
    BM_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    BM_VERSION="2.0.0"
)

install(TARGETS battery-monitor RUNTIME DESTINATION bin)

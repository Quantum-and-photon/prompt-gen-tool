cmake_minimum_required(VERSION 3.20)
project(PromptGenTool VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt6 查找
find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui Svg Sql Network PrintSupport)

qt_standard_project_setup()

# 源文件收集
file(GLOB_RECURSE SOURCES
    "src/*.cpp"
    "main.cpp"
)

file(GLOB_RECURSE HEADERS
    "src/*.h"
)

# 资源
set(RESOURCES resources/resources.qrc)

qt_add_executable(PromptGenTool
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

target_link_libraries(PromptGenTool PRIVATE
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    Qt6::Svg
    Qt6::Sql
    Qt6::Network
    Qt6::PrintSupport
    Crypt32
)

target_include_directories(PromptGenTool PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Windows 部署
if(WIN32)
    set_target_properties(PromptGenTool PROPERTIES
        WIN32_EXECUTABLE TRUE
        OUTPUT_NAME "PromptGenTool"
    )
endif()

install(TARGETS PromptGenTool
    RUNTIME DESTINATION bin
)

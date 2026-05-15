cmake_minimum_required(VERSION 3.16)
project(multiseat_gui)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find Qt6
find_package(Qt6 COMPONENTS Widgets Gui Core REQUIRED)

# Define sources
file(GLOB_RECURSE SOURCES "*.cpp" "*.h")

add_executable(multiseat_gui WIN32 ${SOURCES})

# Explicitly add Qt include directories to ensure headers are found
target_include_directories(multiseat_gui PRIVATE 
    ${Qt6Widgets_INCLUDE_DIRS}
    ${Qt6Gui_INCLUDE_DIRS}
    ${Qt6Core_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/modules
)

# Link libraries
target_link_libraries(multiseat_gui 
    Qt6::Widgets 
    Qt6::Gui 
    Qt6::Core
    modules_lib
)

if(MSVC)
    target_compile_options(multiseat_gui PRIVATE /W4 /WX-)
endif()

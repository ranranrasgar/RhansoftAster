cmake_minimum_required(VERSION 3.20)
project(MultiseatProject VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Qt 6
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Includes
include_directories(
    ${CMAKE_SOURCE_DIR}/core
    ${CMAKE_SOURCE_DIR}/modules
)

# SQLite (External or use system if available)
# For this phase, we'll assume a local third_party or system sqlite3
# find_package(SQLite3 REQUIRED)

# Add Subdirectories
add_subdirectory(core)
add_subdirectory(modules)
add_subdirectory(apps/gui)
add_subdirectory(apps/service)
add_subdirectory(apps/emergency_stop)

cmake_minimum_required(VERSION 3.16)
project(multiseat_gui)

set(MULTISEAT_DIST_DIR "C:/multiseat_dist")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 COMPONENTS Widgets Gui Core REQUIRED)

file(GLOB_RECURSE SOURCES "*.cpp" "*.h")

add_executable(multiseat_gui WIN32 ${SOURCES})

target_include_directories(multiseat_gui PRIVATE 
    ${Qt6Widgets_INCLUDE_DIRS}
    ${Qt6Gui_INCLUDE_DIRS}
    ${Qt6Core_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/modules
)

target_link_libraries(multiseat_gui 
    Qt6::Widgets 
    Qt6::Gui 
    Qt6::Core
    modules_lib
)

add_dependencies(multiseat_gui multiseat_service multiseat_kill)

find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${Qt6_DIR}/../../../bin" "${Qt6_DIR}/../../bin")

if(MSVC)
    target_compile_options(multiseat_gui PRIVATE /W4 /WX-)
endif()

# 1) Bundle exes + Qt DLLs into build Release folder
add_custom_command(TARGET multiseat_gui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:multiseat_service> "$<TARGET_FILE_DIR:multiseat_gui>/multiseat_service.exe"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:multiseat_kill> "$<TARGET_FILE_DIR:multiseat_gui>/multiseat_kill.exe"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/logo-rhansoft.png" "$<TARGET_FILE_DIR:multiseat_gui>/logo-rhansoft.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/scripts/JALANKAN_RYZER.bat" "$<TARGET_FILE_DIR:multiseat_gui>/JALANKAN_RYZER.bat"
    COMMENT "Bundling binaries into Release folder"
)

if(WINDEPLOYQT_EXECUTABLE)
    add_custom_command(TARGET multiseat_gui POST_BUILD
        COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-compiler-runtime --no-translations "$<TARGET_FILE:multiseat_gui>"
        COMMENT "Deploying Qt runtime DLLs"
    )
endif()

# 2) Mirror entire Release folder to C:\multiseat_dist (folder jalan utama)
add_custom_command(TARGET multiseat_gui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${MULTISEAT_DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${MULTISEAT_DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_FILE_DIR:multiseat_gui>" "${MULTISEAT_DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/scripts/JALANKAN_RYZER.bat" "${MULTISEAT_DIST_DIR}/JALANKAN_RYZER.bat"
    COMMENT "Publishing full build to C:/multiseat_dist"
)

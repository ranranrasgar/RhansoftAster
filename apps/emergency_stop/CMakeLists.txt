cmake_minimum_required(VERSION 3.20)
project(multiseat_kill)

add_executable(multiseat_kill main.cpp)

# Output directory same as other apps for convenience
set_target_properties(multiseat_kill PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/apps/emergency_stop"
)

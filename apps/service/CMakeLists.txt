add_executable(multiseat_service main.cpp)
target_link_libraries(multiseat_service PRIVATE core_lib modules_lib)
target_include_directories(multiseat_service PRIVATE ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/modules)

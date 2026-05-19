add_executable(multiseat_service main.cpp)
target_link_libraries(multiseat_service PRIVATE core_lib modules_lib)
target_include_directories(multiseat_service PRIVATE ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/modules)

# Service exe ikut di-copy lewat target multiseat_gui POST_BUILD ke C:/multiseat_dist
if(MSVC)
    set_target_properties(multiseat_service PROPERTIES LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\"")
endif()

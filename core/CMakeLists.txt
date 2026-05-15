add_library(core_lib STATIC
    logging/Logger.cpp
    logging/Logger.h
    ipc/NamedPipe.cpp
    ipc/NamedPipe.h
    config/ConfigManager.cpp
    config/ConfigManager.h
    utils/LicensingManager.cpp
    utils/LicensingManager.h
    ../third_party/sqlite3.c
)

target_link_libraries(core_lib PUBLIC Qt6::Core)
target_include_directories(core_lib PUBLIC . ${CMAKE_SOURCE_DIR}/third_party)

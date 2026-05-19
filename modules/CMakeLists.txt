add_library(modules_lib STATIC
    monitor/MonitorManager.cpp
    monitor/MonitorManager.h
    input/InputManager.cpp
    input/InputManager.h
    input/InputRouter.cpp
    input/InputRouter.h
    cursor/CursorManager.cpp
    cursor/CursorManager.h
    session/SessionManager.cpp
    session/SessionManager.h
    session/SeatSessionManager.cpp
    session/SeatSessionManager.h
    session/DesktopManager.cpp
    session/DesktopManager.h
    audio/AudioManager.cpp
    audio/AudioManager.h
    performance/PerformanceManager.cpp
    performance/PerformanceManager.h
)

target_link_libraries(modules_lib PUBLIC core_lib User32.lib Gdi32.lib Ole32.lib)
target_include_directories(modules_lib PUBLIC .)

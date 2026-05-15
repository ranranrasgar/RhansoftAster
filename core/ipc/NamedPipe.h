#pragma once
#include <string>
#include <windows.h>
#include <functional>
#include <thread>
#include <atomic>

namespace multiseat::core {

class NamedPipe {
public:
    NamedPipe(const std::string& pipeName);
    ~NamedPipe();

    // Prevent copying
    NamedPipe(const NamedPipe&) = delete;
    NamedPipe& operator=(const NamedPipe&) = delete;

    // Server side
    bool createServer();
    void listen(std::function<void(const std::string&)> onMessage);
    void stop();

    // Client side
    bool connect();
    bool send(const std::string& message);

private:
    std::string m_pipePath;
    HANDLE m_hPipe = INVALID_HANDLE_VALUE;
    std::atomic<bool> m_running;
    std::thread m_listenThread;
};

} // namespace multiseat::core

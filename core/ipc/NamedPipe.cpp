#include "NamedPipe.h"
#include "../logging/Logger.h"
#include <vector>

namespace multiseat::core {

NamedPipe::NamedPipe(const std::string& pipeName) : m_running(false) {
    m_pipePath = "\\\\.\\pipe\\" + pipeName;
}

NamedPipe::~NamedPipe() {
    stop();
}

bool NamedPipe::createServer() {
    m_hPipe = CreateNamedPipeA(
        m_pipePath.c_str(),
        PIPE_ACCESS_DUPLEX,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        PIPE_UNLIMITED_INSTANCES,
        512, 512, 0, NULL
    );

    if (m_hPipe == INVALID_HANDLE_VALUE) {
        Logger::getInstance().error("Failed to create named pipe: " + std::to_string(GetLastError()));
        return false;
    }
    return true;
}

void NamedPipe::listen(std::function<void(const std::string&)> onMessage) {
    m_running = true;
    m_listenThread = std::thread([this, onMessage]() {
        while (m_running) {
            if (ConnectNamedPipe(m_hPipe, NULL) || GetLastError() == ERROR_PIPE_CONNECTED) {
                char buffer[512];
                DWORD bytesRead;
                if (ReadFile(m_hPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL)) {
                    buffer[bytesRead] = '\0';
                    onMessage(std::string(buffer));
                }
                DisconnectNamedPipe(m_hPipe);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });
}

void NamedPipe::stop() {
    m_running = false;
    if (m_listenThread.joinable()) {
        m_listenThread.join();
    }
    if (m_hPipe != INVALID_HANDLE_VALUE) {
        CloseHandle(m_hPipe);
        m_hPipe = INVALID_HANDLE_VALUE;
    }
}

bool NamedPipe::connect() {
    m_hPipe = CreateFileA(
        m_pipePath.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0, NULL, OPEN_EXISTING, 0, NULL
    );

    return (m_hPipe != INVALID_HANDLE_VALUE);
}

bool NamedPipe::send(const std::string& message) {
    if (m_hPipe == INVALID_HANDLE_VALUE) return false;

    DWORD bytesWritten;
    bool success = WriteFile(m_hPipe, message.c_str(), static_cast<DWORD>(message.length()), &bytesWritten, NULL);
    CloseHandle(m_hPipe);
    m_hPipe = INVALID_HANDLE_VALUE;
    return success;
}

} // namespace multiseat::core

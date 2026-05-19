#include "SeatSessionManager.h"
#include "../../core/logging/Logger.h"
#include <windows.h>
#include <fstream>
#include <sstream>

namespace multiseat::modules::session {

namespace {

std::wstring getSeatSessionsPath() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? exePath.substr(0, pos) + L"\\seat_sessions.json" : L"seat_sessions.json";
}

std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

} // namespace

SeatSessionManager& SeatSessionManager::getInstance() {
    static SeatSessionManager instance;
    return instance;
}

bool SeatSessionManager::validateWindowsCredentials(const std::wstring& username, const std::wstring& password) {
    if (username.empty() || password.empty()) return false;

    HANDLE hToken = nullptr;
    BOOL ok = LogonUserW(
        username.c_str(),
        L".",
        password.c_str(),
        LOGON32_LOGON_INTERACTIVE,
        LOGON32_PROVIDER_DEFAULT,
        &hToken
    );

    if (ok && hToken) {
        CloseHandle(hToken);
        multiseat::core::Logger::getInstance().info("Windows login OK for user: " + wideToUtf8(username));
        return true;
    }

    multiseat::core::Logger::getInstance().warning(
        "Windows login failed for user: " + wideToUtf8(username) + " err=" + std::to_string(GetLastError()));
    return false;
}

bool SeatSessionManager::setLoggedIn(int wsId, const std::wstring& username, bool loggedIn) {
    if (wsId < 1 || wsId > 4) return false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_seats[wsId - 1].username = username;
        m_seats[wsId - 1].loggedIn = loggedIn && !username.empty();
    }
    saveToDisk();
    return true;
}

bool SeatSessionManager::isLoggedIn(int wsId) const {
    if (wsId < 1 || wsId > 4) return false;
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_seats[wsId - 1].loggedIn;
}

std::wstring SeatSessionManager::getUsername(int wsId) const {
    if (wsId < 1 || wsId > 4) return L"";
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_seats[wsId - 1].loggedIn ? m_seats[wsId - 1].username : L"";
}

void SeatSessionManager::loadFromDisk() {
    std::wstring path = getSeatSessionsPath();
    std::ifstream file(path);
    if (!file.is_open()) return;

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    std::lock_guard<std::mutex> lock(m_mutex);
    for (int i = 1; i <= 4; ++i) {
        std::string key = "\"ws" + std::to_string(i) + "\":";
        size_t pos = content.find(key);
        if (pos == std::string::npos) continue;

        m_seats[i - 1].loggedIn = (content.find("\"loggedIn\":true", pos) != std::string::npos);

        size_t userPos = content.find("\"username\":\"", pos);
        if (userPos != std::string::npos && userPos < pos + 200) {
            userPos += 12;
            size_t userEnd = content.find("\"", userPos);
            if (userEnd != std::string::npos) {
                std::string u = content.substr(userPos, userEnd - userPos);
                m_seats[i - 1].username = std::wstring(u.begin(), u.end());
            }
        }
    }
}

void SeatSessionManager::saveToDisk() const {
    std::wstring path = getSeatSessionsPath();
    std::ofstream file(path, std::ios::trunc);
    if (!file.is_open()) return;

    file << "{\n";
    std::lock_guard<std::mutex> lock(m_mutex);
    for (int i = 0; i < 4; ++i) {
        file << "  \"ws" << (i + 1) << "\": {";
        file << "\"username\":\"" << wideToUtf8(m_seats[i].username) << "\",";
        file << "\"loggedIn\":" << (m_seats[i].loggedIn ? "true" : "false");
        file << "}";
        if (i < 3) file << ",";
        file << "\n";
    }
    file << "}\n";
}

} // namespace multiseat::modules::session

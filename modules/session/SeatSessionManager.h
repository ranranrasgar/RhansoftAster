#pragma once
#include <string>
#include <mutex>

namespace multiseat::modules::session {

// Status login per-workstation (ASTER-style: tiap seat = user Windows sendiri)
class SeatSessionManager {
public:
    static SeatSessionManager& getInstance();

    bool setLoggedIn(int wsId, const std::wstring& username, bool loggedIn);
    bool isLoggedIn(int wsId) const;
    std::wstring getUsername(int wsId) const;

    // Validasi kredensial Windows asli (LogonUserW)
    static bool validateWindowsCredentials(const std::wstring& username, const std::wstring& password);

    void loadFromDisk();
    void saveToDisk() const;

private:
    SeatSessionManager() = default;

    struct SeatState {
        std::wstring username;
        bool loggedIn = false;
    };

    mutable std::mutex m_mutex;
    SeatState m_seats[4];
};

} // namespace multiseat::modules::session

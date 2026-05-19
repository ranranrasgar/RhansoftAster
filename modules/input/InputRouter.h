#pragma once
#include <windows.h>
#include <map>
#include <functional>
#include <mutex>
#include <string>

namespace multiseat::modules::input {

enum class DeviceType {
    Keyboard,
    Mouse
};

struct InputEvent {
    HANDLE hDevice;
    DeviceType type;
    union {
        RAWKEYBOARD keyboard;
        RAWMOUSE mouse;
    } data;
};

class InputRouter {
public:
    static InputRouter& getInstance();

    // Mapping management (path-based for stable ASTER-style routing)
    void assignDevicePathToWorkstation(const std::wstring& devicePath, int workstationId);
    void assignDeviceToWorkstation(HANDLE hDevice, int workstationId);
    int getWorkstationId(HANDLE hDevice);

    // Event routing
    void handleRawInput(HRAWINPUT hRawInput);
    
    // Callback registration for workstation specific input
    using InputCallback = std::function<void(const InputEvent&, int workstationId)>;
    void setRoutingCallback(InputCallback callback);

private:
    InputRouter() = default;
    
    std::map<std::wstring, int> m_pathMap;
    std::map<HANDLE, int> m_deviceMap;
    std::mutex m_mutex;
    InputCallback m_callback;
};

} // namespace multiseat::modules::input

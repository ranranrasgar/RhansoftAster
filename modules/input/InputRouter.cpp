#include "InputRouter.h"
#include "../../core/logging/Logger.h"

namespace multiseat::modules::input {

InputRouter& InputRouter::getInstance() {
    static InputRouter instance;
    return instance;
}

void InputRouter::assignDeviceToWorkstation(HANDLE hDevice, int workstationId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_deviceMap[hDevice] = workstationId;
    multiseat::core::Logger::getInstance().info("Device assigned to Workstation " + std::to_string(workstationId));
}

int InputRouter::getWorkstationId(HANDLE hDevice) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_deviceMap.find(hDevice);
    return (it != m_deviceMap.end()) ? it->second : -1; // -1 means unassigned
}

void InputRouter::setRoutingCallback(InputCallback callback) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_callback = callback;
}

void InputRouter::handleRawInput(HRAWINPUT hRawInput) {
    UINT dwSize;
    GetRawInputData(hRawInput, RID_INPUT, NULL, &dwSize, sizeof(RAWINPUTHEADER));
    
    if (dwSize == 0) return;

    auto lpb = std::make_unique<BYTE[]>(dwSize);
    if (GetRawInputData(hRawInput, RID_INPUT, lpb.get(), &dwSize, sizeof(RAWINPUTHEADER)) != dwSize) {
        return;
    }

    RAWINPUT* raw = reinterpret_cast<RAWINPUT*>(lpb.get());
    InputEvent event;
    event.hDevice = raw->header.hDevice;
    
    int wsId = getWorkstationId(event.hDevice);

    if (raw->header.dwType == RIM_TYPEKEYBOARD) {
        event.type = DeviceType::Keyboard;
        event.data.keyboard = raw->data.keyboard;
        
        // Debug log for routing
        // multiseat::core::Logger::getInstance().debug("Keyboard input from WS " + std::to_string(wsId));
    } 
    else if (raw->header.dwType == RIM_TYPEMOUSE) {
        event.type = DeviceType::Mouse;
        event.data.mouse = raw->data.mouse;
    }

    // Dispatch to callback if registered
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_callback) {
        m_callback(event, wsId);
    }
}

} // namespace multiseat::modules::input

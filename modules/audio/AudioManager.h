#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <string>
#include <vector>
#include <map>
#include <wrl.h>

namespace multiseat::modules::audio {

using Microsoft::WRL::ComPtr;

struct AudioDeviceInfo {
    std::wstring id;
    std::wstring friendlyName;
    bool isDefault = false;
};

class AudioManager {
public:
    static std::vector<AudioDeviceInfo> enumerateRenderDevices();
    static std::vector<AudioDeviceInfo> enumerateCaptureDevices();
    
    // Assign a device to a workstation (for storage/config purposes)
    void assignDeviceToWorkstation(int wsId, const std::wstring& deviceId);
    std::wstring getAssignedAudioDevice(int wsId);
    
    // Routing
    static bool setProcessDefaultAudioDevice(DWORD processId, const std::wstring& deviceId);
    static AudioManager& getInstance();

private:
    AudioManager() = default;
    std::map<int, std::wstring> m_wsAudioMap;
};

} // namespace multiseat::modules::audio

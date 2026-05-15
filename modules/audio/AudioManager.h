#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <string>
#include <vector>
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
    void assignDeviceToWorkstation(const std::wstring& deviceId, int wsId);

private:
    AudioManager() = default;
};

} // namespace multiseat::modules::audio

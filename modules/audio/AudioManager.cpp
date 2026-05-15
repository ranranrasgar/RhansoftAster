#include "AudioManager.h"
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>

namespace multiseat::modules::audio {

std::vector<AudioDeviceInfo> AudioManager::enumerateRenderDevices() {
    std::vector<AudioDeviceInfo> devices;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IMMDeviceEnumerator* pEnumerator = NULL;
    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
    if (FAILED(hr)) return devices;

    IMMDeviceCollection* pCollection = NULL;
    // eRender for Speakers, eCapture for Microphones
    hr = pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCollection);
    if (SUCCEEDED(hr)) {
        UINT count;
        pCollection->GetCount(&count);
        for (UINT i = 0; i < count; i++) {
            IMMDevice* pDevice = NULL;
            pCollection->Item(i, &pDevice);
            if (pDevice) {
                LPWSTR pwszID = NULL;
                pDevice->GetId(&pwszID);
                IPropertyStore* pProps = NULL;
                pDevice->OpenPropertyStore(STGM_READ, &pProps);
                PROPVARIANT varName;
                PropVariantInit(&varName);
                pProps->GetValue(PKEY_Device_FriendlyName, &varName);
                AudioDeviceInfo info;
                info.id = pwszID;
                info.friendlyName = varName.pwszVal ? varName.pwszVal : L"Unknown Output";
                info.isDefault = false; // Simplified
                devices.push_back(info);
                PropVariantClear(&varName);
                CoTaskMemFree(pwszID);
                pProps->Release();
                pDevice->Release();
            }
        }
        pCollection->Release();
    }
    pEnumerator->Release();
    return devices;
}

// NEW: Enumerate Microphones
std::vector<AudioDeviceInfo> AudioManager::enumerateCaptureDevices() {
    std::vector<AudioDeviceInfo> devices;
    IMMDeviceEnumerator* pEnumerator = NULL;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
    if (!pEnumerator) return devices;

    IMMDeviceCollection* pCollection = NULL;
    pEnumerator->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &pCollection);
    if (pCollection) {
        UINT count;
        pCollection->GetCount(&count);
        for (UINT i = 0; i < count; i++) {
            IMMDevice* pDevice = NULL;
            pCollection->Item(i, &pDevice);
            LPWSTR id = NULL;
            pDevice->GetId(&id);
            IPropertyStore* pProps = NULL;
            pDevice->OpenPropertyStore(STGM_READ, &pProps);
            PROPVARIANT name;
            PropVariantInit(&name);
            pProps->GetValue(PKEY_Device_FriendlyName, &name);
            
            AudioDeviceInfo info;
            info.id = id;
            info.friendlyName = name.pwszVal ? name.pwszVal : L"Mic Device";
            devices.push_back(info);

            PropVariantClear(&name);
            CoTaskMemFree(id);
            pProps->Release();
            pDevice->Release();
        }
        pCollection->Release();
    }
    pEnumerator->Release();
    return devices;
}

void AudioManager::assignDeviceToWorkstation(const std::wstring& deviceId, int wsId) {}

} // namespace multiseat::modules::audio

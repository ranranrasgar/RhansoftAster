#include "AudioManager.h"
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <iostream>

namespace multiseat::modules::audio {

std::vector<AudioDeviceInfo> AudioManager::enumerateRenderDevices() {
    std::vector<AudioDeviceInfo> devices;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IMMDeviceEnumerator* pEnumerator = NULL;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
    if (FAILED(hr)) return devices;

    IMMDeviceCollection* pCollection = NULL;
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

void AudioManager::assignDeviceToWorkstation(int wsId, const std::wstring& deviceId) {
    m_wsAudioMap[wsId] = deviceId;
}

std::wstring AudioManager::getAssignedAudioDevice(int wsId) {
    auto it = m_wsAudioMap.find(wsId);
    if (it != m_wsAudioMap.end()) return it->second;
    return L"";
}

AudioManager& AudioManager::getInstance() {
    static AudioManager instance;
    return instance;
}

// Internal COM Interfaces for Audio Redirection
MIDL_INTERFACE("f8679f50-ad80-4d46-a293-6e9ef1e24b9c")
IAudioPolicyConfigFactory : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE CreatePolicyConfig(REFIID riid, void **ppv) = 0;
};

MIDL_INTERFACE("ab413735-519b-449d-bb8e-b539c368623b")
IAudioPolicyConfig : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE GetPersistedDefaultAudioEndpoint(PCWSTR, ERole, PWSTR*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPersistedDefaultAudioEndpoint(PCWSTR appPath, ERole role, PCWSTR endpointId) = 0;
    virtual HRESULT STDMETHODCALLTYPE ClearPersistedDefaultAudioEndpoint(PCWSTR, ERole) = 0;
};

bool AudioManager::setProcessDefaultAudioDevice(DWORD processId, const std::wstring& deviceId) {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!hProcess) return false;

    wchar_t exePath[MAX_PATH];
    DWORD size = MAX_PATH;
    if (!QueryFullProcessImageNameW(hProcess, 0, exePath, &size)) {
        CloseHandle(hProcess);
        return false;
    }
    CloseHandle(hProcess);

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    
    ComPtr<IAudioPolicyConfigFactory> pFactory;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IAudioPolicyConfigFactory), (void**)&pFactory);
    if (FAILED(hr)) return false;

    ComPtr<IAudioPolicyConfig> pConfig;
    hr = pFactory->CreatePolicyConfig(__uuidof(IAudioPolicyConfig), (void**)&pConfig);
    if (FAILED(hr)) return false;

    pConfig->SetPersistedDefaultAudioEndpoint(exePath, eMultimedia, deviceId.c_str());
    pConfig->SetPersistedDefaultAudioEndpoint(exePath, eConsole, deviceId.c_str());

    return true;
}

} // namespace multiseat::modules::audio

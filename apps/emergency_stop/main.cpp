#include <windows.h>
#include <iostream>
#include <string>
#include <vector>

void KillProcess(const std::wstring& processName) {
    std::wstring command = L"taskkill /F /IM " + processName + L" /T";
    std::wcout << L"Attempting to kill " << processName << L"..." << std::endl;
    
    // Using _wsystem or ShellExecute
    int ret = _wsystem(command.c_str());
    if (ret == 0) {
        std::wcout << L"Successfully terminated " << processName << std::endl;
    } else {
        std::wcout << L"Process " << processName << L" was not running or could not be terminated." << std::endl;
    }
}

int main() {
    SetConsoleTitleW(L"RyzeR Emergency Stop");
    
    std::wcout << L"========================================" << std::endl;
    std::wcout << L"      RYZER EMERGENCY STOP TOOL         " << std::endl;
    std::wcout << L"========================================" << std::endl;
    std::wcout << L"Stopping all RyzeR processes..." << std::endl;
    std::wcout << std::endl;

    // Kill Service
    KillProcess(L"multiseat_service.exe");
    
    // Kill GUI
    KillProcess(L"multiseat_gui.exe");

    std::wcout << std::endl;
    std::wcout << L"All hooks and services should be cleared." << std::endl;
    std::wcout << L"You can now restart RyzeR safely." << std::endl;
    std::wcout << std::endl;
    std::wcout << L"Closing in 3 seconds..." << std::endl;
    
    Sleep(3000);
    return 0;
}

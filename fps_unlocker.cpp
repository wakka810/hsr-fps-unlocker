#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <iostream>
#include <string>
#include <vector>

static const std::vector<std::wstring> kGamePaths = {
    L"C:\\Program Files\\HoYoPlay\\games\\Star Rail Games\\StarRail.exe",
	L"C:\Program Files\\Epic Games\\HonkaiStarRail\\games\\Star Rail Games\\StarRail.exe",
};

static const wchar_t* kModuleName  = L"UnityPlayer.dll";
static const uintptr_t kOffset      = 0x1D6B850;
static const uint32_t  kPatchValue  = 0xFFFFFFFFu;

uintptr_t GetModuleBase(DWORD pid, const wchar_t* name) {
    if (pid == 0) return 0;
    MODULEENTRY32W m = { sizeof(m) };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    for (BOOL ok = Module32FirstW(snap, &m); ok; ok = Module32NextW(snap, &m)) {
        if (wcscmp(m.szModule, name) == 0) {
            CloseHandle(snap);
            return (uintptr_t)m.modBaseAddr;
        }
    }
    CloseHandle(snap);
    return 0;
}

bool ApplyPatch(HANDLE hProcess, LPVOID address) {
    DWORD oldProtect;
    if (!VirtualProtectEx(hProcess, address, sizeof(kPatchValue), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    if (!WriteProcessMemory(hProcess, address, &kPatchValue, sizeof(kPatchValue), nullptr)) {
        return false;
    }
    VirtualProtectEx(hProcess, address, sizeof(kPatchValue), oldProtect, &oldProtect);
    return true;
}

int wmain(int argc, wchar_t* argv[]) {
    std::wstring gamePath;

    if (argc > 1) {
        gamePath = argv[1];
    } else {
        for (const auto& path : kGamePaths) {
            if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
                gamePath = path;
                break;
            }
        }
    }

    if (gamePath.empty()) {
        std::wcerr << L"Error: Failed to start StarRail.exe.\n";
        system("pause");
        return 1;
    }

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(gamePath.c_str(), NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        std::wcerr << L"Error: Failed to start StarRail.exe.\n";
        system("pause");
        return 1;
    }

    std::wcout << L"StarRail.exe started (PID: " << pi.dwProcessId << L")...\n";
    std::wcout << L"Waiting for " << kModuleName << L" to be loaded...\n";
    uintptr_t base = 0;
    while (base == 0) {
        base = GetModuleBase(pi.dwProcessId, kModuleName);
        Sleep(500);
    }
    
    LPVOID patchAddress = (LPVOID)(base + kOffset);
    ApplyPatch(pi.hProcess, patchAddress);
    uint32_t currentValue = 0;
    while (true) {
        ReadProcessMemory(pi.hProcess, patchAddress, &currentValue, sizeof(currentValue), nullptr);
        if (currentValue != kPatchValue) {
            ApplyPatch(pi.hProcess, patchAddress);
            std::wcout << L"Patch applied successfully\n";
            break;
        }
        
        DWORD exitCode;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        if (exitCode != STILL_ACTIVE) {
            break;
        }
        Sleep(500);
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return 0;
}

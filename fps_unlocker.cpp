#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <iostream>

static const wchar_t* kProcessName = L"StarRail.exe";
static const wchar_t* kModuleName  = L"UnityPlayer.dll";
static const uintptr_t kOffset      = 0x1D6B850;
static const uint32_t  kPatchValue  = 0xFFFFFFFFu;

DWORD FindProcessId(const wchar_t* name) {
    PROCESSENTRY32W e = { sizeof(e) };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) {
        if (wcscmp(e.szExeFile, name) == 0) {
            CloseHandle(snap);
            return e.th32ProcessID;
        }
    }
    CloseHandle(snap);
    return 0;
}

uintptr_t GetModuleBase(DWORD pid, const wchar_t* name) {
    MODULEENTRY32W m = { sizeof(m) };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32, pid);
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

int wmain() {
    DWORD pid = FindProcessId(kProcessName);
    if (!pid) {
        std::wcerr << L"Error: StarRail.exe is not running\n";
        return 1;
    }

    HANDLE h = OpenProcess(PROCESS_VM_OPERATION|PROCESS_VM_WRITE, FALSE, pid);

    uintptr_t base = GetModuleBase(pid, kModuleName);
    if (!base) {
        std::wcerr << L"Error: UnityPlayer.dll not found\n";
        return 1;
    }

    LPVOID addr = (LPVOID)(base + kOffset);
    DWORD old;
    VirtualProtectEx(h, addr, sizeof(kPatchValue), PAGE_EXECUTE_READWRITE, &old);
    WriteProcessMemory(h, addr, &kPatchValue, sizeof(kPatchValue), nullptr);
    VirtualProtectEx(h, addr, sizeof(kPatchValue), old, &old);

    CloseHandle(h);
    std::wcout << L"Patch applied successfully\n";
    return 0;
}

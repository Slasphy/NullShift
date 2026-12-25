#pragma once
#include <windows.h>
#include <TlHelp32.h>
#include <string>
#include <vector>
#include <iostream>

struct ModuleRegion {
    std::string name;
    uintptr_t base = 0;
    size_t size = 0;
};

class Memory {
private:
    DWORD processId = 0;
    HANDLE processHandle = nullptr;

    static HANDLE OpenProcessBestEffort(DWORD pid) {

        HANDLE h = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        if (h) return h;

        h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION | 0x0800, FALSE, pid);
        if (h) return h;

        h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (h) return h;

        h = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (h) return h;

        return OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    }

public:
    Memory(const std::wstring& processName) {
        if (processName.empty()) return;

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(PROCESSENTRY32W);
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) return;

        if (Process32FirstW(snapshot, &entry)) {
            do {
                if (_wcsicmp(entry.szExeFile, processName.c_str()) == 0) {
                    processId = entry.th32ProcessID;
                    processHandle = OpenProcessBestEffort(processId);
                    break;
                }
            } while (Process32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }

    ~Memory() {
        if (processHandle) {
            CloseHandle(processHandle);
            processHandle = nullptr;
        }
    }

    Memory(const Memory&) = delete;
    Memory& operator=(const Memory&) = delete;

    DWORD GetProcessId() const { return processId; }
    HANDLE GetHandle() const { return processHandle; }
    bool IsValid() const { return processHandle != nullptr; }

    uintptr_t GetModuleAddress(const std::wstring& moduleName) const {
        if (processId == 0 || moduleName.empty()) return 0;

        MODULEENTRY32W entry{};
        entry.dwSize = sizeof(MODULEENTRY32W);
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);
        if (snapshot == INVALID_HANDLE_VALUE) return 0;

        uintptr_t moduleBase = 0;
        if (Module32FirstW(snapshot, &entry)) {
            do {
                if (_wcsicmp(entry.szModule, moduleName.c_str()) == 0) {
                    moduleBase = reinterpret_cast<uintptr_t>(entry.modBaseAddr);
                    break;
                }
            } while (Module32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
        return moduleBase;
    }

    std::vector<ModuleRegion> GetModules() const {
        std::vector<ModuleRegion> mods;
        if (processId == 0) return mods;

        MODULEENTRY32W entry{};
        entry.dwSize = sizeof(MODULEENTRY32W);
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);
        if (snapshot == INVALID_HANDLE_VALUE) return mods;

        if (Module32FirstW(snapshot, &entry)) {
            do {
                ModuleRegion m;
                m.base = reinterpret_cast<uintptr_t>(entry.modBaseAddr);
                m.size = static_cast<size_t>(entry.modBaseSize);
                int len = WideCharToMultiByte(CP_UTF8, 0, entry.szModule, -1, nullptr, 0, nullptr, nullptr);
                if (len > 1) {
                    m.name.resize(len - 1);
                    WideCharToMultiByte(CP_UTF8, 0, entry.szModule, -1, &m.name[0], len, nullptr, nullptr);
                }
                mods.push_back(std::move(m));
            } while (Module32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
        return mods;
    }

    template <typename T>
    T Read(uintptr_t address) const {
        T value{};
        if (!processHandle || address == 0) return value;
        if (!ReadProcessMemory(processHandle, reinterpret_cast<LPCVOID>(address), &value, sizeof(T), nullptr)) {
            return T{};
        }
        return value;
    }

    template <typename T>
    bool Write(uintptr_t address, T value) const {
        if (!processHandle || address == 0) return false;
        return WriteProcessMemory(processHandle, reinterpret_cast<LPVOID>(address), &value, sizeof(T), nullptr) != FALSE;
    }

    bool ReadArray(uintptr_t address, void* buffer, size_t size) const {
        if (!processHandle || address == 0 || !buffer || size == 0) return false;
        return ReadProcessMemory(processHandle, reinterpret_cast<LPCVOID>(address), buffer, size, nullptr) != FALSE;
    }
};

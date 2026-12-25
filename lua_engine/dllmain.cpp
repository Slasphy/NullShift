#include "pch.h"
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <cctype>
#include <psapi.h>

#pragma comment(lib, "psapi.lib")

struct LuauOffsets {
    uintptr_t luau_State = 0;
    uintptr_t luau_load = 0;
    uintptr_t task_spawn = 0;
} currentOffsets;

uintptr_t FindPattern(const char* moduleName, const char* pattern) {
    if (!pattern || *pattern == '\0') return 0;

    HMODULE hModule = GetModuleHandleA(moduleName);
    if (!hModule) return 0;

    MODULEINFO moduleInfo{};
    if (!GetModuleInformation(GetCurrentProcess(), hModule, &moduleInfo, sizeof(MODULEINFO))) {
        return 0;
    }

    uintptr_t baseAddress = reinterpret_cast<uintptr_t>(moduleInfo.lpBaseOfDll);
    size_t moduleSize = static_cast<size_t>(moduleInfo.SizeOfImage);

    std::vector<int> patternBytes;
    const char* start = pattern;
    const char* end = pattern + strlen(pattern);

    for (const char* current = start; current < end; ++current) {
        if (*current == '?') {
            patternBytes.push_back(-1);
            if ((current + 1) < end && *(current + 1) == '?') current++;
        }
        else if (std::isxdigit(static_cast<unsigned char>(*current))) {
            patternBytes.push_back(static_cast<int>(strtol(current, nullptr, 16)));
            while (current < end && std::isxdigit(static_cast<unsigned char>(*current))) current++;
            current--;
        }
    }

    size_t patternSize = patternBytes.size();
    if (patternSize == 0 || moduleSize < patternSize) return 0;

    const unsigned char* basePtr = reinterpret_cast<const unsigned char*>(baseAddress);
    for (size_t i = 0; i <= moduleSize - patternSize; ++i) {
        bool found = true;
        for (size_t j = 0; j < patternSize; ++j) {
            if (patternBytes[j] != -1 && patternBytes[j] != basePtr[i + j]) {
                found = false;
                break;
            }
        }
        if (found) {
            return baseAddress + i;
        }
    }
    return 0;
}

void InitializeOffsets() {
    currentOffsets.luau_load = FindPattern(nullptr, "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B DA 48 8B F9");
    currentOffsets.task_spawn = FindPattern(nullptr, "48 8B C4 48 89 58 10 48 89 68 18 48 89 70 20 57 41 56 41 57 48 83 EC 30");

    if (currentOffsets.luau_load != 0) {
        MessageBoxA(NULL, "Fonksiyonlar dinamik olarak bulundu!", "PATTERN SCANNER - BASARILI", MB_OK);
    }
    else {
        MessageBoxA(NULL, "Imzalar eslesmedi. Pattern'leri guncelle!", "PATTERN SCANNER - HATA", MB_OK | MB_ICONERROR);
    }
}

void ExecuteScript(const std::string& script) {
    MessageBoxA(NULL, script.c_str(), "LUA ENGINE - SCRIPT BANA ULASTI!", MB_OK | MB_ICONINFORMATION);
}

DWORD WINAPI PipeListener(LPVOID ) {
    InitializeOffsets();

    LPCWSTR pipeName = L"\\\\.\\pipe\\EverythingLuaPipe";
    SECURITY_DESCRIPTOR sd{};
    InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE);

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.lpSecurityDescriptor = &sd;
    sa.bInheritHandle = FALSE;

    std::vector<char> buffer(1024 * 64);

    while (true) {
        HANDLE hPipe = CreateNamedPipeW(
            pipeName,
            PIPE_ACCESS_INBOUND,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            0,
            static_cast<DWORD>(buffer.size()),
            0,
            &sa
        );

        if (hPipe == INVALID_HANDLE_VALUE) {
            Sleep(200);
            continue;
        }

        BOOL connected = ConnectNamedPipe(hPipe, NULL) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
        if (connected) {
            std::string incomingData;
            DWORD bytesRead = 0;
            while (ReadFile(hPipe, buffer.data(), static_cast<DWORD>(buffer.size()) - 1, &bytesRead, NULL) && bytesRead > 0) {
                incomingData.append(buffer.data(), bytesRead);
            }

            while (!incomingData.empty() && incomingData.back() == '\0') {
                incomingData.pop_back();
            }

            if (!incomingData.empty()) {
                ExecuteScript(incomingData);
            }
        }

        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }

    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID ) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, PipeListener, nullptr, 0, nullptr);
        if (hThread) {
            CloseHandle(hThread);
        }
    }
    return TRUE;
}

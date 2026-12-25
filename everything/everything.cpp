#include <iostream>
#include <windows.h>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <memory>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <string>
#include <sstream>
#include <map>

#include "Memory.h"
#include <lua.hpp>
#pragma comment(lib, "WinDivert.lib")
#include "windivert.h"
#include <queue>
#include <random>
#include <TlHelp32.h>
#include <fstream>

void LogToUI(const std::string& msg);

namespace Config {
    std::atomic<bool> isRunning{ true };

    std::wstring targetProcess = L"";
    std::wstring targetModule = L"";

    std::atomic<bool> godMode{ false };
    std::atomic<uintptr_t> addrGodHealth{ 0 };
    std::atomic<int> godHealthValue{ 100 };

    std::atomic<bool> autoClick{ false };
    std::atomic<int> clickInterval{ 100 };
    std::atomic<bool> holdLeft{ false };
    std::atomic<bool> holdRight{ false };
}

std::thread luaThread;
std::mutex luaMutex;
std::atomic<bool> isLuaRunning{ false };

std::shared_ptr<Memory> g_mem;
std::mutex g_memLock;
std::atomic<uintptr_t> clientBase{ 0 };
std::vector<uintptr_t> pawnList;
std::mutex pawnLock;

struct LockedMemEntry {
    std::string addrStr;
    std::string type;
    std::string valStr;
};
std::map<std::string, LockedMemEntry> g_lockedEntries;
std::mutex g_lockedMutex;

bool SafeStod(const std::string& s, double& out) {
    try {
        std::string normalized = s;
        std::replace(normalized.begin(), normalized.end(), ',', '.');
        size_t pos = 0;
        double val = std::stod(normalized, &pos);
        out = val;
        return pos > 0;
    }
    catch (...) {
        return false;
    }
}

std::shared_ptr<Memory> GetMem() {
    std::lock_guard<std::mutex> lock(g_memLock);
    return g_mem;
}

void SetMem(std::shared_ptr<Memory> newMem) {
    std::lock_guard<std::mutex> lock(g_memLock);
    g_mem = std::move(newMem);
}

bool SafeStoi(const std::string& s, int& out) {
    try {
        size_t pos = 0;
        int val = std::stoi(s, &pos);
        out = val;
        return pos > 0;
    }
    catch (...) {
        return false;
    }
}

bool SafeStof(const std::string& s, float& out) {
    try {
        std::string normalized = s;
        std::replace(normalized.begin(), normalized.end(), ',', '.');
        size_t pos = 0;
        float val = std::stof(normalized, &pos);
        out = val;
        return pos > 0;
    }
    catch (...) {
        return false;
    }
}

struct Vector3 { float x, y, z; };
std::map<std::string, Vector3> savedCoords;

uintptr_t ParseHex(const std::string& hexStr) {
    std::string s = hexStr;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s = s.substr(2);
    if (s.empty()) return 0;
    try { return std::stoull(s, nullptr, 16); }
    catch (...) { return 0; }
}

DWORD GetTargetProcessId(const std::wstring& processName) {
    DWORD pid = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32W);
        if (Process32FirstW(snapshot, &pe32)) {
            do {
                if (processName == pe32.szExeFile) {
                    pid = pe32.th32ProcessID;
                    break;
                }
            } while (Process32NextW(snapshot, &pe32));
        }
        CloseHandle(snapshot);
    }
    return pid;
}

bool SendScriptToLuaDll(const std::string& scriptContent) {
    HANDLE hPipe;

    hPipe = CreateFile(TEXT("\\\\.\\pipe\\EverythingLuaPipe"), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);

    if (hPipe != INVALID_HANDLE_VALUE) {
        DWORD dwWritten;
        WriteFile(hPipe, scriptContent.c_str(), (DWORD)scriptContent.length() + 1, &dwWritten, NULL);
        CloseHandle(hPipe);
        return true;
    }
    return false;
}

std::vector<std::string> SplitStr(const std::string& s, char delim) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delim)) {
        tokens.push_back(token);
    }
    return tokens;
}

void LogToUI(const std::string& msg) {

    for (int i = 0; i < 10; ++i) {
        HANDLE hPipe = CreateFile(TEXT("\\\\.\\pipe\\LogPipe"), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (hPipe != INVALID_HANDLE_VALUE) {
            DWORD dwWritten;
            WriteFile(hPipe, msg.c_str(), (DWORD)msg.length(), &dwWritten, NULL);
            CloseHandle(hPipe);
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

struct PacketTask {
    std::vector<uint8_t> data;
    WINDIVERT_ADDRESS addr;
    long long sendTime;
    bool operator>(const PacketTask& other) const { return sendTime > other.sendTime; }
};

class NetworkSimulator {
private:
    std::atomic<HANDLE> divertHandle;
    std::thread recvThread;
    std::thread sendThread;
    std::atomic<bool> isRunning;
    std::atomic<bool> isFlushing;
    std::mutex queueMutex;
    std::priority_queue<PacketTask, std::vector<PacketTask>, std::greater<PacketTask>> packetQueue;
    std::mt19937 rng;

    long long GetTimeMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

public:
    std::string targetIP = "ALL";
    int directionMode = 1;
    std::atomic<int> currentLatency{ 0 };
    std::atomic<int> currentJitter{ 0 };
    std::atomic<int> currentLoss{ 0 };

    NetworkSimulator() : divertHandle(INVALID_HANDLE_VALUE), isRunning(false), isFlushing(false) {
        rng.seed(std::random_device()());
    }

    ~NetworkSimulator() { Stop(); }

    bool Start() {
        if (isRunning.load()) return false;

        std::string filter = "ip and (tcp or udp or icmp)";
        if (directionMode == 1) filter = "outbound and " + filter;
        else if (directionMode == 2) filter = "inbound and " + filter;

        if (targetIP != "ALL" && !targetIP.empty()) {
            filter = "(" + filter + ") and (ip.DstAddr == " + targetIP + " or ip.SrcAddr == " + targetIP + ")";
        }

        HANDLE h = WinDivertOpen(filter.c_str(), WINDIVERT_LAYER_NETWORK, 0, 0);
        if (h == INVALID_HANDLE_VALUE) {
            LogToUI("[HATA] WinDivert baslatilamadi!");
            return false;
        }

        divertHandle.store(h);
        isRunning.store(true);
        isFlushing.store(false);

        recvThread = std::thread(&NetworkSimulator::WorkerReceive, this);
        sendThread = std::thread(&NetworkSimulator::WorkerSend, this);
        return true;
    }

    void Stop() {
        if (!isRunning.exchange(false)) return;
        isFlushing.store(true);

        if (sendThread.joinable()) sendThread.join();

        HANDLE hToClose = divertHandle.exchange(INVALID_HANDLE_VALUE);
        if (hToClose != INVALID_HANDLE_VALUE) {
            WinDivertClose(hToClose);
        }

        if (recvThread.joinable()) recvThread.join();

        {
            std::lock_guard<std::mutex> lock(queueMutex);
            while (!packetQueue.empty()) packetQueue.pop();
        }

        LogToUI("[C++] Lag motoru TAMAMEN kapandi. Internet normale dondu.");
    }

private:
    void WorkerReceive() {
        std::vector<uint8_t> packetBuffer(WINDIVERT_MTU_MAX);
        UINT packetLen;
        WINDIVERT_ADDRESS addr = {};

        while (isRunning.load()) {
            HANDLE h = divertHandle.load();
            if (h == INVALID_HANDLE_VALUE) break;

            if (!WinDivertRecv(h, packetBuffer.data(), (UINT)packetBuffer.size(), &packetLen, &addr)) {
                break;
            }

            if (isFlushing.load()) {
                continue;
            }

            int loss = currentLoss.load();
            if (loss > 0) {
                std::uniform_int_distribution<int> dist(1, 100);
                if (dist(rng) <= loss) continue;
            }

            int lat = currentLatency.load();
            int jit = currentJitter.load();
            if (jit > 0) {
                std::uniform_int_distribution<int> distJitter(-jit, jit);
                lat += distJitter(rng);
            }
            if (lat < 0) lat = 0;

            PacketTask task;
            task.data.assign(packetBuffer.data(), packetBuffer.data() + packetLen);
            task.addr = addr;
            task.sendTime = GetTimeMs() + lat;

            {
                std::lock_guard<std::mutex> lock(queueMutex);
                packetQueue.push(std::move(task));
            }
        }
    }

    void WorkerSend() {
        UINT sendLen;
        while (isRunning.load()) {
            if (isFlushing.load()) break;

            std::vector<PacketTask> ready;
            long long now = GetTimeMs();

            {
                std::lock_guard<std::mutex> lock(queueMutex);
                while (!packetQueue.empty() && packetQueue.top().sendTime <= now) {
                    ready.push_back(packetQueue.top());
                    packetQueue.pop();
                }
            }

            HANDLE h = divertHandle.load();
            for (const auto& task : ready) {
                if (h != INVALID_HANDLE_VALUE && !isFlushing.load() && isRunning.load()) {
                    WinDivertSend(h, (PVOID)task.data.data(), (UINT)task.data.size(), &sendLen, (PWINDIVERT_ADDRESS)&task.addr);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
};

NetworkSimulator g_NetSim;

struct ScopedProcessPause {
    HANDLE hProc = nullptr;
    using NtSuspendFn = LONG(NTAPI*)(HANDLE);
    using NtResumeFn = LONG(NTAPI*)(HANDLE);
    NtResumeFn resumeFn = nullptr;

    ScopedProcessPause(HANDLE h, bool enable) {
        if (!enable || !h) return;
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll) return;
        auto suspendFn = reinterpret_cast<NtSuspendFn>(GetProcAddress(ntdll, "NtSuspendProcess"));
        resumeFn = reinterpret_cast<NtResumeFn>(GetProcAddress(ntdll, "NtResumeProcess"));
        if (suspendFn && resumeFn) {
            hProc = h;
            suspendFn(hProc);
        }
    }
    ~ScopedProcessPause() {
        if (hProc && resumeFn) {
            resumeFn(hProc);
        }
    }
};

class MemoryScanner {
public:
    enum class ValueType : uint8_t { Byte1 = 0, Byte2 = 1, Byte4 = 2, Byte8 = 3, Float = 4, Double = 5, String = 6, ByteArray = 7, All = 8 };
    enum class RegionPref : int { DontCare = 0, Exclude = 1, Include = 2 };
    enum class RoundingType : int { Rounded = 0, Extreme = 1, Truncated = 2 };
    enum class FastScanMethod : int { Aligned = 0, LastDigits = 1 };

    struct ScanOptions {
        ValueType type = ValueType::Byte4;
        std::string mode = "EXACT";
        std::string valStr = "";
        std::string val2Str = "";
        bool isHex = false;
        bool isNot = false;
        RoundingType rounding = RoundingType::Rounded;
        bool caseSensitive = false;
        bool utf16 = false;
        uintptr_t startAddr = 0;
        uintptr_t stopAddr = 0x00007FFFFFFFFFFFULL;
        RegionPref prefWritable = RegionPref::Include;
        RegionPref prefExecutable = RegionPref::DontCare;
        RegionPref prefCopyOnWrite = RegionPref::Exclude;
        bool scanPrivate = true;
        bool scanImage = true;
        bool scanMapped = false;
        bool fastScan = true;
        FastScanMethod fastMethod = FastScanMethod::Aligned;
        size_t alignment = 4;
        uint64_t lastDigitsVal = 0;
        uint64_t lastDigitsMask = 0;
        bool pauseWhileScanning = false;
    };

    struct ScanEntry {
        uintptr_t addr;
        uint64_t val;
        uint64_t prev;
        ValueType actualType;
    };

    struct RegionChunk {
        uintptr_t base;
        size_t size;
    };

    struct RegionSnapshot {
        uintptr_t base;
        std::vector<uint8_t> data;
    };

private:
    std::vector<ScanEntry> results;
    std::vector<ScanEntry> undoSnapshot;
    std::vector<RegionSnapshot> rawSnapshots;
    std::vector<ModuleRegion> cachedModules;
    bool hasUndo = false;
    bool hasRawSnapshot = false;
    ValueType currentType = ValueType::Byte4;
    ScanOptions lastFirstOpt;
    std::mutex scanMutex;

    static constexpr size_t CHUNK_SIZE = 4 * 1024 * 1024;
    static constexpr size_t MAX_SNAPSHOT_BYTES = 512 * 1024 * 1024;
    static constexpr size_t MAX_RESULTS_CAP = 3000000;

    static size_t TypeSize(ValueType t) {
        switch (t) {
        case ValueType::Byte1: return 1;
        case ValueType::Byte2: return 2;
        case ValueType::Byte4: return 4;
        case ValueType::Byte8: return 8;
        case ValueType::Float: return 4;
        case ValueType::Double: return 8;
        default: return 4;
        }
    }

    static std::string TypeShortName(ValueType t) {
        switch (t) {
        case ValueType::Byte1: return "1B";
        case ValueType::Byte2: return "2B";
        case ValueType::Byte4: return "4B";
        case ValueType::Byte8: return "8B";
        case ValueType::Float: return "FLT";
        case ValueType::Double: return "DBL";
        case ValueType::String: return "STR";
        case ValueType::ByteArray: return "AOB";
        default: return "4B";
        }
    }

    static bool IsValidRegion(const MEMORY_BASIC_INFORMATION& mbi, const ScanOptions& opt) {
        if (mbi.State != MEM_COMMIT) return false;
        if (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS | PAGE_NOCACHE | PAGE_WRITECOMBINE)) return false;

        if (!opt.scanPrivate && mbi.Type == MEM_PRIVATE) return false;
        if (!opt.scanImage && mbi.Type == MEM_IMAGE) return false;
        if (!opt.scanMapped && mbi.Type == MEM_MAPPED) return false;

        DWORD p = mbi.Protect;
        bool isWritable = (p & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
        bool isExecutable = (p & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
        bool isCopyOnWrite = (p & (PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY)) != 0;

        if (opt.prefWritable == RegionPref::Include && !isWritable) return false;
        if (opt.prefWritable == RegionPref::Exclude && isWritable) return false;

        if (opt.prefExecutable == RegionPref::Include && !isExecutable) return false;
        if (opt.prefExecutable == RegionPref::Exclude && isExecutable) return false;

        if (opt.prefCopyOnWrite == RegionPref::Include && !isCopyOnWrite) return false;
        if (opt.prefCopyOnWrite == RegionPref::Exclude && isCopyOnWrite) return false;

        return true;
    }

    static std::string FormatHex(uintptr_t addr) {
        std::ostringstream oss;
        oss << "0x" << std::uppercase << std::hex << addr;
        return oss.str();
    }

    static std::string FormatFloat(float v) {
        if (!std::isfinite(v)) return "NaN";
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3) << v;
        return oss.str();
    }

    static std::string FormatDouble(double v) {
        if (!std::isfinite(v)) return "NaN";
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3) << v;
        return oss.str();
    }

    static std::string FormatValue(ValueType t, uint64_t raw) {
        switch (t) {
        case ValueType::Byte1: return std::to_string(static_cast<uint8_t>(raw & 0xFF));
        case ValueType::Byte2: { int16_t v; memcpy(&v, &raw, 2); return std::to_string(v); }
        case ValueType::Byte4: { int32_t v; memcpy(&v, &raw, 4); return std::to_string(v); }
        case ValueType::Byte8: { int64_t v; memcpy(&v, &raw, 8); return std::to_string(v); }
        case ValueType::Float: { float v; memcpy(&v, &raw, 4); return FormatFloat(v); }
        case ValueType::Double: { double v; memcpy(&v, &raw, 8); return FormatDouble(v); }
        case ValueType::String: return "STR";
        case ValueType::ByteArray: return "AOB";
        default: return "0";
        }
    }

    std::string ResolveStaticLabel(uintptr_t addr) const {
        for (const auto& m : cachedModules) {
            if (addr >= m.base && addr < (m.base + m.size)) {
                std::ostringstream oss;
                oss << m.name << "+" << std::uppercase << std::hex << (addr - m.base);
                return oss.str();
            }
        }
        return "";
    }

    static int ComputeFloatDecimals(const std::string& s) {
        size_t dot = s.find('.');
        if (dot == std::string::npos) dot = s.find(',');
        if (dot == std::string::npos) return 0;
        int count = 0;
        for (size_t i = dot + 1; i < s.size(); ++i) {
            if (std::isdigit(static_cast<unsigned char>(s[i]))) count++;
            else break;
        }
        return count;
    }

    static bool ParseNumericTarget(ValueType t, const std::string& valStr, bool isHex, uint64_t& outRaw) {
        outRaw = 0;
        if (valStr.empty()) return false;
        try {
            if (isHex && (t == ValueType::Byte1 || t == ValueType::Byte2 || t == ValueType::Byte4 || t == ValueType::Byte8)) {
                outRaw = ParseHex(valStr);
                return true;
            }
            if (t == ValueType::Float) {
                float fv = 0.0f;
                if (!SafeStof(valStr, fv)) return false;
                memcpy(&outRaw, &fv, 4);
                return true;
            }
            if (t == ValueType::Double) {
                double dv = 0.0;
                if (!SafeStod(valStr, dv)) return false;
                memcpy(&outRaw, &dv, 8);
                return true;
            }
            long long ll = std::stoll(valStr);
            memcpy(&outRaw, &ll, 8);
            return true;
        }
        catch (...) {
            return false;
        }
    }

    static std::vector<int> ParseAoBPattern(const std::string& pattern) {
        std::vector<int> bytes;
        const char* cur = pattern.c_str();
        const char* end = cur + pattern.size();
        while (cur < end) {
            if (*cur == '?' || *cur == '*') {
                bytes.push_back(-1);
                if ((cur + 1) < end && (*(cur + 1) == '?' || *(cur + 1) == '*')) cur++;
            }
            else if (std::isxdigit(static_cast<unsigned char>(*cur))) {
                char hexBuf[3] = { *cur, 0, 0 };
                if ((cur + 1) < end && std::isxdigit(static_cast<unsigned char>(*(cur + 1)))) {
                    hexBuf[1] = *(cur + 1);
                    cur++;
                }
                bytes.push_back(static_cast<int>(strtol(hexBuf, nullptr, 16)));
            }
            cur++;
        }
        return bytes;
    }

    static bool CompareValue(ValueType t, const std::string& mode, uint64_t curRaw, uint64_t refRaw, uint64_t ref2Raw, RoundingType rounding, double floatStep, bool isNot) {
        bool match = false;
        if (t == ValueType::Float) {
            float cur, ref, ref2;
            memcpy(&cur, &curRaw, 4);
            memcpy(&ref, &refRaw, 4);
            memcpy(&ref2, &ref2Raw, 4);
            if (!std::isfinite(cur)) return false;

            if (mode == "EXACT") {
                if (rounding == RoundingType::Truncated) match = (cur >= ref && cur < ref + static_cast<float>(floatStep));
                else if (rounding == RoundingType::Extreme) match = (cur >= ref - static_cast<float>(floatStep) && cur <= ref + static_cast<float>(floatStep));
                else match = (std::fabs(cur - ref) <= static_cast<float>(0.5 * floatStep));
            }
            else if (mode == "BIGGER") match = (cur > ref);
            else if (mode == "SMALLER") match = (cur < ref);
            else if (mode == "BETWEEN") match = (cur >= (std::min)(ref, ref2) && cur <= (std::max)(ref, ref2));
            else if (mode == "INCREASED") match = (cur > ref + 0.0001f);
            else if (mode == "DECREASED") match = (cur < ref - 0.0001f);
            else if (mode == "INCREASED_BY") match = (std::fabs((cur - ref) - ref2) <= static_cast<float>(0.5 * floatStep));
            else if (mode == "DECREASED_BY") match = (std::fabs((ref - cur) - ref2) <= static_cast<float>(0.5 * floatStep));
            else if (mode == "CHANGED") match = (std::fabs(cur - ref) > 0.0001f);
            else if (mode == "UNCHANGED") match = (std::fabs(cur - ref) <= 0.0001f);
        }
        else if (t == ValueType::Double) {
            double cur, ref, ref2;
            memcpy(&cur, &curRaw, 8);
            memcpy(&ref, &refRaw, 8);
            memcpy(&ref2, &ref2Raw, 8);
            if (!std::isfinite(cur)) return false;

            if (mode == "EXACT") {
                if (rounding == RoundingType::Truncated) match = (cur >= ref && cur < ref + floatStep);
                else if (rounding == RoundingType::Extreme) match = (cur >= ref - floatStep && cur <= ref + floatStep);
                else match = (std::fabs(cur - ref) <= 0.5 * floatStep);
            }
            else if (mode == "BIGGER") match = (cur > ref);
            else if (mode == "SMALLER") match = (cur < ref);
            else if (mode == "BETWEEN") match = (cur >= (std::min)(ref, ref2) && cur <= (std::max)(ref, ref2));
            else if (mode == "INCREASED") match = (cur > ref + 0.0001);
            else if (mode == "DECREASED") match = (cur < ref - 0.0001);
            else if (mode == "INCREASED_BY") match = (std::fabs((cur - ref) - ref2) <= 0.5 * floatStep);
            else if (mode == "DECREASED_BY") match = (std::fabs((ref - cur) - ref2) <= 0.5 * floatStep);
            else if (mode == "CHANGED") match = (std::fabs(cur - ref) > 0.0001);
            else if (mode == "UNCHANGED") match = (std::fabs(cur - ref) <= 0.0001);
        }
        else {
            int64_t cur = 0, ref = 0, ref2 = 0;
            if (t == ValueType::Byte1) { cur = static_cast<uint8_t>(curRaw); ref = static_cast<uint8_t>(refRaw); ref2 = static_cast<uint8_t>(ref2Raw); }
            else if (t == ValueType::Byte2) { int16_t a, b, c; memcpy(&a, &curRaw, 2); memcpy(&b, &refRaw, 2); memcpy(&c, &ref2Raw, 2); cur = a; ref = b; ref2 = c; }
            else if (t == ValueType::Byte4) { int32_t a, b, c; memcpy(&a, &curRaw, 4); memcpy(&b, &refRaw, 4); memcpy(&c, &ref2Raw, 4); cur = a; ref = b; ref2 = c; }
            else { memcpy(&cur, &curRaw, 8); memcpy(&ref, &refRaw, 8); memcpy(&ref2, &ref2Raw, 8); }

            if (mode == "EXACT") match = (cur == ref);
            else if (mode == "BIGGER") match = (cur > ref);
            else if (mode == "SMALLER") match = (cur < ref);
            else if (mode == "BETWEEN") match = (cur >= (std::min)(ref, ref2) && cur <= (std::max)(ref, ref2));
            else if (mode == "INCREASED") match = (cur > ref);
            else if (mode == "DECREASED") match = (cur < ref);
            else if (mode == "INCREASED_BY") match = ((cur - ref) == ref2);
            else if (mode == "DECREASED_BY") match = ((ref - cur) == ref2);
            else if (mode == "CHANGED") match = (cur != ref);
            else if (mode == "UNCHANGED") match = (cur == ref);
        }
        return isNot ? !match : match;
    }

    static bool MatchesFastScan(uintptr_t addr, const ScanOptions& opt) {
        if (!opt.fastScan) return true;
        if (opt.fastMethod == FastScanMethod::LastDigits) {
            return (addr & opt.lastDigitsMask) == opt.lastDigitsVal;
        }
        return (opt.alignment <= 1) || ((addr % opt.alignment) == 0);
    }

    void SendResultsToUI(const std::shared_ptr<Memory>& mem) {
        std::ostringstream oss;
        size_t totalCount = hasRawSnapshot ? 0 : results.size();
        oss << "__SCAN__:" << totalCount << "|" << (hasUndo ? "1" : "0") << "|" << (hasRawSnapshot ? "1" : "0") << "|";
        if (!hasRawSnapshot) {
            size_t limit = (std::min)(results.size(), (size_t)150);
            for (size_t i = 0; i < limit; ++i) {
                uintptr_t a = results[i].addr;
                ValueType t = results[i].actualType;
                uint64_t liveRaw = results[i].val;
                if (mem && mem->IsValid() && t != ValueType::String && t != ValueType::ByteArray) {
                    uint64_t tmp = 0;
                    if (mem->ReadArray(a, &tmp, TypeSize(t))) liveRaw = tmp;
                }
                if (i > 0) oss << ";";
                oss << FormatHex(a) << "=" << ResolveStaticLabel(a) << "=" << TypeShortName(t) << "=" << FormatValue(t, liveRaw) << "=" << FormatValue(t, results[i].prev);
            }
        }
        LogToUI(oss.str());
    }

public:
    static ValueType ParseType(const std::string& s) {
        if (s == "BYTE1") return ValueType::Byte1;
        if (s == "BYTE2") return ValueType::Byte2;
        if (s == "BYTE8") return ValueType::Byte8;
        if (s == "FLOAT") return ValueType::Float;
        if (s == "DOUBLE") return ValueType::Double;
        if (s == "STRING") return ValueType::String;
        if (s == "AOB") return ValueType::ByteArray;
        if (s == "ALL") return ValueType::All;
        return ValueType::Byte4;
    }

    void Reset() {
        std::lock_guard<std::mutex> lock(scanMutex);
        results.clear(); results.shrink_to_fit();
        undoSnapshot.clear(); undoSnapshot.shrink_to_fit();
        rawSnapshots.clear(); rawSnapshots.shrink_to_fit();
        hasUndo = false;
        hasRawSnapshot = false;
        LogToUI("__SCAN__:0|0|0|");
    }

    void Undo(const std::shared_ptr<Memory>& mem) {
        std::lock_guard<std::mutex> lock(scanMutex);
        if (!hasUndo) return;
        results = std::move(undoSnapshot);
        undoSnapshot.clear();
        hasUndo = false;
        hasRawSnapshot = false;
        SendResultsToUI(mem);
    }

    void FirstScan(const std::shared_ptr<Memory>& mem, const ScanOptions& opt) {
        if (!mem || !mem->IsValid()) {
            LogToUI("[SCANNER] Attach to a process first!");
            return;
        }

        std::lock_guard<std::mutex> lock(scanMutex);
        results.clear();
        undoSnapshot.clear();
        rawSnapshots.clear();
        hasUndo = false;
        hasRawSnapshot = false;
        currentType = opt.type;
        lastFirstOpt = opt;
        cachedModules = mem->GetModules();

        HANDLE hProc = mem->GetHandle();
        ScopedProcessPause pauseGuard(hProc, opt.pauseWhileScanning);

        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t minApp = reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
        uintptr_t maxApp = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);
        uintptr_t startAddr = (opt.startAddr > minApp) ? opt.startAddr : minApp;
        uintptr_t stopAddr = (opt.stopAddr > startAddr && opt.stopAddr < maxApp) ? opt.stopAddr : maxApp;

        std::vector<RegionChunk> chunks;
        uintptr_t curAddr = startAddr;
        MEMORY_BASIC_INFORMATION mbi{};
        while (curAddr < stopAddr) {
            if (VirtualQueryEx(hProc, reinterpret_cast<LPCVOID>(curAddr), &mbi, sizeof(mbi)) == 0) break;
            uintptr_t regBase = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
            size_t regSize = mbi.RegionSize;
            uintptr_t nextAddr = regBase + regSize;
            if (nextAddr <= curAddr) break;

            if (IsValidRegion(mbi, opt)) {
                uintptr_t s = (std::max)(regBase, startAddr);
                uintptr_t e = (std::min)(nextAddr, stopAddr);
                for (uintptr_t p = s; p < e; p += CHUNK_SIZE) {
                    size_t len = (std::min)(CHUNK_SIZE, static_cast<size_t>(e - p));
                    chunks.push_back({ p, len });
                }
            }
            curAddr = nextAddr;
        }

        if (chunks.empty()) {
            LogToUI("[SCANNER] No readable memory regions found (check protection/range options).");
            SendResultsToUI(mem);
            return;
        }

        if (opt.mode == "UNKNOWN") {
            size_t totalBytes = 0;
            for (const auto& ch : chunks) {
                if (totalBytes + ch.size > MAX_SNAPSHOT_BYTES) break;
                std::vector<uint8_t> buf(ch.size);
                SIZE_T bytesRead = 0;
                if (ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(ch.base), buf.data(), ch.size, &bytesRead) && bytesRead > 0) {
                    buf.resize(bytesRead);
                    totalBytes += bytesRead;
                    rawSnapshots.push_back({ ch.base, std::move(buf) });
                }
            }
            hasRawSnapshot = true;
            LogToUI("[SCANNER] Snapshot captured (" + std::to_string(totalBytes / (1024 * 1024)) + " MB across " + std::to_string(rawSnapshots.size()) + " regions). Change value in-game then click Next Scan.");
            SendResultsToUI(mem);
            return;
        }

        uint64_t target1 = 0, target2 = 0;
        uint64_t allInt1 = 0, allInt2 = 0, allFlt1 = 0, allFlt2 = 0, allDbl1 = 0, allDbl2 = 0;
        double floatStep = std::pow(10.0, -ComputeFloatDecimals(opt.valStr));
        std::vector<int> aobPattern;
        std::vector<uint8_t> strPattern;

        if (opt.type == ValueType::ByteArray) {
            aobPattern = ParseAoBPattern(opt.valStr);
            if (aobPattern.empty()) { LogToUI("[SCANNER] Invalid AoB hex pattern."); return; }
        }
        else if (opt.type == ValueType::String) {
            if (opt.valStr.empty()) { LogToUI("[SCANNER] Empty string."); return; }
            if (opt.utf16) {
                for (char ch : opt.valStr) {
                    unsigned char c = opt.caseSensitive ? static_cast<unsigned char>(ch) : static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(ch)));
                    strPattern.push_back(c);
                    strPattern.push_back(0);
                }
            }
            else {
                for (char ch : opt.valStr) {
                    strPattern.push_back(opt.caseSensitive ? static_cast<unsigned char>(ch) : static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(ch))));
                }
            }
        }
        else if (opt.type == ValueType::All) {
            ParseNumericTarget(ValueType::Byte4, opt.valStr, opt.isHex, allInt1);
            ParseNumericTarget(ValueType::Float, opt.valStr, false, allFlt1);
            ParseNumericTarget(ValueType::Double, opt.valStr, false, allDbl1);
            if (opt.mode == "BETWEEN") {
                ParseNumericTarget(ValueType::Byte4, opt.val2Str, opt.isHex, allInt2);
                ParseNumericTarget(ValueType::Float, opt.val2Str, false, allFlt2);
                ParseNumericTarget(ValueType::Double, opt.val2Str, false, allDbl2);
            }
        }
        else {
            if (!ParseNumericTarget(opt.type, opt.valStr, opt.isHex, target1)) {
                LogToUI("[SCANNER] Invalid value: " + opt.valStr);
                return;
            }
            if (opt.mode == "BETWEEN" && !ParseNumericTarget(opt.type, opt.val2Str, opt.isHex, target2)) {
                LogToUI("[SCANNER] Invalid second value: " + opt.val2Str);
                return;
            }
        }

        unsigned int hwThreads = std::thread::hardware_concurrency();
        unsigned int numThreads = (std::min)(8u, (std::max)(2u, hwThreads));
        if (chunks.size() < numThreads) numThreads = static_cast<unsigned int>(chunks.size());

        std::atomic<size_t> nextChunk{ 0 };
        std::atomic<size_t> totalFound{ 0 };
        std::vector<std::vector<ScanEntry>> threadResults(numThreads);
        std::vector<std::thread> workers;

        for (unsigned int tIdx = 0; tIdx < numThreads; ++tIdx) {
            workers.emplace_back([&, tIdx]() {
                std::vector<uint8_t> buffer;
                auto& localRes = threadResults[tIdx];

                while (true) {
                    if (totalFound.load(std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                    size_t idx = nextChunk.fetch_add(1);
                    if (idx >= chunks.size()) break;

                    const auto& ch = chunks[idx];
                    if (buffer.size() < ch.size) buffer.resize(ch.size);
                    SIZE_T bytesRead = 0;
                    if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(ch.base), buffer.data(), ch.size, &bytesRead) || bytesRead == 0) {
                        continue;
                    }

                    size_t step = (opt.fastScan && opt.fastMethod == FastScanMethod::Aligned && opt.alignment >= 1) ? opt.alignment : 1;
                    size_t firstI = 0;
                    if (step > 1) {
                        size_t rem = ch.base % step;
                        if (rem != 0) firstI = step - rem;
                    }

                    if (opt.type == ValueType::ByteArray) {
                        size_t patLen = aobPattern.size();
                        if (bytesRead < patLen) continue;
                        size_t lim = bytesRead - patLen;
                        for (size_t i = firstI; i <= lim; i += step) {
                            if (opt.fastScan && opt.fastMethod == FastScanMethod::LastDigits && !MatchesFastScan(ch.base + i, opt)) continue;
                            bool ok = true;
                            for (size_t j = 0; j < patLen; ++j) {
                                if (aobPattern[j] != -1 && buffer[i + j] != static_cast<uint8_t>(aobPattern[j])) { ok = false; break; }
                            }
                            if (ok) {
                                localRes.push_back({ ch.base + i, 0, 0, ValueType::ByteArray });
                                if (totalFound.fetch_add(1, std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                            }
                        }
                    }
                    else if (opt.type == ValueType::String) {
                        size_t patLen = strPattern.size();
                        if (bytesRead < patLen) continue;
                        size_t lim = bytesRead - patLen;
                        for (size_t i = firstI; i <= lim; i += step) {
                            bool ok = true;
                            for (size_t j = 0; j < patLen; ++j) {
                                uint8_t b = buffer[i + j];
                                if (!opt.caseSensitive && (!opt.utf16 || (j % 2 == 0))) {
                                    b = static_cast<uint8_t>(std::tolower(b));
                                }
                                if (b != strPattern[j]) { ok = false; break; }
                            }
                            if (ok) {
                                localRes.push_back({ ch.base + i, 0, 0, ValueType::String });
                                if (totalFound.fetch_add(1, std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                            }
                        }
                    }
                    else if (opt.type == ValueType::All) {
                        if (bytesRead < 4) continue;
                        size_t lim4 = bytesRead - 4;
                        for (size_t i = firstI; i <= lim4; i += step) {
                            uintptr_t a = ch.base + i;
                            if (opt.fastScan && opt.fastMethod == FastScanMethod::LastDigits && !MatchesFastScan(a, opt)) continue;
                            uint64_t r4 = 0; memcpy(&r4, buffer.data() + i, 4);
                            if (CompareValue(ValueType::Byte4, opt.mode, r4, allInt1, allInt2, opt.rounding, floatStep, opt.isNot)) {
                                localRes.push_back({ a, r4, r4, ValueType::Byte4 });
                                totalFound.fetch_add(1, std::memory_order_relaxed);
                            }
                            if (CompareValue(ValueType::Float, opt.mode, r4, allFlt1, allFlt2, opt.rounding, floatStep, opt.isNot)) {
                                localRes.push_back({ a, r4, r4, ValueType::Float });
                                totalFound.fetch_add(1, std::memory_order_relaxed);
                            }
                            if (i + 8 <= bytesRead) {
                                uint64_t r8 = 0; memcpy(&r8, buffer.data() + i, 8);
                                if (CompareValue(ValueType::Double, opt.mode, r8, allDbl1, allDbl2, opt.rounding, floatStep, opt.isNot)) {
                                    localRes.push_back({ a, r8, r8, ValueType::Double });
                                    totalFound.fetch_add(1, std::memory_order_relaxed);
                                }
                            }
                            if (totalFound.load(std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                        }
                    }
                    else {
                        size_t sz = TypeSize(opt.type);
                        if (bytesRead < sz) continue;
                        size_t lim = bytesRead - sz;
                        for (size_t i = firstI; i <= lim; i += step) {
                            uintptr_t a = ch.base + i;
                            if (opt.fastScan && opt.fastMethod == FastScanMethod::LastDigits && !MatchesFastScan(a, opt)) continue;
                            uint64_t raw = 0;
                            memcpy(&raw, buffer.data() + i, sz);
                            if (CompareValue(opt.type, opt.mode, raw, target1, target2, opt.rounding, floatStep, opt.isNot)) {
                                localRes.push_back({ a, raw, raw, opt.type });
                                if (totalFound.fetch_add(1, std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                            }
                        }
                    }
                }
            });
        }

        for (auto& w : workers) w.join();

        size_t mergedCount = 0;
        for (const auto& tr : threadResults) mergedCount += tr.size();
        results.reserve(mergedCount);
        for (auto& tr : threadResults) {
            results.insert(results.end(), std::make_move_iterator(tr.begin()), std::make_move_iterator(tr.end()));
        }
        std::sort(results.begin(), results.end(), [](const ScanEntry& a, const ScanEntry& b) { return a.addr < b.addr; });

        SendResultsToUI(mem);
    }

    void NextScan(const std::shared_ptr<Memory>& mem, const ScanOptions& opt) {
        if (!mem || !mem->IsValid()) {
            LogToUI("[SCANNER] Attach to a process first!");
            return;
        }

        std::lock_guard<std::mutex> lock(scanMutex);
        HANDLE hProc = mem->GetHandle();
        ScopedProcessPause pauseGuard(hProc, opt.pauseWhileScanning);

        double floatStep = std::pow(10.0, -ComputeFloatDecimals(opt.valStr));

        if (hasRawSnapshot) {
            ValueType scanT = (currentType == ValueType::All || currentType == ValueType::String || currentType == ValueType::ByteArray) ? ValueType::Byte4 : currentType;
            size_t sz = TypeSize(scanT);
            uint64_t target1 = 0, target2 = 0;
            bool needVal1 = (opt.mode == "EXACT" || opt.mode == "BIGGER" || opt.mode == "SMALLER" || opt.mode == "BETWEEN" || opt.mode == "INCREASED_BY" || opt.mode == "DECREASED_BY");
            if (needVal1 && !ParseNumericTarget(scanT, opt.valStr, opt.isHex, target1)) {
                LogToUI("[SCANNER] Invalid value: " + opt.valStr);
                return;
            }
            if (opt.mode == "BETWEEN" && !ParseNumericTarget(scanT, opt.val2Str, opt.isHex, target2)) {
                LogToUI("[SCANNER] Invalid second value: " + opt.val2Str);
                return;
            }

            unsigned int hwThreads = std::thread::hardware_concurrency();
            unsigned int numThreads = (std::min)(8u, (std::max)(2u, hwThreads));
            if (rawSnapshots.size() < numThreads) numThreads = static_cast<unsigned int>(rawSnapshots.size());

            std::atomic<size_t> nextSnap{ 0 };
            std::atomic<size_t> totalFound{ 0 };
            std::vector<std::vector<ScanEntry>> threadResults(numThreads);
            std::vector<std::thread> workers;

            for (unsigned int tIdx = 0; tIdx < numThreads; ++tIdx) {
                workers.emplace_back([&, tIdx]() {
                    std::vector<uint8_t> liveBuf;
                    auto& localRes = threadResults[tIdx];

                    while (true) {
                        if (totalFound.load(std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                        size_t idx = nextSnap.fetch_add(1);
                        if (idx >= rawSnapshots.size()) break;

                        const auto& snap = rawSnapshots[idx];
                        size_t snapLen = snap.data.size();
                        if (snapLen < sz) continue;
                        if (liveBuf.size() < snapLen) liveBuf.resize(snapLen);

                        SIZE_T bytesRead = 0;
                        if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(snap.base), liveBuf.data(), snapLen, &bytesRead) || bytesRead < sz) continue;

                        size_t lim = (std::min)(bytesRead, snapLen) - sz;
                        size_t step = (lastFirstOpt.fastScan && lastFirstOpt.fastMethod == FastScanMethod::Aligned && lastFirstOpt.alignment >= 1) ? lastFirstOpt.alignment : 1;
                        size_t firstI = 0;
                        if (step > 1) {
                            size_t rem = snap.base % step;
                            if (rem != 0) firstI = step - rem;
                        }

                        for (size_t i = firstI; i <= lim; i += step) {
                            uintptr_t a = snap.base + i;
                            if (lastFirstOpt.fastScan && lastFirstOpt.fastMethod == FastScanMethod::LastDigits && !MatchesFastScan(a, lastFirstOpt)) continue;

                            uint64_t curRaw = 0, oldRaw = 0;
                            memcpy(&curRaw, liveBuf.data() + i, sz);
                            memcpy(&oldRaw, snap.data.data() + i, sz);

                            uint64_t ref1 = (opt.mode == "EXACT" || opt.mode == "BIGGER" || opt.mode == "SMALLER" || opt.mode == "BETWEEN") ? target1 : oldRaw;
                            uint64_t ref2 = (opt.mode == "INCREASED_BY" || opt.mode == "DECREASED_BY") ? target1 : target2;

                            if (CompareValue(scanT, opt.mode, curRaw, ref1, ref2, opt.rounding, floatStep, opt.isNot)) {
                                localRes.push_back({ a, curRaw, oldRaw, scanT });
                                if (totalFound.fetch_add(1, std::memory_order_relaxed) >= MAX_RESULTS_CAP) break;
                            }
                        }
                    }
                });
            }

            for (auto& w : workers) w.join();

            results.clear();
            for (auto& tr : threadResults) {
                results.insert(results.end(), std::make_move_iterator(tr.begin()), std::make_move_iterator(tr.end()));
            }
            std::sort(results.begin(), results.end(), [](const ScanEntry& a, const ScanEntry& b) { return a.addr < b.addr; });
            rawSnapshots.clear();
            rawSnapshots.shrink_to_fit();
            hasRawSnapshot = false;
            hasUndo = false;
            SendResultsToUI(mem);
            return;
        }

        if (results.empty()) {
            SendResultsToUI(mem);
            return;
        }

        bool needVal1 = (opt.mode == "EXACT" || opt.mode == "BIGGER" || opt.mode == "SMALLER" || opt.mode == "BETWEEN" || opt.mode == "INCREASED_BY" || opt.mode == "DECREASED_BY");

        std::vector<ScanEntry> nextResults;
        nextResults.reserve(results.size() / 4 + 64);

        constexpr size_t CACHE_SIZE = 65536;
        std::vector<uint8_t> cache(CACHE_SIZE);
        uintptr_t cacheBase = 0;
        size_t cacheValidBytes = 0;

        for (const auto& entry : results) {
            ValueType t = entry.actualType;
            if (t == ValueType::String || t == ValueType::ByteArray) continue;
            size_t sz = TypeSize(t);

            uint64_t target1 = 0, target2 = 0;
            if (needVal1 && !ParseNumericTarget(t, opt.valStr, opt.isHex, target1)) continue;
            if (opt.mode == "BETWEEN" && !ParseNumericTarget(t, opt.val2Str, opt.isHex, target2)) continue;

            uintptr_t a = entry.addr;
            uint64_t curRaw = 0;
            bool readOk = false;

            if (a >= cacheBase && (a + sz) <= (cacheBase + cacheValidBytes)) {
                memcpy(&curRaw, cache.data() + (a - cacheBase), sz);
                readOk = true;
            }
            else {
                SIZE_T bytesRead = 0;
                uintptr_t alignedBase = a & ~static_cast<uintptr_t>(0xFFF);
                if (ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(alignedBase), cache.data(), CACHE_SIZE, &bytesRead) && bytesRead >= (a - alignedBase) + sz) {
                    cacheBase = alignedBase;
                    cacheValidBytes = bytesRead;
                    memcpy(&curRaw, cache.data() + (a - cacheBase), sz);
                    readOk = true;
                }
                else if (ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(a), &curRaw, sz, &bytesRead) && bytesRead == sz) {
                    readOk = true;
                }
            }

            if (!readOk) continue;

            uint64_t ref1 = (opt.mode == "EXACT" || opt.mode == "BIGGER" || opt.mode == "SMALLER" || opt.mode == "BETWEEN") ? target1 : entry.val;
            uint64_t ref2 = (opt.mode == "INCREASED_BY" || opt.mode == "DECREASED_BY") ? target1 : target2;

            if (CompareValue(t, opt.mode, curRaw, ref1, ref2, opt.rounding, floatStep, opt.isNot)) {
                nextResults.push_back({ a, curRaw, entry.val, t });
            }
        }

        undoSnapshot = std::move(results);
        hasUndo = true;
        results = std::move(nextResults);
        SendResultsToUI(mem);
    }

    void Refresh(const std::shared_ptr<Memory>& mem) {
        std::lock_guard<std::mutex> lock(scanMutex);
        SendResultsToUI(mem);
    }

    void PeekXYZ(const std::shared_ptr<Memory>& mem, uintptr_t baseAddr) {
        if (!mem || !mem->IsValid() || baseAddr < 4) return;
        float vMinus4 = mem->Read<float>(baseAddr - 4);
        float v0 = mem->Read<float>(baseAddr);
        float vPlus4 = mem->Read<float>(baseAddr + 4);
        float vPlus8 = mem->Read<float>(baseAddr + 8);
        std::ostringstream oss;
        oss << "__PEEK__:" << FormatHex(baseAddr - 4) << "=" << FormatFloat(vMinus4)
            << ";" << FormatHex(baseAddr) << "=" << FormatFloat(v0)
            << ";" << FormatHex(baseAddr + 4) << "=" << FormatFloat(vPlus4)
            << ";" << FormatHex(baseAddr + 8) << "=" << FormatFloat(vPlus8);
        LogToUI(oss.str());
    }
};

MemoryScanner g_Scanner;

uintptr_t ResolvePointer(const std::shared_ptr<Memory>& mem, const std::string& addrStr, bool silent = false) {
    if (!mem || !mem->IsValid()) return 0;
    std::vector<std::string> parts = SplitStr(addrStr, '|');
    if (parts.empty()) return 0;

    uintptr_t baseOffset = ParseHex(parts[0]);
    if (baseOffset == 0) return 0;

    uintptr_t base = clientBase.load();
    uintptr_t addr = baseOffset;
    if (addr < 0xFFFFFFFF && base != 0) {
        addr = base + addr;
    }

    if (parts.size() == 1) return addr;

    uintptr_t readBase = mem->Read<uintptr_t>(addr);
    if (readBase == 0) {
        if (!silent) LogToUI("[PTR HATA] Base Adres okunamadi (0 dondu). Modul baglantisi veya Offset yanlis!");
        return 0;
    }
    addr = readBase;

    for (size_t i = 1; i < parts.size(); ++i) {
        uintptr_t offset = ParseHex(parts[i]);

        if (i < parts.size() - 1) {
            addr = mem->Read<uintptr_t>(addr + offset);
            if (addr == 0) {
                if (!silent) LogToUI("[PTR HATA] Zincir adim " + std::to_string(i) + " koptu.");
                return 0;
            }
        }
        else {
            addr = addr + offset;
        }
    }
    return addr;
}

void SafeCleanup() {
    if (Config::holdLeft.exchange(false)) {
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    if (Config::holdRight.exchange(false)) {
        mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
    }
    Config::autoClick.store(false);
    Config::godMode.store(false);
    {
        std::lock_guard<std::mutex> lock(g_lockedMutex);
        g_lockedEntries.clear();
    }
    isLuaRunning.store(false);
    g_NetSim.Stop();
}

void HeartbeatThread() {
    for (int i = 0; i < 30 && Config::isRunning.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    int miss = 0;
    while (Config::isRunning.load()) {
        for (int i = 0; i < 15 && Config::isRunning.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        if (!Config::isRunning.load()) break;

        if (FindWindowW(NULL, L"NullShift") == NULL) {
            if (++miss >= 2) {
                LogToUI("[HEARTBEAT] NullShift UI window not found. Shutting down.");
                SafeCleanup();
                Config::isRunning.store(false);
            }
        }
        else { miss = 0; }
    }
}

int lua_get_mouse_pos(lua_State* L) {
    POINT p;
    if (GetCursorPos(&p)) {
        lua_pushinteger(L, p.x);
        lua_pushinteger(L, p.y);
        return 2;
    }
    lua_pushinteger(L, 0);
    lua_pushinteger(L, 0);
    return 2;
}

int lua_mouse_move(lua_State* L) {
    int x = (int)lua_tointeger(L, 1);
    int y = (int)lua_tointeger(L, 2);
    mouse_event(MOUSEEVENTF_MOVE, x, y, 0, 0);
    return 0;
}

int lua_get_pixel_color(lua_State* L) {
    int x = (int)lua_tointeger(L, 1);
    int y = (int)lua_tointeger(L, 2);
    HDC hdc = GetDC(NULL);
    COLORREF color = GetPixel(hdc, x, y);
    ReleaseDC(NULL, hdc);
    lua_pushinteger(L, GetRValue(color));
    lua_pushinteger(L, GetGValue(color));
    lua_pushinteger(L, GetBValue(color));
    return 3;
}

int lua_sleep(lua_State* L) {
    int ms = (int)lua_tointeger(L, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    return 0;
}

int lua_mouse_click(lua_State* L) {
    int btn = (int)lua_tointeger(L, 1);
    if (btn == 1) { mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0); mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0); }
    else if (btn == 2) { mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0); mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0); }
    return 0;
}

int lua_is_key_down(lua_State* L) {
    int vKey = (int)lua_tointeger(L, 1);
    bool isDown = (GetAsyncKeyState(vKey) & 0x8000) != 0;
    lua_pushboolean(L, isDown);
    return 1;
}

int lua_key_press(lua_State* L) {
    int vKey = (int)lua_tointeger(L, 1);
    int holdTime = (int)luaL_optinteger(L, 2, 20);
    keybd_event((BYTE)vKey, 0, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(holdTime));
    keybd_event((BYTE)vKey, 0, KEYEVENTF_KEYUP, 0);
    return 0;
}

int lua_is_running(lua_State* L) {
    lua_pushboolean(L, isLuaRunning);
    return 1;
}

int lua_get_running_time(lua_State* L) {
    lua_pushinteger(L, GetTickCount64());
    return 1;
}

void RunLuaScriptThread(std::string scriptPath) {
    lua_State* L = luaL_newstate();
    if (!L) {
        isLuaRunning.store(false);
        LogToUI("[LUA HATA] Lua motoru olusturulamadi.");
        return;
    }

    luaL_openlibs(L);

    lua_register(L, "mouse_move", lua_mouse_move);
    lua_register(L, "sleep", lua_sleep);
    lua_register(L, "mouse_click", lua_mouse_click);
    lua_register(L, "is_running", lua_is_running);
    lua_register(L, "is_key_down", lua_is_key_down);
    lua_register(L, "key_press", lua_key_press);
    lua_register(L, "get_mouse_pos", lua_get_mouse_pos);
    lua_register(L, "get_pixel_color", lua_get_pixel_color);
    lua_register(L, "GetRunningTime", lua_get_running_time);

    isLuaRunning.store(true);

    const char* logitechAdapter = R"(
        _G.primary_enabled = false
        function EnablePrimaryMouseButtonEvents(enable) _G.primary_enabled = enable end
        function MoveMouseRelative(x, y) mouse_move(math.floor(x), math.floor(y)) end
        function Sleep(ms) sleep(ms) end
        function OutputLogMessage(msg, ...) end
        function ClearLog() end
        function IsKeyLockOn(key) return false end
        function PressAndReleaseKey(key) end

        function IsMouseButtonPressed(btn)
            if btn == 1 then return is_key_down(1) end
            if btn == 2 then return is_key_down(4) end
            if btn == 3 then return is_key_down(2) end
            if btn == 4 then return is_key_down(5) end
            if btn == 5 then return is_key_down(6) end
            return false
        end

        function IsModifierPressed(mod)
            local m = string.lower(mod)
            if m == "shift" or m == "lshift" or m == "rshift" then return is_key_down(16) end
            if m == "ctrl" or m == "lctrl" or m == "rctrl" then return is_key_down(17) end
            if m == "alt" or m == "lalt" or m == "ralt" then return is_key_down(18) end
            return false
        end

        function __RunLogitechLoop()
            if type(OnEvent) ~= "function" then return end
            local last_lmb, last_rmb, last_mb4, last_mb5 = false, false, false, false
            OnEvent("PROFILE_ACTIVATED", 0, 0)

            while is_running() do
                local lmb = is_key_down(1)
                local rmb = is_key_down(2)
                local mb4 = is_key_down(5)
                local mb5 = is_key_down(6)

                if _G.primary_enabled then
                    if lmb and not last_lmb then OnEvent("MOUSE_BUTTON_PRESSED", 1) end
                    if not lmb and last_lmb then OnEvent("MOUSE_BUTTON_RELEASED", 1) end
                end

                if rmb and not last_rmb then OnEvent("MOUSE_BUTTON_PRESSED", 3) end
                if not rmb and last_rmb then OnEvent("MOUSE_BUTTON_RELEASED", 3) end

                if mb4 and not last_mb4 then OnEvent("MOUSE_BUTTON_PRESSED", 4) end
                if not mb4 and last_mb4 then OnEvent("MOUSE_BUTTON_RELEASED", 4) end

                if mb5 and not last_mb5 then OnEvent("MOUSE_BUTTON_PRESSED", 5) end
                if not mb5 and last_mb5 then OnEvent("MOUSE_BUTTON_RELEASED", 5) end

                last_lmb = lmb; last_rmb = rmb; last_mb4 = mb4; last_mb5 = mb5;
                sleep(2)
            end
        end
    )";

    luaL_dostring(L, logitechAdapter);

    if (luaL_dofile(L, scriptPath.c_str()) != LUA_OK) {
        const char* rawErr = lua_tostring(L, -1);
        std::string errMsg = rawErr ? rawErr : "Bilinmeyen Lua hatasi";
        LogToUI("[LUA HATA] " + errMsg);
    }
    else {
        if (luaL_dostring(L, "__RunLogitechLoop()") != LUA_OK) {
            const char* rawErr = lua_tostring(L, -1);
            std::string errMsg = rawErr ? rawErr : "Bilinmeyen dongu hatasi";
            LogToUI("[LUA HATA] " + errMsg);
        }
        else {
            LogToUI("[LUA] Script calismayi tamamladi.");
        }
    }

    isLuaRunning.store(false);
    lua_close(L);
}

void ClickerThread() {
    while (Config::isRunning.load()) {
        if (Config::autoClick.load()) {
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
            int interval = Config::clickInterval.load();
            if (interval < 1) interval = 1;
            std::this_thread::sleep_for(std::chrono::milliseconds(interval));
        }
        else {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
}

void PipeServerThread() {
    HANDLE hPipe;
    char buffer[4096];
    DWORD dwRead;

    SECURITY_DESCRIPTOR sd;
    InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE);
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.lpSecurityDescriptor = &sd;
    sa.bInheritHandle = FALSE;

    while (Config::isRunning.load()) {

        hPipe = CreateNamedPipe(
            TEXT("\\\\.\\pipe\\EspPipe"),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES, 4096, 4096, 0, &sa
        );

        if (hPipe != INVALID_HANDLE_VALUE) {
            bool connected = ConnectNamedPipe(hPipe, NULL) ? true : (GetLastError() == ERROR_PIPE_CONNECTED);

            if (connected) {
                while (Config::isRunning.load() && ReadFile(hPipe, buffer, sizeof(buffer) - 1, &dwRead, NULL) != FALSE) {
                    if (dwRead > 0) {
                        buffer[dwRead] = '\0';
                        std::string rawCmd(buffer);
                        std::vector<std::string> cmd = SplitStr(rawCmd, ':');

                        if (cmd.empty()) continue;

                        if (cmd[0] == "SHUTDOWN") {
                            LogToUI("[SİSTEM] Kapanis komutu alindi. Motor temizleniyor...");
                            SafeCleanup();
                            Config::isRunning.store(false);
                            break;
                        }
                        else if (cmd[0] == "SET_GAME" && cmd.size() > 1) {
                            Config::targetProcess = std::wstring(cmd[1].begin(), cmd[1].end());

                            if (cmd.size() > 2 && !cmd[2].empty()) {
                                Config::targetModule = std::wstring(cmd[2].begin(), cmd[2].end());
                            }
                            else {
                                Config::targetModule = Config::targetProcess;
                            }

                            auto newMem = std::make_shared<Memory>(Config::targetProcess);
                            SetMem(newMem);

                            uintptr_t baseAddr = 0;
                            if (newMem->IsValid() && !Config::targetModule.empty()) {
                                baseAddr = newMem->GetModuleAddress(Config::targetModule);
                            }
                            clientBase.store(baseAddr);

                            std::string modName(Config::targetModule.begin(), Config::targetModule.end());

                            if (!newMem->IsValid()) {
                                LogToUI("[HATA] '" + cmd[1] + "' surecine baglanilamadi! (Acik degil veya yetki yetersiz)");
                            }
                            else if (baseAddr != 0) {
                                LogToUI("[RADAR] Kanca atildi: " + cmd[1] + " | Modul: " + modName);
                            }
                            else {
                                LogToUI("[HATA] Surec baglandi AMA '" + modName + "' modulu bulunamadi! (0 dondu)");
                            }
                        }
                        else if (cmd[0] == "CLEAR_COORDS") {
                            savedCoords.clear();
                            LogToUI("[SİSTEM] C++ hafizasindaki eski koordinatlar tamamen silindi.");
                        }
                        else if (cmd[0] == "SAVE_COORD" && cmd.size() >= 5) {
                            auto mem = GetMem();
                            if (mem && mem->IsValid()) {
                                std::string name = cmd[1]; Vector3 pos;
                                uintptr_t addrX = ResolvePointer(mem, cmd[2]);
                                uintptr_t addrY = ResolvePointer(mem, cmd[3]);
                                uintptr_t addrZ = ResolvePointer(mem, cmd[4]);

                                if (addrX != 0 && addrY != 0 && addrZ != 0) {
                                    pos.x = mem->Read<float>(addrX);
                                    pos.y = mem->Read<float>(addrY);
                                    pos.z = mem->Read<float>(addrZ);
                                    savedCoords[name] = pos;
                                    LogToUI("[KOORDİNAT] '" + name + "' hafizaya alindi! (X:" + std::to_string(pos.x) + ")");
                                }
                                else {
                                    LogToUI("[HATA] '" + name + "' offsetleri bozuk! Gelen X Degeri: " + cmd[2]);
                                }
                            }
                            else {
                                LogToUI("[HATA] Once bir oyuna baglanin!");
                            }
                        }
                        else if (cmd[0] == "TELEPORT" && cmd.size() >= 5) {
                            auto mem = GetMem();
                            if (mem && mem->IsValid()) {
                                std::string name = cmd[1];
                                if (savedCoords.find(name) != savedCoords.end()) {
                                    uintptr_t addrX = ResolvePointer(mem, cmd[2]);
                                    uintptr_t addrY = ResolvePointer(mem, cmd[3]);
                                    uintptr_t addrZ = ResolvePointer(mem, cmd[4]);

                                    if (addrX != 0 && addrY != 0 && addrZ != 0) {
                                        float tX = savedCoords[name].x;
                                        float tY = savedCoords[name].y;
                                        float tZ = savedCoords[name].z;

                                        LogToUI("[GÜÇ] Fizik motoru asiliyor... Hedef X: " + std::to_string(tX));

                                        for (int i = 0; i < 15 && Config::isRunning.load(); i++) {
                                            mem->Write<float>(addrX, tX);
                                            mem->Write<float>(addrY, tY);
                                            mem->Write<float>(addrZ, tZ);
                                            std::this_thread::sleep_for(std::chrono::milliseconds(10));
                                        }
                                        LogToUI("[KOORDİNAT] '" + name + "' noktasina kalici olarak isinlanildi.");
                                    }
                                    else {
                                        LogToUI("[HATA] Isinlanma basarisiz! Gecersiz Pointer adresi.");
                                    }
                                }
                                else {
                                    LogToUI("[HATA] '" + name + "' hafizada yok! Isinlanmadan once EKLE butonuna basip konumu kaydedin.");
                                }
                            }
                            else {
                                LogToUI("[HATA] Once bir oyuna baglanin!");
                            }
                        }
                        else if (cmd[0] == "ADD_COORD" && cmd.size() >= 4) {
                            auto mem = GetMem();
                            if (mem && mem->IsValid()) {
                                std::string eksen = cmd[1];
                                float eklenecek = 0.0f;
                                if (!SafeStof(cmd[3], eklenecek)) {
                                    LogToUI("[HATA] Gecersiz adim degeri: " + cmd[3]);
                                    continue;
                                }
                                uintptr_t addr = ResolvePointer(mem, cmd[2]);

                                if (addr != 0) {
                                    float suankiDeger = mem->Read<float>(addr);
                                    float yeniDeger = suankiDeger + eklenecek;

                                    mem->Write<float>(addr, yeniDeger);
                                    mem->Write<float>(addr, yeniDeger);

                                    LogToUI("[KOORDİNAT] " + eksen + " eksenine uygulandi. (Yeni: " + std::to_string(yeniDeger) + ")");
                                }
                                else {
                                    LogToUI("[HATA] Gecersiz Pointer adresi!");
                                }
                            }
                            else {
                                LogToUI("[HATA] Once bir oyuna baglanin!");
                            }
                        }
                        else if (cmd[0] == "WRITE_MONEY" && cmd.size() >= 3) {
                            auto mem = GetMem();
                            int val = 0;
                            if (!SafeStoi(cmd[2], val)) {
                                LogToUI("[HATA] Gecersiz para miktari: " + cmd[2]);
                                continue;
                            }
                            if (mem && mem->IsValid()) {
                                uintptr_t addr = ResolvePointer(mem, cmd[1]);
                                if (addr != 0) {
                                    mem->Write<int>(addr, val);
                                    LogToUI("[BELLEK] Para yazildi: " + std::to_string(val));
                                }
                                else {
                                    LogToUI("[HATA] Gecersiz para adresi!");
                                }
                            }
                            else {
                                LogToUI("[HATA] Once bir oyuna baglanin!");
                            }
                        }
                        else if (cmd[0] == "ADD_MONEY" && cmd.size() >= 3) {
                            auto mem = GetMem();
                            int val = 0;
                            if (!SafeStoi(cmd[2], val)) {
                                LogToUI("[HATA] Gecersiz para miktari: " + cmd[2]);
                                continue;
                            }
                            if (mem && mem->IsValid()) {
                                uintptr_t addr = ResolvePointer(mem, cmd[1]);
                                if (addr != 0) {
                                    mem->Write<int>(addr, mem->Read<int>(addr) + val);
                                    LogToUI("[BELLEK] Paraya eklendi: +" + std::to_string(val));
                                }
                                else {
                                    LogToUI("[HATA] Gecersiz para adresi!");
                                }
                            }
                            else {
                                LogToUI("[HATA] Once bir oyuna baglanin!");
                            }
                        }
                        else if (cmd[0] == "GODMODE_TOGGLE") {
                            bool nextState = !Config::godMode.load();
                            Config::godMode.store(nextState);
                            LogToUI(std::string("[BELLEK] God Mode: ") + (nextState ? "ACIK" : "KAPALI"));
                        }
                        else if (cmd[0] == "UPDATE_GODMODE" && cmd.size() >= 3) {
                            auto mem = GetMem();
                            uintptr_t resolved = (mem && mem->IsValid()) ? ResolvePointer(mem, cmd[1]) : ParseHex(cmd[1]);
                            Config::addrGodHealth.store(resolved);
                            int hp = 100;
                            if (SafeStoi(cmd[2], hp)) {
                                Config::godHealthValue.store(hp);
                            }
                        }
                        else if (cmd[0] == "AUTOCLICK") {
                            if (cmd.size() >= 3 && cmd[1] == "ON") {
                                int ms = 50;
                                if (!SafeStoi(cmd[2], ms) || ms < 1) ms = 50;
                                Config::clickInterval.store(ms);
                                Config::autoClick.store(true);
                                LogToUI("[MAKRO] Oto-Tiklayici ACIK (" + std::to_string(ms) + "ms)");
                            }
                            else {
                                Config::autoClick.store(false);
                                LogToUI("[MAKRO] Oto-Tiklayici KAPALI");
                            }
                        }
                        else if (cmd[0] == "HOLD_L" && cmd.size() >= 2) {
                            bool on = (cmd[1] == "ON");
                            Config::holdLeft.store(on);
                            if (on) {
                                mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
                                LogToUI("[MAKRO] Sol Click Basili: ACIK");
                            }
                            else {
                                mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
                                LogToUI("[MAKRO] Sol Click Basili: KAPALI");
                            }
                        }
                        else if (cmd[0] == "HOLD_R" && cmd.size() >= 2) {
                            bool on = (cmd[1] == "ON");
                            Config::holdRight.store(on);
                            if (on) {
                                mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
                                LogToUI("[MAKRO] Sag Click Basili: ACIK");
                            }
                            else {
                                mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
                                LogToUI("[MAKRO] Sag Click Basili: KAPALI");
                            }
                        }
                        else if (rawCmd.find("LUA_RUN:") == 0) {
                            std::string path = rawCmd.substr(8);
                            std::ifstream checkFile(path);
                            if (!checkFile.is_open()) {
                                LogToUI("[LUA HATA] Script dosyasi okunamadi: " + path);
                                continue;
                            }
                            checkFile.close();

                            std::lock_guard<std::mutex> lock(luaMutex);
                            if (luaThread.joinable()) {
                                isLuaRunning.store(false);
                                luaThread.join();
                            }
                            luaThread = std::thread(RunLuaScriptThread, path);
                            LogToUI("[LUA] Script baslatildi.");
                        }

                        else if (cmd[0] == "LAG_START" && cmd.size() >= 6) {
                            int dir = 1, lat = 0, jit = 0, loss = 0;
                            if (SafeStoi(cmd[2], dir) && SafeStoi(cmd[3], lat) && SafeStoi(cmd[4], jit) && SafeStoi(cmd[5], loss)) {
                                g_NetSim.targetIP = cmd[1];
                                g_NetSim.directionMode = dir;
                                g_NetSim.currentLatency = lat;
                                g_NetSim.currentJitter = jit;
                                g_NetSim.currentLoss = loss;
                                if (g_NetSim.Start()) {
                                    LogToUI("[C++] LAG_START komutu ulasti! Surucu aktif.");
                                }
                            }
                            else {
                                LogToUI("[HATA] LAG_START parametreleri gecersiz!");
                            }
                        }
                        else if (cmd[0] == "LAG_UPDATE" && cmd.size() >= 4) {
                            int lat = 0, jit = 0, loss = 0;
                            if (SafeStoi(cmd[1], lat) && SafeStoi(cmd[2], jit) && SafeStoi(cmd[3], loss)) {
                                g_NetSim.currentLatency = lat;
                                g_NetSim.currentJitter = jit;
                                g_NetSim.currentLoss = loss;
                            }
                        }
                        else if (cmd[0] == "LAG_STOP") {
                            LogToUI("[C++] LAG_STOP komutu ulasti! Motor kapatiliyor...");
                            g_NetSim.Stop();
                        }

                        else if (cmd[0] == "LUA_STOP") {
                            isLuaRunning.store(false);
                        }

                        else if (rawCmd.find("SCAN_FIRST|") == 0) {
                            auto p = SplitStr(rawCmd, '|');
                            if (p.size() >= 20) {
                                auto mem = GetMem();
                                MemoryScanner::ScanOptions opt;
                                opt.type = MemoryScanner::ParseType(p[1]);
                                opt.mode = p[2];
                                opt.isHex = (p[3] == "1");
                                opt.isNot = (p[4] == "1");
                                int rInt = 0; if (SafeStoi(p[5], rInt)) opt.rounding = static_cast<MemoryScanner::RoundingType>(rInt);
                                opt.caseSensitive = (p[6] == "1");
                                opt.utf16 = (p[7] == "1");
                                opt.startAddr = ParseHex(p[8]);
                                opt.stopAddr = ParseHex(p[9]);
                                int wP = 2, xP = 0, cP = 1;
                                SafeStoi(p[10], wP); SafeStoi(p[11], xP); SafeStoi(p[12], cP);
                                opt.prefWritable = static_cast<MemoryScanner::RegionPref>(wP);
                                opt.prefExecutable = static_cast<MemoryScanner::RegionPref>(xP);
                                opt.prefCopyOnWrite = static_cast<MemoryScanner::RegionPref>(cP);
                                opt.scanPrivate = (p[13] == "1");
                                opt.scanImage = (p[14] == "1");
                                opt.scanMapped = (p[15] == "1");
                                opt.fastScan = (p[16] == "1");
                                opt.fastMethod = (p[17] == "1") ? MemoryScanner::FastScanMethod::LastDigits : MemoryScanner::FastScanMethod::Aligned;
                                if (opt.fastMethod == MemoryScanner::FastScanMethod::LastDigits) {
                                    std::string dig = p[18];
                                    opt.lastDigitsVal = ParseHex(dig);
                                    size_t hexLen = dig.size();
                                    opt.lastDigitsMask = (hexLen >= 16) ? ~0ULL : ((1ULL << (hexLen * 4)) - 1ULL);
                                }
                                else {
                                    int al = 4;
                                    if (SafeStoi(p[18], al) && al >= 1) opt.alignment = static_cast<size_t>(al);
                                }
                                opt.pauseWhileScanning = (p[19] == "1");
                                opt.valStr = (p.size() >= 21) ? p[20] : "";
                                opt.val2Str = (p.size() >= 22) ? p[21] : "";
                                g_Scanner.FirstScan(mem, opt);
                            }
                        }

                        else if (rawCmd.find("SCAN_NEXT|") == 0) {
                            auto p = SplitStr(rawCmd, '|');
                            if (p.size() >= 6) {
                                auto mem = GetMem();
                                MemoryScanner::ScanOptions opt;
                                opt.mode = p[1];
                                opt.isHex = (p[2] == "1");
                                opt.isNot = (p[3] == "1");
                                int rInt = 0; if (SafeStoi(p[4], rInt)) opt.rounding = static_cast<MemoryScanner::RoundingType>(rInt);
                                opt.pauseWhileScanning = (p[5] == "1");
                                opt.valStr = (p.size() >= 7) ? p[6] : "";
                                opt.val2Str = (p.size() >= 8) ? p[7] : "";
                                g_Scanner.NextScan(mem, opt);
                            }
                        }
                        else if (cmd[0] == "SCAN_UNDO") {
                            auto mem = GetMem();
                            g_Scanner.Undo(mem);
                        }
                        else if (cmd[0] == "SCAN_REFRESH") {
                            auto mem = GetMem();
                            g_Scanner.Refresh(mem);
                        }
                        else if (cmd[0] == "SCAN_RESET") {
                            g_Scanner.Reset();
                        }
                        else if (cmd[0] == "SCAN_PEEK_XYZ" && cmd.size() >= 2) {
                            auto mem = GetMem();
                            g_Scanner.PeekXYZ(mem, ParseHex(cmd[1]));
                        }

                        else if (cmd[0] == "MEM_WRITE" && cmd.size() >= 4) {
                            auto mem = GetMem();
                            if (!mem || !mem->IsValid()) {
                                LogToUI("[MEMORY] Attach to a process first!");
                                continue;
                            }
                            std::string type = cmd[1];
                            uintptr_t a = ResolvePointer(mem, cmd[2]);
                            if (a == 0) {
                                LogToUI("[MEMORY] Invalid address: " + cmd[2]);
                                continue;
                            }
                            if (type == "FLOAT") {
                                float fv = 0.0f;
                                if (SafeStof(cmd[3], fv)) {
                                    mem->Write<float>(a, fv);
                                    LogToUI("[MEMORY] Wrote float " + cmd[3]);
                                }
                            }
                            else if (type == "DOUBLE") {
                                double dv = 0.0;
                                if (SafeStod(cmd[3], dv)) {
                                    mem->Write<double>(a, dv);
                                    LogToUI("[MEMORY] Wrote double " + cmd[3]);
                                }
                            }
                            else {
                                int iv = 0;
                                if (SafeStoi(cmd[3], iv)) {
                                    mem->Write<int32_t>(a, iv);
                                    LogToUI("[MEMORY] Wrote int " + std::to_string(iv));
                                }
                            }
                        }
                        else if (cmd[0] == "MEM_LOCK" && cmd.size() >= 5) {
                            std::lock_guard<std::mutex> lock(g_lockedMutex);
                            g_lockedEntries[cmd[1]] = { cmd[3], cmd[2], cmd[4] };
                        }
                        else if (cmd[0] == "MEM_UNLOCK" && cmd.size() >= 2) {
                            std::lock_guard<std::mutex> lock(g_lockedMutex);
                            g_lockedEntries.erase(cmd[1]);
                        }
                        else if (cmd[0] == "MEM_CLEAR_LOCKS") {
                            std::lock_guard<std::mutex> lock(g_lockedMutex);
                            g_lockedEntries.clear();
                        }
                        else if (rawCmd.find("MEM_READ_BATCH:") == 0) {
                            auto mem = GetMem();
                            std::string body = rawCmd.substr(15);
                            std::vector<std::string> items = SplitStr(body, ';');
                            std::ostringstream oss;
                            oss << "__MEMLIVE__:";
                            bool first = true;
                            for (const auto& item : items) {
                                if (item.empty()) continue;
                                std::vector<std::string> parts = SplitStr(item, ',');
                                if (parts.size() < 3) continue;
                                if (!first) oss << ";";
                                first = false;
                                oss << parts[0] << "=";
                                if (!mem || !mem->IsValid() || parts[2].empty() || parts[2] == "0x0" || parts[2] == "0") {
                                    oss << "--";
                                    continue;
                                }
                                uintptr_t a = ResolvePointer(mem, parts[2], true);
                                if (a == 0) {
                                    oss << "ERR";
                                    continue;
                                }
                                if (parts[1] == "FLOAT") {
                                    float fv = mem->Read<float>(a);
                                    if (std::isfinite(fv)) oss << std::fixed << std::setprecision(2) << fv;
                                    else oss << "NaN";
                                }
                                else if (parts[1] == "DOUBLE") {
                                    double dv = mem->Read<double>(a);
                                    if (std::isfinite(dv)) oss << std::fixed << std::setprecision(2) << dv;
                                    else oss << "NaN";
                                }
                                else {
                                    oss << mem->Read<int32_t>(a);
                                }
                            }
                            LogToUI(oss.str());
                        }
                        else if (rawCmd.find("READ_LIVE:") == 0) {
                            auto mem = GetMem();
                            std::string body = rawCmd.substr(10);
                            std::vector<std::string> ptrs = SplitStr(body, ';');
                            std::ostringstream oss;
                            oss << "__LIVE__:";
                            for (size_t i = 0; i < ptrs.size(); ++i) {
                                if (i > 0) oss << ";";
                                if (!mem || !mem->IsValid() || ptrs[i].empty() || ptrs[i] == "0x0" || ptrs[i] == "0") {
                                    oss << "--";
                                    continue;
                                }
                                uintptr_t a = ResolvePointer(mem, ptrs[i], true);
                                if (a == 0) {
                                    oss << "ERR";
                                    continue;
                                }
                                if (i < 3) {
                                    float fv = mem->Read<float>(a);
                                    if (std::isfinite(fv)) {
                                        oss << std::fixed << std::setprecision(2) << fv;
                                    }
                                    else {
                                        oss << "NaN";
                                    }
                                }
                                else {
                                    int32_t iv = mem->Read<int32_t>(a);
                                    oss << iv;
                                }
                            }
                            LogToUI(oss.str());
                        }
                    }
                }
            }
            DisconnectNamedPipe(hPipe);
            CloseHandle(hPipe);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void GodModeThread() {
    while (Config::isRunning.load()) {
        auto mem = GetMem();
        if (mem && mem->IsValid()) {
            if (Config::godMode.load()) {
                uintptr_t addr = Config::addrGodHealth.load();
                if (addr != 0) {
                    mem->Write<int>(addr, Config::godHealthValue.load());
                }
            }

            std::vector<LockedMemEntry> snapshot;
            {
                std::lock_guard<std::mutex> lock(g_lockedMutex);
                snapshot.reserve(g_lockedEntries.size());
                for (const auto& kv : g_lockedEntries) {
                    snapshot.push_back(kv.second);
                }
            }

            for (const auto& entry : snapshot) {
                uintptr_t a = ResolvePointer(mem, entry.addrStr, true);
                if (a == 0) continue;
                if (entry.type == "FLOAT") {
                    float fv = 0.0f;
                    if (SafeStof(entry.valStr, fv)) mem->Write<float>(a, fv);
                }
                else if (entry.type == "DOUBLE") {
                    double dv = 0.0;
                    if (SafeStod(entry.valStr, dv)) mem->Write<double>(a, dv);
                }
                else {
                    int iv = 0;
                    if (SafeStoi(entry.valStr, iv)) mem->Write<int32_t>(a, iv);
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

int main() {
    HWND consoleWnd = GetConsoleWindow();
    if (consoleWnd != NULL) ShowWindow(consoleWnd, SW_HIDE);

    LogToUI("NullShift Core Engine started. Standby mode.");

    std::thread(PipeServerThread).detach();
    std::thread(GodModeThread).detach();
    std::thread(ClickerThread).detach();
    std::thread(HeartbeatThread).detach();

    while (Config::isRunning.load()) {
        if (GetAsyncKeyState(VK_END) & 1) Config::isRunning.store(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    SafeCleanup();

    {
        std::lock_guard<std::mutex> lock(luaMutex);
        if (luaThread.joinable()) {
            isLuaRunning.store(false);
            luaThread.join();
        }
    }

    return 0;
}

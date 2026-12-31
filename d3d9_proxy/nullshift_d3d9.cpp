#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <cstdint>
#include <cstring>
#include <mutex>

#pragma pack(push, 1)
struct NullShiftGfxSharedConfig {
    uint32_t magic;
    uint32_t enabled;
    uint32_t featFillModeNonSolid;
    uint32_t featWideLines;
    uint32_t featDepthClamp;
    uint32_t featDepthBiasClamp;
    uint32_t featSamplerAnisotropy;
    uint32_t featSampleRateShading;
    uint32_t featLogicOp;
    uint32_t featAlphaToOne;
    int32_t polygonMode;
    int32_t cullMode;
    int32_t frontFace;
    float lineWidth;
    int32_t depthClampMode;
    int32_t depthTestMode;
    int32_t depthWriteMode;
    uint32_t rasterizerDiscard;
    uint32_t depthBiasEnable;
    float depthBiasConstant;
    float depthBiasSlope;
    uint32_t colorWriteMask;
    int32_t logicOpMode;
    uint32_t sampleShadingEnable;
    float minSampleShading;
    uint32_t alphaToCoverage;
};
#pragma pack(pop)

typedef IDirect3D9* (WINAPI* PFN_Direct3DCreate9)(UINT);
typedef HRESULT (WINAPI* PFN_Direct3DCreate9Ex)(UINT, IDirect3D9Ex**);
typedef int (WINAPI* PFN_D3DPERF_BeginEvent)(D3DCOLOR, LPCWSTR);
typedef int (WINAPI* PFN_D3DPERF_EndEvent)(void);
typedef DWORD (WINAPI* PFN_D3DPERF_GetStatus)(void);
typedef BOOL (WINAPI* PFN_D3DPERF_QueryRepeatFrame)(void);
typedef void (WINAPI* PFN_D3DPERF_SetMarker)(D3DCOLOR, LPCWSTR);
typedef void (WINAPI* PFN_D3DPERF_SetOptions)(DWORD);
typedef void (WINAPI* PFN_D3DPERF_SetRegion)(D3DCOLOR, LPCWSTR);

typedef HRESULT (STDMETHODCALLTYPE* PFN_CreateDevice)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
typedef HRESULT (STDMETHODCALLTYPE* PFN_CreateDeviceEx)(IDirect3D9Ex*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*, IDirect3DDevice9Ex**);
typedef HRESULT (STDMETHODCALLTYPE* PFN_EndScene)(IDirect3DDevice9*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_SetRenderState)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawIndexedPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawIndexedPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT, const void*, UINT);

static HMODULE g_realD3D9 = nullptr;
static PFN_Direct3DCreate9 g_origCreate9 = nullptr;
static PFN_Direct3DCreate9Ex g_origCreate9Ex = nullptr;
static PFN_D3DPERF_BeginEvent g_origBeginEvent = nullptr;
static PFN_D3DPERF_EndEvent g_origEndEvent = nullptr;
static PFN_D3DPERF_GetStatus g_origGetStatus = nullptr;
static PFN_D3DPERF_QueryRepeatFrame g_origQueryRepeat = nullptr;
static PFN_D3DPERF_SetMarker g_origSetMarker = nullptr;
static PFN_D3DPERF_SetOptions g_origSetOptions = nullptr;
static PFN_D3DPERF_SetRegion g_origSetRegion = nullptr;

static PFN_CreateDevice g_origCreateDevice = nullptr;
static PFN_CreateDeviceEx g_origCreateDeviceEx = nullptr;
static PFN_EndScene g_origEndScene = nullptr;
static PFN_SetRenderState g_origSetRenderState = nullptr;
static PFN_DrawPrimitive g_origDrawPrimitive = nullptr;
static PFN_DrawIndexedPrimitive g_origDrawIndexedPrimitive = nullptr;
static PFN_DrawPrimitiveUP g_origDrawPrimitiveUP = nullptr;
static PFN_DrawIndexedPrimitiveUP g_origDrawIndexedPrimitiveUP = nullptr;

static std::mutex g_hookMutex;
static NullShiftGfxSharedConfig g_cfg{};
static bool g_cfgValid = false;

static void EnsureRealD3D9Loaded() {
    if (g_realD3D9) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    if (g_realD3D9) return;

    wchar_t sysDir[MAX_PATH]{};
    GetSystemDirectoryW(sysDir, MAX_PATH);
    wchar_t fullPath[MAX_PATH]{};
    wsprintfW(fullPath, L"%s\\d3d9.dll", sysDir);
    g_realD3D9 = LoadLibraryW(fullPath);
    if (!g_realD3D9) return;

    g_origCreate9 = (PFN_Direct3DCreate9)GetProcAddress(g_realD3D9, "Direct3DCreate9");
    g_origCreate9Ex = (PFN_Direct3DCreate9Ex)GetProcAddress(g_realD3D9, "Direct3DCreate9Ex");
    g_origBeginEvent = (PFN_D3DPERF_BeginEvent)GetProcAddress(g_realD3D9, "D3DPERF_BeginEvent");
    g_origEndEvent = (PFN_D3DPERF_EndEvent)GetProcAddress(g_realD3D9, "D3DPERF_EndEvent");
    g_origGetStatus = (PFN_D3DPERF_GetStatus)GetProcAddress(g_realD3D9, "D3DPERF_GetStatus");
    g_origQueryRepeat = (PFN_D3DPERF_QueryRepeatFrame)GetProcAddress(g_realD3D9, "D3DPERF_QueryRepeatFrame");
    g_origSetMarker = (PFN_D3DPERF_SetMarker)GetProcAddress(g_realD3D9, "D3DPERF_SetMarker");
    g_origSetOptions = (PFN_D3DPERF_SetOptions)GetProcAddress(g_realD3D9, "D3DPERF_SetOptions");
    g_origSetRegion = (PFN_D3DPERF_SetRegion)GetProcAddress(g_realD3D9, "D3DPERF_SetRegion");
}

static void RefreshSharedConfig() {
    HANDLE hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\NullShiftVulkanConfig");
    if (!hMap) {
        hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Global\\NullShiftVulkanConfig");
    }
    if (!hMap) {
        g_cfgValid = false;
        return;
    }
    const void* view = MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, sizeof(NullShiftGfxSharedConfig));
    if (view) {
        NullShiftGfxSharedConfig tmp{};
        std::memcpy(&tmp, view, sizeof(NullShiftGfxSharedConfig));
        UnmapViewOfFile(view);
        if (tmp.magic == 0x4E53564Bu && tmp.enabled != 0) {
            g_cfg = tmp;
            g_cfgValid = true;
        } else {
            g_cfgValid = false;
        }
    } else {
        g_cfgValid = false;
    }
    CloseHandle(hMap);
}

static DWORD FloatToDword(float f) {
    DWORD d = 0;
    std::memcpy(&d, &f, sizeof(DWORD));
    return d;
}

static void ApplyOverridesToDevice(IDirect3DDevice9* dev) {
    if (!g_cfgValid || !dev || !g_origSetRenderState) return;

    if (g_cfg.polygonMode == 0) g_origSetRenderState(dev, D3DRS_FILLMODE, D3DFILL_SOLID);
    else if (g_cfg.polygonMode == 1) g_origSetRenderState(dev, D3DRS_FILLMODE, D3DFILL_WIREFRAME);
    else if (g_cfg.polygonMode == 2) g_origSetRenderState(dev, D3DRS_FILLMODE, D3DFILL_POINT);

    if (g_cfg.cullMode == 0) g_origSetRenderState(dev, D3DRS_CULLMODE, D3DCULL_NONE);
    else if (g_cfg.cullMode == 1) g_origSetRenderState(dev, D3DRS_CULLMODE, D3DCULL_CW);
    else if (g_cfg.cullMode == 2) g_origSetRenderState(dev, D3DRS_CULLMODE, D3DCULL_CCW);

    if (g_cfg.depthTestMode == 1) g_origSetRenderState(dev, D3DRS_ZENABLE, D3DZB_TRUE);
    else if (g_cfg.depthTestMode == 2) g_origSetRenderState(dev, D3DRS_ZENABLE, D3DZB_FALSE);

    if (g_cfg.depthWriteMode == 1) g_origSetRenderState(dev, D3DRS_ZWRITEENABLE, TRUE);
    else if (g_cfg.depthWriteMode == 2) g_origSetRenderState(dev, D3DRS_ZWRITEENABLE, FALSE);

    if (g_cfg.depthBiasEnable) {
        g_origSetRenderState(dev, D3DRS_DEPTHBIAS, FloatToDword(g_cfg.depthBiasConstant * -0.0001f));
        g_origSetRenderState(dev, D3DRS_SLOPESCALEDEPTHBIAS, FloatToDword(g_cfg.depthBiasSlope * -0.5f));
    }

    if (g_cfg.colorWriteMask != 0x0Fu) {
        g_origSetRenderState(dev, D3DRS_COLORWRITEENABLE, g_cfg.colorWriteMask & 0x0Fu);
    }

    if (g_cfg.alphaToCoverage) {
        g_origSetRenderState(dev, D3DRS_MULTISAMPLEANTIALIAS, TRUE);
    }
}

static bool PatchVTableSlot(void** vtable, int index, void* hookFn, void** origOut) {
    if (!vtable || vtable[index] == hookFn) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    if (origOut && *origOut == nullptr) {
        *origOut = vtable[index];
    }
    vtable[index] = hookFn;
    VirtualProtect(&vtable[index], sizeof(void*), oldProt, &oldProt);
    return true;
}

static HRESULT STDMETHODCALLTYPE HookEndScene(IDirect3DDevice9* dev) {
    RefreshSharedConfig();
    return g_origEndScene(dev);
}

static HRESULT STDMETHODCALLTYPE HookSetRenderState(IDirect3DDevice9* dev, D3DRENDERSTATETYPE state, DWORD value) {
    if (g_cfgValid) {
        if (state == D3DRS_FILLMODE) {
            if (g_cfg.polygonMode == 0) value = D3DFILL_SOLID;
            else if (g_cfg.polygonMode == 1) value = D3DFILL_WIREFRAME;
            else if (g_cfg.polygonMode == 2) value = D3DFILL_POINT;
        } else if (state == D3DRS_CULLMODE) {
            if (g_cfg.cullMode == 0) value = D3DCULL_NONE;
            else if (g_cfg.cullMode == 1) value = D3DCULL_CW;
            else if (g_cfg.cullMode == 2) value = D3DCULL_CCW;
        } else if (state == D3DRS_ZENABLE) {
            if (g_cfg.depthTestMode == 1) value = D3DZB_TRUE;
            else if (g_cfg.depthTestMode == 2) value = D3DZB_FALSE;
        } else if (state == D3DRS_ZWRITEENABLE) {
            if (g_cfg.depthWriteMode == 1) value = TRUE;
            else if (g_cfg.depthWriteMode == 2) value = FALSE;
        } else if (state == D3DRS_COLORWRITEENABLE && g_cfg.colorWriteMask != 0x0Fu) {
            value &= (g_cfg.colorWriteMask & 0x0Fu);
        }
    }
    return g_origSetRenderState(dev, state, value);
}

static HRESULT STDMETHODCALLTYPE HookDrawPrimitive(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, UINT startV, UINT primCount) {
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyOverridesToDevice(dev);
    }
    return g_origDrawPrimitive(dev, pt, startV, primCount);
}

static HRESULT STDMETHODCALLTYPE HookDrawIndexedPrimitive(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, INT baseV, UINT minV, UINT numV, UINT startI, UINT primCount) {
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyOverridesToDevice(dev);
    }
    return g_origDrawIndexedPrimitive(dev, pt, baseV, minV, numV, startI, primCount);
}

static HRESULT STDMETHODCALLTYPE HookDrawPrimitiveUP(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, UINT primCount, const void* data, UINT stride) {
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyOverridesToDevice(dev);
    }
    return g_origDrawPrimitiveUP(dev, pt, primCount, data, stride);
}

static HRESULT STDMETHODCALLTYPE HookDrawIndexedPrimitiveUP(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, UINT minV, UINT numV, UINT primCount, const void* idxData, D3DFORMAT idxFmt, const void* vData, UINT stride) {
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyOverridesToDevice(dev);
    }
    return g_origDrawIndexedPrimitiveUP(dev, pt, minV, numV, primCount, idxData, idxFmt, vData, stride);
}

static void HookDeviceVTable(IDirect3DDevice9* dev) {
    if (!dev) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    void** vt = *(void***)dev;
    PatchVTableSlot(vt, 42, (void*)HookEndScene, (void**)&g_origEndScene);
    PatchVTableSlot(vt, 57, (void*)HookSetRenderState, (void**)&g_origSetRenderState);
    PatchVTableSlot(vt, 81, (void*)HookDrawPrimitive, (void**)&g_origDrawPrimitive);
    PatchVTableSlot(vt, 82, (void*)HookDrawIndexedPrimitive, (void**)&g_origDrawIndexedPrimitive);
    PatchVTableSlot(vt, 83, (void*)HookDrawPrimitiveUP, (void**)&g_origDrawPrimitiveUP);
    PatchVTableSlot(vt, 84, (void*)HookDrawIndexedPrimitiveUP, (void**)&g_origDrawIndexedPrimitiveUP);
    RefreshSharedConfig();
}

static HRESULT STDMETHODCALLTYPE HookCreateDevice(
    IDirect3D9* self, UINT adapter, D3DDEVTYPE devType, HWND focusWnd,
    DWORD behaviorFlags, D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** outDev)
{
    HRESULT hr = g_origCreateDevice(self, adapter, devType, focusWnd, behaviorFlags, pp, outDev);
    if (SUCCEEDED(hr) && outDev && *outDev) {
        HookDeviceVTable(*outDev);
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE HookCreateDeviceEx(
    IDirect3D9Ex* self, UINT adapter, D3DDEVTYPE devType, HWND focusWnd,
    DWORD behaviorFlags, D3DPRESENT_PARAMETERS* pp, D3DDISPLAYMODEEX* mode, IDirect3DDevice9Ex** outDev)
{
    HRESULT hr = g_origCreateDeviceEx(self, adapter, devType, focusWnd, behaviorFlags, pp, mode, outDev);
    if (SUCCEEDED(hr) && outDev && *outDev) {
        HookDeviceVTable(*outDev);
    }
    return hr;
}

extern "C" {

IDirect3D9* WINAPI Direct3DCreate9(UINT SDKVersion) {
    EnsureRealD3D9Loaded();
    if (!g_origCreate9) return nullptr;
    IDirect3D9* d3d = g_origCreate9(SDKVersion);
    if (d3d) {
        std::lock_guard<std::mutex> lock(g_hookMutex);
        void** vt = *(void***)d3d;
        PatchVTableSlot(vt, 16, (void*)HookCreateDevice, (void**)&g_origCreateDevice);
    }
    return d3d;
}

HRESULT WINAPI Direct3DCreate9Ex(UINT SDKVersion, IDirect3D9Ex** ppD3D) {
    EnsureRealD3D9Loaded();
    if (!g_origCreate9Ex) return E_FAIL;
    HRESULT hr = g_origCreate9Ex(SDKVersion, ppD3D);
    if (SUCCEEDED(hr) && ppD3D && *ppD3D) {
        std::lock_guard<std::mutex> lock(g_hookMutex);
        void** vt = *(void***)(*ppD3D);
        PatchVTableSlot(vt, 16, (void*)HookCreateDevice, (void**)&g_origCreateDevice);
        PatchVTableSlot(vt, 20, (void*)HookCreateDeviceEx, (void**)&g_origCreateDeviceEx);
    }
    return hr;
}

int WINAPI D3DPERF_BeginEvent(D3DCOLOR col, LPCWSTR wszName) {
    EnsureRealD3D9Loaded();
    return g_origBeginEvent ? g_origBeginEvent(col, wszName) : 0;
}

int WINAPI D3DPERF_EndEvent(void) {
    EnsureRealD3D9Loaded();
    return g_origEndEvent ? g_origEndEvent() : 0;
}

DWORD WINAPI D3DPERF_GetStatus(void) {
    EnsureRealD3D9Loaded();
    return g_origGetStatus ? g_origGetStatus() : 0;
}

BOOL WINAPI D3DPERF_QueryRepeatFrame(void) {
    EnsureRealD3D9Loaded();
    return g_origQueryRepeat ? g_origQueryRepeat() : FALSE;
}

void WINAPI D3DPERF_SetMarker(D3DCOLOR col, LPCWSTR wszName) {
    EnsureRealD3D9Loaded();
    if (g_origSetMarker) g_origSetMarker(col, wszName);
}

void WINAPI D3DPERF_SetOptions(DWORD dwOptions) {
    EnsureRealD3D9Loaded();
    if (g_origSetOptions) g_origSetOptions(dwOptions);
}

void WINAPI D3DPERF_SetRegion(D3DCOLOR col, LPCWSTR wszName) {
    EnsureRealD3D9Loaded();
    if (g_origSetRegion) g_origSetRegion(col, wszName);
}

}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

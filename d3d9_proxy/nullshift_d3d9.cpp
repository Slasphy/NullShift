#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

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
typedef HRESULT (STDMETHODCALLTYPE* PFN_EndScene)(IDirect3DDevice9*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_SetRenderState)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawIndexedPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_DrawIndexedPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT, const void*, UINT);

struct PatchedSlot {
    void** vtable;
    int index;
    void* origFn;
};

static HMODULE g_selfModule = nullptr;
static std::mutex g_hookMutex;
static std::vector<PatchedSlot> g_patchedSlots;
static PFN_EndScene g_origEndScene = nullptr;
static PFN_SetRenderState g_origSetRenderState = nullptr;
static PFN_DrawPrimitive g_origDrawPrimitive = nullptr;
static PFN_DrawIndexedPrimitive g_origDrawIndexedPrimitive = nullptr;
static PFN_DrawPrimitiveUP g_origDrawPrimitiveUP = nullptr;
static PFN_DrawIndexedPrimitiveUP g_origDrawIndexedPrimitiveUP = nullptr;

static NullShiftGfxSharedConfig g_cfg{};
static volatile LONG g_cfgValid = 0;
static volatile LONG g_shuttingDown = 0;

static void RefreshSharedConfig() {
    HANDLE hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\NullShiftVulkanConfig");
    if (!hMap) {
        hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Global\\NullShiftVulkanConfig");
    }
    if (!hMap) {
        InterlockedExchange(&g_cfgValid, 0);
        return;
    }
    const void* view = MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, sizeof(NullShiftGfxSharedConfig));
    if (view) {
        NullShiftGfxSharedConfig tmp{};
        std::memcpy(&tmp, view, sizeof(NullShiftGfxSharedConfig));
        UnmapViewOfFile(view);
        if (tmp.magic == 0x4E53564Bu && tmp.enabled == 1u) {
            g_cfg = tmp;
            InterlockedExchange(&g_cfgValid, 1);
        } else if (tmp.magic == 0x4E53564Bu && tmp.enabled == 2u) {
            InterlockedExchange(&g_cfgValid, 0);
            InterlockedExchange(&g_shuttingDown, 1);
        } else {
            InterlockedExchange(&g_cfgValid, 0);
        }
    } else {
        InterlockedExchange(&g_cfgValid, 0);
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
    void* orig = vtable[index];
    if (origOut && *origOut == nullptr) {
        *origOut = orig;
    }
    vtable[index] = hookFn;
    VirtualProtect(&vtable[index], sizeof(void*), oldProt, &oldProt);
    g_patchedSlots.push_back({ vtable, index, orig });
    return true;
}

static void RestoreAllVTables() {
    std::lock_guard<std::mutex> lock(g_hookMutex);
    for (auto it = g_patchedSlots.rbegin(); it != g_patchedSlots.rend(); ++it) {
        DWORD oldProt = 0;
        if (VirtualProtect(&it->vtable[it->index], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt)) {
            it->vtable[it->index] = it->origFn;
            VirtualProtect(&it->vtable[it->index], sizeof(void*), oldProt, &oldProt);
        }
    }
    g_patchedSlots.clear();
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
}

static bool AttachToLoadedD3D9() {
    HMODULE hD3D9 = GetModuleHandleW(L"d3d9.dll");
    if (!hD3D9) return false;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = g_selfModule;
    wc.lpszClassName = L"NullShiftD3D9DummyCls";
    RegisterClassExW(&wc);

    HWND hWnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, g_selfModule, nullptr);
    if (!hWnd) {
        UnregisterClassW(wc.lpszClassName, g_selfModule);
        return false;
    }

    bool hookedAny = false;
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = hWnd;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;

    auto pCreate9 = (PFN_Direct3DCreate9)GetProcAddress(hD3D9, "Direct3DCreate9");
    if (pCreate9) {
        IDirect3D9* d3d = pCreate9(D3D_SDK_VERSION);
        if (d3d) {
            IDirect3DDevice9* dev = nullptr;
            if (SUCCEEDED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT, &pp, &dev)) && dev) {
                HookDeviceVTable(dev);
                dev->Release();
                hookedAny = true;
            }
            d3d->Release();
        }
    }

    auto pCreate9Ex = (PFN_Direct3DCreate9Ex)GetProcAddress(hD3D9, "Direct3DCreate9Ex");
    if (pCreate9Ex) {
        IDirect3D9Ex* d3dEx = nullptr;
        if (SUCCEEDED(pCreate9Ex(D3D_SDK_VERSION, &d3dEx)) && d3dEx) {
            IDirect3DDevice9Ex* devEx = nullptr;
            if (SUCCEEDED(d3dEx->CreateDeviceEx(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT, &pp, nullptr, &devEx)) && devEx) {
                HookDeviceVTable(devEx);
                devEx->Release();
                hookedAny = true;
            }
            d3dEx->Release();
        }
    }

    DestroyWindow(hWnd);
    UnregisterClassW(wc.lpszClassName, g_selfModule);
    return hookedAny;
}

static DWORD WINAPI LiveHookThread(LPVOID) {
    if (!AttachToLoadedD3D9()) {
        FreeLibraryAndExitThread(g_selfModule, 0);
        return 0;
    }

    RefreshSharedConfig();

    while (!g_shuttingDown) {
        Sleep(120);
        RefreshSharedConfig();
    }

    RestoreAllVTables();
    Sleep(100);
    FreeLibraryAndExitThread(g_selfModule, 0);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_selfModule = hModule;
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, LiveHookThread, nullptr, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    }
    return TRUE;
}

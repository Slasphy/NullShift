#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <d3d11.h>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_map>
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
    uint32_t liveApiFlags;
    uint32_t liveDrawCalls;
};
#pragma pack(pop)

typedef IDirect3D9* (WINAPI* PFN_Direct3DCreate9)(UINT);
typedef HRESULT (WINAPI* PFN_Direct3DCreate9Ex)(UINT, IDirect3D9Ex**);
typedef HRESULT (STDMETHODCALLTYPE* PFN_D3D9EndScene)(IDirect3DDevice9*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_D3D9SetRenderState)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
typedef HRESULT (STDMETHODCALLTYPE* PFN_D3D9DrawPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_D3D9DrawIndexedPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_D3D9DrawPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_D3D9DrawIndexedPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT, const void*, UINT);

typedef HRESULT (WINAPI* PFN_D3D11CreateDevice)(
    IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT,
    ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
typedef void (STDMETHODCALLTYPE* PFN_D3D11DrawIndexed)(ID3D11DeviceContext*, UINT, UINT, INT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11Draw)(ID3D11DeviceContext*, UINT, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11DrawIndexedInstanced)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11DrawInstanced)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11RSSetState)(ID3D11DeviceContext*, ID3D11RasterizerState*);
typedef void (STDMETHODCALLTYPE* PFN_D3D11OMSetDepthStencilState)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11OMSetBlendState)(ID3D11DeviceContext*, ID3D11BlendState*, const FLOAT[4], UINT);

struct PatchedSlot {
    void** vtable;
    int index;
    void* origFn;
};

struct D3D11DeviceCache {
    ID3D11RasterizerState* rsState = nullptr;
    ID3D11DepthStencilState* dsState = nullptr;
    ID3D11BlendState* bsState = nullptr;
    uint64_t rsKey = 0;
    uint64_t dsKey = 0;
    uint32_t bsKey = 0;
};

static HMODULE g_selfModule = nullptr;
static std::mutex g_hookMutex;
static std::vector<PatchedSlot> g_patchedSlots;

static PFN_D3D9EndScene g_origD9EndScene = nullptr;
static PFN_D3D9SetRenderState g_origD9SetRenderState = nullptr;
static PFN_D3D9DrawPrimitive g_origD9DrawPrimitive = nullptr;
static PFN_D3D9DrawIndexedPrimitive g_origD9DrawIndexedPrimitive = nullptr;
static PFN_D3D9DrawPrimitiveUP g_origD9DrawPrimitiveUP = nullptr;
static PFN_D3D9DrawIndexedPrimitiveUP g_origD9DrawIndexedPrimitiveUP = nullptr;

static PFN_D3D11DrawIndexed g_origD11DrawIndexed = nullptr;
static PFN_D3D11Draw g_origD11Draw = nullptr;
static PFN_D3D11DrawIndexedInstanced g_origD11DrawIndexedInstanced = nullptr;
static PFN_D3D11DrawInstanced g_origD11DrawInstanced = nullptr;

static std::mutex g_d11CacheMutex;
static std::unordered_map<ID3D11Device*, D3D11DeviceCache> g_d11Cache;

static NullShiftGfxSharedConfig g_cfg{};
static volatile LONG g_cfgValid = 0;
static volatile LONG g_shuttingDown = 0;
static volatile LONG g_apiFlags = 0;
static volatile LONG g_drawCounter = 0;

static void SyncSharedMemory() {
    HANDLE hMap = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, L"Local\\NullShiftVulkanConfig");
    if (!hMap) {
        hMap = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, L"Global\\NullShiftVulkanConfig");
    }
    if (!hMap) {
        InterlockedExchange(&g_cfgValid, 0);
        return;
    }
    NullShiftGfxSharedConfig* view = (NullShiftGfxSharedConfig*)MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(NullShiftGfxSharedConfig));
    if (view) {
        if (view->magic == 0x4E53564Bu) {
            view->liveApiFlags = (uint32_t)InterlockedCompareExchange(&g_apiFlags, 0, 0);
            view->liveDrawCalls = (uint32_t)InterlockedCompareExchange(&g_drawCounter, 0, 0);
            if (view->enabled == 1u) {
                std::memcpy(&g_cfg, view, sizeof(NullShiftGfxSharedConfig));
                InterlockedExchange(&g_cfgValid, 1);
            } else if (view->enabled == 2u) {
                InterlockedExchange(&g_cfgValid, 0);
                InterlockedExchange(&g_shuttingDown, 1);
            } else {
                InterlockedExchange(&g_cfgValid, 0);
            }
        } else {
            InterlockedExchange(&g_cfgValid, 0);
        }
        UnmapViewOfFile(view);
    } else {
        InterlockedExchange(&g_cfgValid, 0);
    }
    CloseHandle(hMap);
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

static DWORD FloatToDword(float f) {
    DWORD d = 0;
    std::memcpy(&d, &f, sizeof(DWORD));
    return d;
}

static void ApplyD3D9Overrides(IDirect3DDevice9* dev) {
    if (!g_cfgValid || !dev || !g_origD9SetRenderState) return;

    if (g_cfg.polygonMode == 0) g_origD9SetRenderState(dev, D3DRS_FILLMODE, D3DFILL_SOLID);
    else if (g_cfg.polygonMode == 1) g_origD9SetRenderState(dev, D3DRS_FILLMODE, D3DFILL_WIREFRAME);
    else if (g_cfg.polygonMode == 2) g_origD9SetRenderState(dev, D3DRS_FILLMODE, D3DFILL_POINT);

    if (g_cfg.cullMode == 0) g_origD9SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_NONE);
    else if (g_cfg.cullMode == 1) g_origD9SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_CW);
    else if (g_cfg.cullMode == 2) g_origD9SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_CCW);

    if (g_cfg.depthTestMode == 1) g_origD9SetRenderState(dev, D3DRS_ZENABLE, D3DZB_TRUE);
    else if (g_cfg.depthTestMode == 2) g_origD9SetRenderState(dev, D3DRS_ZENABLE, D3DZB_FALSE);

    if (g_cfg.depthWriteMode == 1) g_origD9SetRenderState(dev, D3DRS_ZWRITEENABLE, TRUE);
    else if (g_cfg.depthWriteMode == 2) g_origD9SetRenderState(dev, D3DRS_ZWRITEENABLE, FALSE);

    if (g_cfg.depthBiasEnable) {
        g_origD9SetRenderState(dev, D3DRS_DEPTHBIAS, FloatToDword(g_cfg.depthBiasConstant * -0.0001f));
        g_origD9SetRenderState(dev, D3DRS_SLOPESCALEDEPTHBIAS, FloatToDword(g_cfg.depthBiasSlope * -0.5f));
    }

    if (g_cfg.colorWriteMask != 0x0Fu) {
        g_origD9SetRenderState(dev, D3DRS_COLORWRITEENABLE, g_cfg.colorWriteMask & 0x0Fu);
    }

    if (g_cfg.alphaToCoverage) {
        g_origD9SetRenderState(dev, D3DRS_MULTISAMPLEANTIALIAS, TRUE);
    }
}

static HRESULT STDMETHODCALLTYPE HookD9EndScene(IDirect3DDevice9* dev) {
    return g_origD9EndScene(dev);
}

static HRESULT STDMETHODCALLTYPE HookD9SetRenderState(IDirect3DDevice9* dev, D3DRENDERSTATETYPE state, DWORD value) {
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
    return g_origD9SetRenderState(dev, state, value);
}

static HRESULT STDMETHODCALLTYPE HookD9DrawPrimitive(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, UINT startV, UINT primCount) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyD3D9Overrides(dev);
    }
    return g_origD9DrawPrimitive(dev, pt, startV, primCount);
}

static HRESULT STDMETHODCALLTYPE HookD9DrawIndexedPrimitive(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, INT baseV, UINT minV, UINT numV, UINT startI, UINT primCount) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyD3D9Overrides(dev);
    }
    return g_origD9DrawIndexedPrimitive(dev, pt, baseV, minV, numV, startI, primCount);
}

static HRESULT STDMETHODCALLTYPE HookD9DrawPrimitiveUP(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, UINT primCount, const void* data, UINT stride) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyD3D9Overrides(dev);
    }
    return g_origD9DrawPrimitiveUP(dev, pt, primCount, data, stride);
}

static HRESULT STDMETHODCALLTYPE HookD9DrawIndexedPrimitiveUP(IDirect3DDevice9* dev, D3DPRIMITIVETYPE pt, UINT minV, UINT numV, UINT primCount, const void* idxData, D3DFORMAT idxFmt, const void* vData, UINT stride) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid) {
        if (g_cfg.rasterizerDiscard) return D3D_OK;
        ApplyD3D9Overrides(dev);
    }
    return g_origD9DrawIndexedPrimitiveUP(dev, pt, minV, numV, primCount, idxData, idxFmt, vData, stride);
}

static void HookD3D9VTable(IDirect3DDevice9* dev) {
    if (!dev) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    void** vt = *(void***)dev;
    PatchVTableSlot(vt, 42, (void*)HookD9EndScene, (void**)&g_origD9EndScene);
    PatchVTableSlot(vt, 57, (void*)HookD9SetRenderState, (void**)&g_origD9SetRenderState);
    PatchVTableSlot(vt, 81, (void*)HookD9DrawPrimitive, (void**)&g_origD9DrawPrimitive);
    PatchVTableSlot(vt, 82, (void*)HookD9DrawIndexedPrimitive, (void**)&g_origD9DrawIndexedPrimitive);
    PatchVTableSlot(vt, 83, (void*)HookD9DrawPrimitiveUP, (void**)&g_origD9DrawPrimitiveUP);
    PatchVTableSlot(vt, 84, (void*)HookD9DrawIndexedPrimitiveUP, (void**)&g_origD9DrawIndexedPrimitiveUP);
}

static bool NeedsD3D11RasterOverride(const NullShiftGfxSharedConfig& c) {
    return (c.polygonMode >= 0) || (c.cullMode >= 0) || (c.frontFace >= 0) || (c.depthClampMode > 0) || (c.depthBiasEnable != 0);
}

static bool NeedsD3D11DepthOverride(const NullShiftGfxSharedConfig& c) {
    return (c.depthTestMode > 0) || (c.depthWriteMode > 0);
}

static bool NeedsD3D11BlendOverride(const NullShiftGfxSharedConfig& c) {
    return (c.colorWriteMask != 0x0Fu) || (c.alphaToCoverage != 0);
}

struct D3D11SavedStates {
    ID3D11RasterizerState* prevRS = nullptr;
    ID3D11DepthStencilState* prevDS = nullptr;
    UINT prevStencilRef = 0;
    ID3D11BlendState* prevBS = nullptr;
    FLOAT prevBlendFactor[4] = { 0, 0, 0, 0 };
    UINT prevSampleMask = 0xFFFFFFFFu;
    bool appliedRS = false;
    bool appliedDS = false;
    bool appliedBS = false;
};

static void BeginD3D11Overrides(ID3D11DeviceContext* ctx, D3D11SavedStates& saved) {
    if (!g_cfgValid || !ctx) return;
    NullShiftGfxSharedConfig c = g_cfg;
    bool wantRS = NeedsD3D11RasterOverride(c);
    bool wantDS = NeedsD3D11DepthOverride(c);
    bool wantBS = NeedsD3D11BlendOverride(c);
    if (!wantRS && !wantDS && !wantBS) return;

    ID3D11Device* dev = nullptr;
    ctx->GetDevice(&dev);
    if (!dev) return;

    std::lock_guard<std::mutex> lock(g_d11CacheMutex);
    auto& cache = g_d11Cache[dev];

    if (wantRS) {
        uint64_t key = ((uint64_t)(c.polygonMode + 2))
            | ((uint64_t)(c.cullMode + 2) << 4)
            | ((uint64_t)(c.frontFace + 2) << 8)
            | ((uint64_t)(c.depthClampMode) << 12)
            | ((uint64_t)(c.depthBiasEnable ? 1 : 0) << 16);
        if (!cache.rsState || cache.rsKey != key) {
            if (cache.rsState) { cache.rsState->Release(); cache.rsState = nullptr; }
            D3D11_RASTERIZER_DESC desc{};
            desc.FillMode = (c.polygonMode == 1 || c.polygonMode == 2) ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
            desc.CullMode = (c.cullMode == 0) ? D3D11_CULL_NONE : (c.cullMode == 1 ? D3D11_CULL_FRONT : D3D11_CULL_BACK);
            desc.FrontCounterClockwise = (c.frontFace == 0) ? TRUE : FALSE;
            desc.DepthClipEnable = (c.depthClampMode == 1) ? FALSE : TRUE;
            desc.ScissorEnable = FALSE;
            desc.MultisampleEnable = TRUE;
            desc.AntialiasedLineEnable = TRUE;
            if (c.depthBiasEnable) {
                desc.DepthBias = (INT)(c.depthBiasConstant * -10);
                desc.SlopeScaledDepthBias = c.depthBiasSlope * -1.0f;
            }
            if (SUCCEEDED(dev->CreateRasterizerState(&desc, &cache.rsState))) {
                cache.rsKey = key;
            }
        }
        if (cache.rsState) {
            ctx->RSGetState(&saved.prevRS);
            ctx->RSSetState(cache.rsState);
            saved.appliedRS = true;
        }
    }

    if (wantDS) {
        uint64_t key = ((uint64_t)c.depthTestMode) | ((uint64_t)c.depthWriteMode << 4);
        if (!cache.dsState || cache.dsKey != key) {
            if (cache.dsState) { cache.dsState->Release(); cache.dsState = nullptr; }
            D3D11_DEPTH_STENCIL_DESC desc{};
            desc.DepthEnable = (c.depthTestMode == 2) ? FALSE : TRUE;
            desc.DepthWriteMask = (c.depthWriteMode == 2) ? D3D11_DEPTH_WRITE_MASK_ZERO : D3D11_DEPTH_WRITE_MASK_ALL;
            desc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
            desc.StencilEnable = FALSE;
            if (SUCCEEDED(dev->CreateDepthStencilState(&desc, &cache.dsState))) {
                cache.dsKey = key;
            }
        }
        if (cache.dsState) {
            ctx->OMGetDepthStencilState(&saved.prevDS, &saved.prevStencilRef);
            ctx->OMSetDepthStencilState(cache.dsState, saved.prevStencilRef);
            saved.appliedDS = true;
        }
    }

    if (wantBS) {
        uint32_t key = (c.colorWriteMask & 0x0Fu) | ((c.alphaToCoverage ? 1u : 0u) << 8);
        if (!cache.bsState || cache.bsKey != key) {
            if (cache.bsState) { cache.bsState->Release(); cache.bsState = nullptr; }
            D3D11_BLEND_DESC desc{};
            desc.AlphaToCoverageEnable = c.alphaToCoverage ? TRUE : FALSE;
            desc.IndependentBlendEnable = FALSE;
            desc.RenderTarget[0].BlendEnable = FALSE;
            desc.RenderTarget[0].RenderTargetWriteMask = (UINT8)(c.colorWriteMask & 0x0Fu);
            if (SUCCEEDED(dev->CreateBlendState(&desc, &cache.bsState))) {
                cache.bsKey = key;
            }
        }
        if (cache.bsState) {
            ctx->OMGetBlendState(&saved.prevBS, saved.prevBlendFactor, &saved.prevSampleMask);
            ctx->OMSetBlendState(cache.bsState, saved.prevBlendFactor, saved.prevSampleMask);
            saved.appliedBS = true;
        }
    }

    dev->Release();
}

static void EndD3D11Overrides(ID3D11DeviceContext* ctx, D3D11SavedStates& saved) {
    if (saved.appliedRS) {
        ctx->RSSetState(saved.prevRS);
        if (saved.prevRS) saved.prevRS->Release();
    }
    if (saved.appliedDS) {
        ctx->OMSetDepthStencilState(saved.prevDS, saved.prevStencilRef);
        if (saved.prevDS) saved.prevDS->Release();
    }
    if (saved.appliedBS) {
        ctx->OMSetBlendState(saved.prevBS, saved.prevBlendFactor, saved.prevSampleMask);
        if (saved.prevBS) saved.prevBS->Release();
    }
}

static void STDMETHODCALLTYPE HookD11DrawIndexed(ID3D11DeviceContext* ctx, UINT indexCount, UINT startIndex, INT baseVertex) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    D3D11SavedStates saved{};
    BeginD3D11Overrides(ctx, saved);
    g_origD11DrawIndexed(ctx, indexCount, startIndex, baseVertex);
    EndD3D11Overrides(ctx, saved);
}

static void STDMETHODCALLTYPE HookD11Draw(ID3D11DeviceContext* ctx, UINT vertexCount, UINT startVertex) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    D3D11SavedStates saved{};
    BeginD3D11Overrides(ctx, saved);
    g_origD11Draw(ctx, vertexCount, startVertex);
    EndD3D11Overrides(ctx, saved);
}

static void STDMETHODCALLTYPE HookD11DrawIndexedInstanced(ID3D11DeviceContext* ctx, UINT indexCountPerInst, UINT instCount, UINT startIndex, INT baseVertex, UINT startInst) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    D3D11SavedStates saved{};
    BeginD3D11Overrides(ctx, saved);
    g_origD11DrawIndexedInstanced(ctx, indexCountPerInst, instCount, startIndex, baseVertex, startInst);
    EndD3D11Overrides(ctx, saved);
}

static void STDMETHODCALLTYPE HookD11DrawInstanced(ID3D11DeviceContext* ctx, UINT vertexCountPerInst, UINT instCount, UINT startVertex, UINT startInst) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    D3D11SavedStates saved{};
    BeginD3D11Overrides(ctx, saved);
    g_origD11DrawInstanced(ctx, vertexCountPerInst, instCount, startVertex, startInst);
    EndD3D11Overrides(ctx, saved);
}

static void HookD3D11ContextVTable(ID3D11DeviceContext* ctx) {
    if (!ctx) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    void** vt = *(void***)ctx;
    PatchVTableSlot(vt, 12, (void*)HookD11DrawIndexed, (void**)&g_origD11DrawIndexed);
    PatchVTableSlot(vt, 13, (void*)HookD11Draw, (void**)&g_origD11Draw);
    PatchVTableSlot(vt, 20, (void*)HookD11DrawIndexedInstanced, (void**)&g_origD11DrawIndexedInstanced);
    PatchVTableSlot(vt, 21, (void*)HookD11DrawInstanced, (void**)&g_origD11DrawInstanced);
}

static bool AttachToLoadedD3D9(HWND hWnd) {
    HMODULE hD3D9 = GetModuleHandleW(L"d3d9.dll");
    if (!hD3D9) return false;

    bool hookedAny = false;
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = hWnd;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;

    DWORD behaviorList[3] = {
        D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_PUREDEVICE | D3DCREATE_DISABLE_DRIVER_MANAGEMENT,
        D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT
    };

    auto pCreate9 = (PFN_Direct3DCreate9)GetProcAddress(hD3D9, "Direct3DCreate9");
    if (pCreate9) {
        IDirect3D9* d3d = pCreate9(D3D_SDK_VERSION);
        if (d3d) {
            for (DWORD flags : behaviorList) {
                IDirect3DDevice9* dev = nullptr;
                if (SUCCEEDED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, flags, &pp, &dev)) && dev) {
                    HookD3D9VTable(dev);
                    dev->Release();
                    hookedAny = true;
                }
            }
            d3d->Release();
        }
    }

    auto pCreate9Ex = (PFN_Direct3DCreate9Ex)GetProcAddress(hD3D9, "Direct3DCreate9Ex");
    if (pCreate9Ex) {
        IDirect3D9Ex* d3dEx = nullptr;
        if (SUCCEEDED(pCreate9Ex(D3D_SDK_VERSION, &d3dEx)) && d3dEx) {
            for (DWORD flags : behaviorList) {
                IDirect3DDevice9Ex* devEx = nullptr;
                if (SUCCEEDED(d3dEx->CreateDeviceEx(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, flags, &pp, nullptr, &devEx)) && devEx) {
                    HookD3D9VTable(devEx);
                    devEx->Release();
                    hookedAny = true;
                }
            }
            d3dEx->Release();
        }
    }
    return hookedAny;
}

static bool AttachToLoadedD3D11() {
    HMODULE hD3D11 = GetModuleHandleW(L"d3d11.dll");
    if (!hD3D11) return false;

    auto pCreate11 = (PFN_D3D11CreateDevice)GetProcAddress(hD3D11, "D3D11CreateDevice");
    if (!pCreate11) return false;

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* immCtx = nullptr;
    D3D_FEATURE_LEVEL outLvl{};
    if (FAILED(pCreate11(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 4, D3D11_SDK_VERSION, &dev, &outLvl, &immCtx)) || !dev || !immCtx) {
        return false;
    }

    HookD3D11ContextVTable(immCtx);

    ID3D11DeviceContext* defCtx = nullptr;
    if (SUCCEEDED(dev->CreateDeferredContext(0, &defCtx)) && defCtx) {
        HookD3D11ContextVTable(defCtx);
        defCtx->Release();
    }

    immCtx->Release();
    dev->Release();
    return true;
}

static void CleanupD3D11Cache() {
    std::lock_guard<std::mutex> lock(g_d11CacheMutex);
    for (auto& kv : g_d11Cache) {
        if (kv.second.rsState) kv.second.rsState->Release();
        if (kv.second.dsState) kv.second.dsState->Release();
        if (kv.second.bsState) kv.second.bsState->Release();
    }
    g_d11Cache.clear();
}

static DWORD WINAPI LiveHookThread(LPVOID) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = g_selfModule;
    wc.lpszClassName = L"NullShiftGfxDummyCls";
    RegisterClassExW(&wc);

    HWND hWnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, g_selfModule, nullptr);

    LONG flags = 0;
    if (hWnd && AttachToLoadedD3D9(hWnd)) flags |= 1;
    if (AttachToLoadedD3D11()) flags |= 2;

    if (hWnd) DestroyWindow(hWnd);
    UnregisterClassW(wc.lpszClassName, g_selfModule);

    InterlockedExchange(&g_apiFlags, flags);
    SyncSharedMemory();

    if (flags == 0) {
        FreeLibraryAndExitThread(g_selfModule, 0);
        return 0;
    }

    while (!g_shuttingDown) {
        Sleep(100);
        SyncSharedMemory();
    }

    RestoreAllVTables();
    Sleep(150);
    CleanupD3D11Cache();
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

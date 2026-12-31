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
typedef void (STDMETHODCALLTYPE* PFN_D3D11DrawIndexedInstancedIndirect)(ID3D11DeviceContext*, ID3D11Buffer*, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11DrawInstancedIndirect)(ID3D11DeviceContext*, ID3D11Buffer*, UINT);

struct InlineHookRecord {
    uint8_t* target;
    uint8_t origBytes[16];
    size_t patchLen;
    void* trampPage;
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
static std::vector<InlineHookRecord> g_inlineHooks;

static PFN_D3D9SetRenderState g_origD9SetRenderState = nullptr;
static PFN_D3D9DrawPrimitive g_origD9DrawPrimitive = nullptr;
static PFN_D3D9DrawIndexedPrimitive g_origD9DrawIndexedPrimitive = nullptr;
static PFN_D3D9DrawPrimitiveUP g_origD9DrawPrimitiveUP = nullptr;
static PFN_D3D9DrawIndexedPrimitiveUP g_origD9DrawIndexedPrimitiveUP = nullptr;

static PFN_D3D11DrawIndexed g_origD11DrawIndexed = nullptr;
static PFN_D3D11Draw g_origD11Draw = nullptr;
static PFN_D3D11DrawIndexedInstanced g_origD11DrawIndexedInstanced = nullptr;
static PFN_D3D11DrawInstanced g_origD11DrawInstanced = nullptr;
static PFN_D3D11DrawIndexedInstancedIndirect g_origD11DrawIndexedInstancedIndirect = nullptr;
static PFN_D3D11DrawInstancedIndirect g_origD11DrawInstancedIndirect = nullptr;

static std::mutex g_d11CacheMutex;
static std::unordered_map<ID3D11Device*, D3D11DeviceCache> g_d11Cache;

static NullShiftGfxSharedConfig g_cfg{};
static volatile LONG g_cfgValid = 0;
static volatile LONG g_shuttingDown = 0;
static volatile LONG g_apiFlags = 0;
static volatile LONG g_drawCounter = 0;

static size_t DecodeSingleInstructionLen(const uint8_t* p) {
    size_t i = 0;
    while (p[i] == 0x66 || p[i] == 0x67 || p[i] == 0xF0 || p[i] == 0xF2 || p[i] == 0xF3 || p[i] == 0x2E || p[i] == 0x3E || p[i] == 0x64 || p[i] == 0x65) i++;
#ifdef _WIN64
    bool hasRex = false;
    if ((p[i] & 0xF0) == 0x40) { hasRex = true; i++; }
#endif
    uint8_t op = p[i++];
    if (op == 0x90 || (op >= 0x50 && op <= 0x5F) || op == 0xC3 || op == 0xCC) return i;
    if (op == 0xEB || (op >= 0x70 && op <= 0x7F)) return i + 1;
    if (op == 0xE8 || op == 0xE9) return i + 4;
    if (op >= 0xB8 && op <= 0xBF) {
#ifdef _WIN64
        return i + ((hasRex && (p[i - 2] & 0x08)) ? 8 : 4);
#else
        return i + 4;
#endif
    }

    auto modrmLen = [&](bool hasImm8, bool hasImm32) -> size_t {
        uint8_t modrm = p[i++];
        uint8_t mod = (modrm >> 6) & 3;
        uint8_t rm = modrm & 7;
        if (mod != 3 && rm == 4) i++;
        if (mod == 0 && rm == 5) i += 4;
        else if (mod == 1) i += 1;
        else if (mod == 2) i += 4;
        if (hasImm8) i += 1;
        if (hasImm32) i += 4;
        return i;
    };

    if (op == 0x83 || op == 0xC1) return modrmLen(true, false);
    if (op == 0x81 || op == 0xC7) return modrmLen(false, true);
    if (op == 0x85 || op == 0x88 || op == 0x89 || op == 0x8A || op == 0x8B || op == 0x8D || op == 0x33 || op == 0x31 || op == 0x39 || op == 0x3B || op == 0x2B || op == 0x03 || op == 0x01 || op == 0xFF) {
        return modrmLen(false, false);
    }
    if (op == 0x0F) {
        uint8_t op2 = p[i++];
        if (op2 >= 0x80 && op2 <= 0x8F) return i + 4;
        if (op2 == 0x1F || op2 == 0xB6 || op2 == 0xB7 || op2 == 0xBE || op2 == 0xBF || op2 == 0xAF) return modrmLen(false, false);
    }
    return 0;
}

static size_t CalcPatchLen(const uint8_t* target, size_t minBytes) {
    size_t total = 0;
    while (total < minBytes) {
        size_t len = DecodeSingleInstructionLen(target + total);
        if (len == 0 || total + len > 15) return 0;
        total += len;
    }
    return total;
}

static void* AllocNearPage(void* target) {
#ifdef _WIN64
    uintptr_t base = (uintptr_t)target;
    const uintptr_t gran = 0x10000;
    uintptr_t aligned = (base & ~(gran - 1));
    for (int step = 1; step < 4096; step++) {
        uintptr_t candUp = aligned + (uintptr_t)step * gran;
        if (candUp > base && (candUp - base) < 0x70000000ULL) {
            void* mem = VirtualAlloc((void*)candUp, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (mem) return mem;
        }
        if (aligned > (uintptr_t)step * gran) {
            uintptr_t candDn = aligned - (uintptr_t)step * gran;
            if ((base - candDn) < 0x70000000ULL) {
                void* mem = VirtualAlloc((void*)candDn, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (mem) return mem;
            }
        }
    }
    return nullptr;
#else
    return VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
#endif
}

static bool InstallInlineHook(void* targetFn, void* hookFn, void** origTrampOut) {
    if (!targetFn || !hookFn || !origTrampOut) return false;
    uint8_t* target = (uint8_t*)targetFn;
    for (const auto& h : g_inlineHooks) {
        if (h.target == target) return true;
    }

    size_t patchLen = CalcPatchLen(target, 5);
    if (patchLen < 5) return false;

    uint8_t* page = (uint8_t*)AllocNearPage(target);
    if (!page) return false;

    uint8_t* origStub = page;
    std::memcpy(origStub, target, patchLen);
#ifdef _WIN64
    origStub[patchLen + 0] = 0xFF;
    origStub[patchLen + 1] = 0x25;
    *(uint32_t*)(origStub + patchLen + 2) = 0;
    *(uint64_t*)(origStub + patchLen + 6) = (uint64_t)(target + patchLen);

    uint8_t* relayStub = page + 64;
    relayStub[0] = 0xFF;
    relayStub[1] = 0x25;
    *(uint32_t*)(relayStub + 2) = 0;
    *(uint64_t*)(relayStub + 6) = (uint64_t)hookFn;
    intptr_t rel = (intptr_t)relayStub - (intptr_t)(target + 5);
#else
    origStub[patchLen] = 0xE9;
    *(int32_t*)(origStub + patchLen + 1) = (int32_t)((target + patchLen) - (origStub + patchLen + 5));
    intptr_t rel = (intptr_t)hookFn - (intptr_t)(target + 5);
#endif

    InlineHookRecord rec{};
    rec.target = target;
    rec.patchLen = patchLen;
    rec.trampPage = page;
    std::memcpy(rec.origBytes, target, patchLen);

    if (*origTrampOut == nullptr) {
        *origTrampOut = origStub;
    }

    DWORD oldProt = 0;
    if (!VirtualProtect(target, patchLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
        VirtualFree(page, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    *(int32_t*)(target + 1) = (int32_t)rel;
    for (size_t k = 5; k < patchLen; k++) target[k] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), target, patchLen);
    VirtualProtect(target, patchLen, oldProt, &oldProt);

    g_inlineHooks.push_back(rec);
    return true;
}

static void RemoveAllInlineHooks() {
    std::lock_guard<std::mutex> lock(g_hookMutex);
    for (auto it = g_inlineHooks.rbegin(); it != g_inlineHooks.rend(); ++it) {
        DWORD oldProt = 0;
        if (VirtualProtect(it->target, it->patchLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
            std::memcpy(it->target, it->origBytes, it->patchLen);
            FlushInstructionCache(GetCurrentProcess(), it->target, it->patchLen);
            VirtualProtect(it->target, it->patchLen, oldProt, &oldProt);
        }
    }
    Sleep(80);
    for (auto& h : g_inlineHooks) {
        if (h.trampPage) VirtualFree(h.trampPage, 0, MEM_RELEASE);
    }
    g_inlineHooks.clear();
}

static void SyncSharedMemory() {
    bool canWrite = true;
    HANDLE hMap = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, L"Local\\NullShiftVulkanConfig");
    if (!hMap) {
        hMap = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, L"Global\\NullShiftVulkanConfig");
    }
    if (!hMap) {
        canWrite = false;
        hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\NullShiftVulkanConfig");
        if (!hMap) hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Global\\NullShiftVulkanConfig");
    }
    if (!hMap) {
        InterlockedExchange(&g_cfgValid, 0);
        return;
    }
    DWORD mapAccess = canWrite ? (FILE_MAP_READ | FILE_MAP_WRITE) : FILE_MAP_READ;
    NullShiftGfxSharedConfig* view = (NullShiftGfxSharedConfig*)MapViewOfFile(hMap, mapAccess, 0, 0, sizeof(NullShiftGfxSharedConfig));
    if (view) {
        if (view->magic == 0x4E53564Bu) {
            if (canWrite) {
                view->liveApiFlags = (uint32_t)InterlockedCompareExchange(&g_apiFlags, 0, 0);
                view->liveDrawCalls = (uint32_t)InterlockedCompareExchange(&g_drawCounter, 0, 0);
            }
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

static void HookD3D9Methods(IDirect3DDevice9* dev) {
    if (!dev) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    void** vt = *(void***)dev;
    InstallInlineHook(vt[57], (void*)HookD9SetRenderState, (void**)&g_origD9SetRenderState);
    InstallInlineHook(vt[81], (void*)HookD9DrawPrimitive, (void**)&g_origD9DrawPrimitive);
    InstallInlineHook(vt[82], (void*)HookD9DrawIndexedPrimitive, (void**)&g_origD9DrawIndexedPrimitive);
    InstallInlineHook(vt[83], (void*)HookD9DrawPrimitiveUP, (void**)&g_origD9DrawPrimitiveUP);
    InstallInlineHook(vt[84], (void*)HookD9DrawIndexedPrimitiveUP, (void**)&g_origD9DrawIndexedPrimitiveUP);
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

static void STDMETHODCALLTYPE HookD11DrawIndexedInstancedIndirect(ID3D11DeviceContext* ctx, ID3D11Buffer* buf, UINT offset) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    D3D11SavedStates saved{};
    BeginD3D11Overrides(ctx, saved);
    g_origD11DrawIndexedInstancedIndirect(ctx, buf, offset);
    EndD3D11Overrides(ctx, saved);
}

static void STDMETHODCALLTYPE HookD11DrawInstancedIndirect(ID3D11DeviceContext* ctx, ID3D11Buffer* buf, UINT offset) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    D3D11SavedStates saved{};
    BeginD3D11Overrides(ctx, saved);
    g_origD11DrawInstancedIndirect(ctx, buf, offset);
    EndD3D11Overrides(ctx, saved);
}

static void HookD3D11ContextMethods(ID3D11DeviceContext* ctx) {
    if (!ctx) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    void** vt = *(void***)ctx;
    InstallInlineHook(vt[12], (void*)HookD11DrawIndexed, (void**)&g_origD11DrawIndexed);
    InstallInlineHook(vt[13], (void*)HookD11Draw, (void**)&g_origD11Draw);
    InstallInlineHook(vt[20], (void*)HookD11DrawIndexedInstanced, (void**)&g_origD11DrawIndexedInstanced);
    InstallInlineHook(vt[21], (void*)HookD11DrawInstanced, (void**)&g_origD11DrawInstanced);
    InstallInlineHook(vt[39], (void*)HookD11DrawIndexedInstancedIndirect, (void**)&g_origD11DrawIndexedInstancedIndirect);
    InstallInlineHook(vt[40], (void*)HookD11DrawInstancedIndirect, (void**)&g_origD11DrawInstancedIndirect);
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
                    HookD3D9Methods(dev);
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
                    HookD3D9Methods(devEx);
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
    UINT devFlagsList[2] = { 0, D3D11_CREATE_DEVICE_SINGLETHREADED };
    bool hookedAny = false;

    for (UINT devFlags : devFlagsList) {
        ID3D11Device* dev = nullptr;
        ID3D11DeviceContext* immCtx = nullptr;
        D3D_FEATURE_LEVEL outLvl{};
        if (SUCCEEDED(pCreate11(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, devFlags, levels, 4, D3D11_SDK_VERSION, &dev, &outLvl, &immCtx)) && dev && immCtx) {
            HookD3D11ContextMethods(immCtx);
            ID3D11DeviceContext* defCtx = nullptr;
            if (SUCCEEDED(dev->CreateDeferredContext(0, &defCtx)) && defCtx) {
                HookD3D11ContextMethods(defCtx);
                defCtx->Release();
            }
            immCtx->Release();
            dev->Release();
            hookedAny = true;
        }
    }
    return hookedAny;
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

    RemoveAllInlineHooks();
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

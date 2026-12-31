#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <d3d11.h>
#include <d3d12.h>
#include <atomic>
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
typedef void (STDMETHODCALLTYPE* PFN_D3D11RSSetState)(ID3D11DeviceContext*, ID3D11RasterizerState*);
typedef void (STDMETHODCALLTYPE* PFN_D3D11OMSetDepthStencilState)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D11OMSetBlendState)(ID3D11DeviceContext*, ID3D11BlendState*, const FLOAT[4], UINT);

typedef uint32_t GLenum;
typedef int32_t GLint;
typedef int32_t GLsizei;
typedef uint32_t GLuint;
typedef uint8_t GLboolean;
typedef float GLfloat;
typedef BOOL (WINAPI* PFN_wglSwapBuffers)(HDC);
typedef PROC (WINAPI* PFN_wglGetProcAddress)(LPCSTR);
typedef void (WINAPI* PFN_glPolygonMode)(GLenum, GLenum);
typedef void (WINAPI* PFN_glEnable)(GLenum);
typedef void (WINAPI* PFN_glDisable)(GLenum);
typedef void (WINAPI* PFN_glDepthMask)(GLboolean);
typedef void (WINAPI* PFN_glColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
typedef void (WINAPI* PFN_glPolygonOffset)(GLfloat, GLfloat);
typedef void (WINAPI* PFN_glDrawElements)(GLenum, GLsizei, GLenum, const void*);
typedef void (WINAPI* PFN_glDrawArrays)(GLenum, GLint, GLsizei);
typedef void (WINAPI* PFN_glDrawRangeElements)(GLenum, GLuint, GLuint, GLsizei, GLenum, const void*);
typedef void (WINAPI* PFN_glDrawElementsBaseVertex)(GLenum, GLsizei, GLenum, const void*, GLint);
typedef void (WINAPI* PFN_glDrawElementsInstanced)(GLenum, GLsizei, GLenum, const void*, GLsizei);
typedef void (WINAPI* PFN_glDrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei);

typedef HRESULT (WINAPI* PFN_D3D12CreateDevice)(IUnknown*, D3D_FEATURE_LEVEL, REFIID, void**);
typedef void (STDMETHODCALLTYPE* PFN_D3D12DrawInstanced)(ID3D12GraphicsCommandList*, UINT, UINT, UINT, UINT);
typedef void (STDMETHODCALLTYPE* PFN_D3D12DrawIndexedInstanced)(ID3D12GraphicsCommandList*, UINT, UINT, UINT, INT, UINT);

typedef void (WINAPI* PFN_vkCmdDraw)(void*, uint32_t, uint32_t, uint32_t, uint32_t);
typedef void (WINAPI* PFN_vkCmdDrawIndexed)(void*, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);
typedef void (WINAPI* PFN_vkCmdDrawIndirect)(void*, uint64_t, uint64_t, uint32_t, uint32_t);
typedef void (WINAPI* PFN_vkCmdDrawIndexedIndirect)(void*, uint64_t, uint64_t, uint32_t, uint32_t);

struct InlineHookRecord {
    uint8_t* target;
    uint8_t origBytes[16];
    size_t patchLen;
    void* trampPage;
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
static PFN_D3D11RSSetState g_origD11RSSetState = nullptr;
static PFN_D3D11OMSetDepthStencilState g_origD11OMSetDepthStencilState = nullptr;
static PFN_D3D11OMSetBlendState g_origD11OMSetBlendState = nullptr;

static PFN_wglSwapBuffers g_origWglSwapBuffers = nullptr;
static PFN_wglGetProcAddress g_pWglGetProcAddress = nullptr;
static PFN_glPolygonMode g_pGlPolygonMode = nullptr;
static PFN_glEnable g_pGlEnable = nullptr;
static PFN_glDisable g_pGlDisable = nullptr;
static PFN_glDepthMask g_pGlDepthMask = nullptr;
static PFN_glColorMask g_pGlColorMask = nullptr;
static PFN_glPolygonOffset g_pGlPolygonOffset = nullptr;
static PFN_glDrawElements g_origGlDrawElements = nullptr;
static PFN_glDrawArrays g_origGlDrawArrays = nullptr;
static PFN_glDrawRangeElements g_origGlDrawRangeElements = nullptr;
static PFN_glDrawElementsBaseVertex g_origGlDrawElementsBaseVertex = nullptr;
static PFN_glDrawElementsInstanced g_origGlDrawElementsInstanced = nullptr;
static PFN_glDrawArraysInstanced g_origGlDrawArraysInstanced = nullptr;
static std::atomic<bool> g_glExtResolved{ false };

static PFN_D3D12DrawInstanced g_origD12DrawInstanced = nullptr;
static PFN_D3D12DrawIndexedInstanced g_origD12DrawIndexedInstanced = nullptr;

static PFN_wglSwapBuffers g_origGdiSwapBuffers = nullptr;
static PFN_vkCmdDraw g_origVkCmdDraw = nullptr;
static PFN_vkCmdDrawIndexed g_origVkCmdDrawIndexed = nullptr;
static PFN_vkCmdDrawIndirect g_origVkCmdDrawIndirect = nullptr;
static PFN_vkCmdDrawIndexedIndirect g_origVkCmdDrawIndexedIndirect = nullptr;

static std::atomic<ID3D11Device*> g_gameD11Device{ nullptr };
static std::atomic<ID3D11RasterizerState*> g_overrideRS{ nullptr };
static std::atomic<ID3D11DepthStencilState*> g_overrideDS{ nullptr };
static std::atomic<ID3D11BlendState*> g_overrideBS{ nullptr };
static std::atomic<bool> g_rasterDiscard{ false };

static thread_local ID3D11RasterizerState* tls_appRS = nullptr;
static thread_local ID3D11DeviceContext* tls_appCtx = nullptr;
static std::vector<IUnknown*> g_retiredObjects;
static uint64_t g_lastRsKey = 0;
static uint64_t g_lastDsKey = 0;
static uint32_t g_lastBsKey = 0;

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
        bool sibDisp32 = false;
        if (mod != 3 && rm == 4) {
            uint8_t sib = p[i++];
            if (mod == 0 && (sib & 7) == 5) sibDisp32 = true;
        }
        if ((mod == 0 && rm == 5) || sibDisp32) i += 4;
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
    for (int hop = 0; hop < 3; hop++) {
        if (target[0] == 0xE9) {
            int32_t rel = *(int32_t*)(target + 1);
            target = target + 5 + rel;
        } else {
            break;
        }
    }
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
    Sleep(100);
    for (auto& h : g_inlineHooks) {
        if (h.trampPage) VirtualFree(h.trampPage, 0, MEM_RELEASE);
    }
    g_inlineHooks.clear();
}

static void RebuildD3D11OverrideStatesAsync() {
    ID3D11Device* dev = g_gameD11Device.load(std::memory_order_acquire);
    if (!dev) return;

    if (!g_cfgValid) {
        g_overrideRS.store(nullptr, std::memory_order_release);
        g_overrideDS.store(nullptr, std::memory_order_release);
        g_overrideBS.store(nullptr, std::memory_order_release);
        g_rasterDiscard.store(false, std::memory_order_relaxed);
        return;
    }

    NullShiftGfxSharedConfig c = g_cfg;
    g_rasterDiscard.store(c.rasterizerDiscard != 0, std::memory_order_relaxed);

    bool wantRS = (c.polygonMode >= 0) || (c.cullMode >= 0) || (c.frontFace >= 0) || (c.depthClampMode > 0) || (c.depthBiasEnable != 0);
    if (!wantRS) {
        g_overrideRS.store(nullptr, std::memory_order_release);
        g_lastRsKey = 0;
    } else {
        uint64_t key = 1ULL
            | ((uint64_t)(c.polygonMode + 2) << 2)
            | ((uint64_t)(c.cullMode + 2) << 6)
            | ((uint64_t)(c.frontFace + 2) << 10)
            | ((uint64_t)(c.depthClampMode) << 14)
            | ((uint64_t)(c.depthBiasEnable ? 1 : 0) << 18);
        if (key != g_lastRsKey) {
            D3D11_RASTERIZER_DESC desc{};
            desc.FillMode = (c.polygonMode == 1 || c.polygonMode == 2) ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
            desc.CullMode = (c.cullMode == 1) ? D3D11_CULL_FRONT : (c.cullMode == 2 ? D3D11_CULL_BACK : D3D11_CULL_NONE);
            desc.FrontCounterClockwise = (c.frontFace == 0) ? TRUE : FALSE;
            desc.DepthClipEnable = (c.depthClampMode == 1) ? FALSE : TRUE;
            desc.ScissorEnable = FALSE;
            desc.MultisampleEnable = TRUE;
            desc.AntialiasedLineEnable = TRUE;
            if (c.depthBiasEnable) {
                desc.DepthBias = (INT)(c.depthBiasConstant * -10);
                desc.SlopeScaledDepthBias = c.depthBiasSlope * -1.0f;
            }
            ID3D11RasterizerState* newRS = nullptr;
            if (SUCCEEDED(dev->CreateRasterizerState(&desc, &newRS)) && newRS) {
                ID3D11RasterizerState* oldRS = g_overrideRS.exchange(newRS, std::memory_order_acq_rel);
                if (oldRS) g_retiredObjects.push_back(oldRS);
                g_lastRsKey = key;
            }
        }
    }

    bool wantDS = (c.depthTestMode > 0) || (c.depthWriteMode > 0);
    if (!wantDS) {
        g_overrideDS.store(nullptr, std::memory_order_release);
        g_lastDsKey = 0;
    } else {
        uint64_t key = 1ULL | ((uint64_t)c.depthTestMode << 2) | ((uint64_t)c.depthWriteMode << 6);
        if (key != g_lastDsKey) {
            D3D11_DEPTH_STENCIL_DESC desc{};
            desc.DepthEnable = (c.depthTestMode == 2) ? FALSE : TRUE;
            desc.DepthWriteMask = (c.depthWriteMode == 2) ? D3D11_DEPTH_WRITE_MASK_ZERO : D3D11_DEPTH_WRITE_MASK_ALL;
            desc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
            desc.StencilEnable = FALSE;
            ID3D11DepthStencilState* newDS = nullptr;
            if (SUCCEEDED(dev->CreateDepthStencilState(&desc, &newDS)) && newDS) {
                ID3D11DepthStencilState* oldDS = g_overrideDS.exchange(newDS, std::memory_order_acq_rel);
                if (oldDS) g_retiredObjects.push_back(oldDS);
                g_lastDsKey = key;
            }
        }
    }

    bool wantBS = (c.colorWriteMask != 0x0Fu) || (c.alphaToCoverage != 0);
    if (!wantBS) {
        g_overrideBS.store(nullptr, std::memory_order_release);
        g_lastBsKey = 0;
    } else {
        uint32_t key = 1u | ((c.colorWriteMask & 0x0Fu) << 2) | ((c.alphaToCoverage ? 1u : 0u) << 8);
        if (key != g_lastBsKey) {
            D3D11_BLEND_DESC desc{};
            desc.AlphaToCoverageEnable = c.alphaToCoverage ? TRUE : FALSE;
            desc.IndependentBlendEnable = FALSE;
            desc.RenderTarget[0].BlendEnable = FALSE;
            desc.RenderTarget[0].RenderTargetWriteMask = (UINT8)(c.colorWriteMask & 0x0Fu);
            ID3D11BlendState* newBS = nullptr;
            if (SUCCEEDED(dev->CreateBlendState(&desc, &newBS)) && newBS) {
                ID3D11BlendState* oldBS = g_overrideBS.exchange(newBS, std::memory_order_acq_rel);
                if (oldBS) g_retiredObjects.push_back(oldBS);
                g_lastBsKey = key;
            }
        }
    }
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
        RebuildD3D11OverrideStatesAsync();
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
    RebuildD3D11OverrideStatesAsync();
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

static void CaptureGameDeviceOnce(ID3D11DeviceChild* child) {
    if (!child || g_gameD11Device.load(std::memory_order_relaxed) != nullptr) return;
    ID3D11Device* dev = nullptr;
    child->GetDevice(&dev);
    if (dev) {
        ID3D11Device* expected = nullptr;
        if (!g_gameD11Device.compare_exchange_strong(expected, dev, std::memory_order_acq_rel)) {
            dev->Release();
        }
    }
}

static void STDMETHODCALLTYPE HookD11RSSetState(ID3D11DeviceContext* ctx, ID3D11RasterizerState* pState) {
    if (pState) CaptureGameDeviceOnce(pState);
    tls_appCtx = ctx;
    tls_appRS = pState;
    ID3D11RasterizerState* ov = g_overrideRS.load(std::memory_order_acquire);
    g_origD11RSSetState(ctx, ov ? ov : pState);
}

static void STDMETHODCALLTYPE HookD11OMSetDepthStencilState(ID3D11DeviceContext* ctx, ID3D11DepthStencilState* pState, UINT stencilRef) {
    if (pState) CaptureGameDeviceOnce(pState);
    ID3D11DepthStencilState* ov = g_overrideDS.load(std::memory_order_acquire);
    g_origD11OMSetDepthStencilState(ctx, ov ? ov : pState, stencilRef);
}

static void STDMETHODCALLTYPE HookD11OMSetBlendState(ID3D11DeviceContext* ctx, ID3D11BlendState* pState, const FLOAT blendFactor[4], UINT sampleMask) {
    if (pState) CaptureGameDeviceOnce(pState);
    ID3D11BlendState* ov = g_overrideBS.load(std::memory_order_acquire);
    g_origD11OMSetBlendState(ctx, ov ? ov : pState, blendFactor, sampleMask);
}

static void STDMETHODCALLTYPE HookD11DrawIndexed(ID3D11DeviceContext* ctx, UINT indexCount, UINT startIndex, INT baseVertex) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    ID3D11RasterizerState* ov = g_overrideRS.load(std::memory_order_acquire);
    if (ov && indexCount <= 6 && tls_appCtx == ctx) {
        g_origD11RSSetState(ctx, tls_appRS);
        g_origD11DrawIndexed(ctx, indexCount, startIndex, baseVertex);
        g_origD11RSSetState(ctx, ov);
        return;
    }
    g_origD11DrawIndexed(ctx, indexCount, startIndex, baseVertex);
}

static void STDMETHODCALLTYPE HookD11Draw(ID3D11DeviceContext* ctx, UINT vertexCount, UINT startVertex) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    ID3D11RasterizerState* ov = g_overrideRS.load(std::memory_order_acquire);
    if (ov && vertexCount <= 6 && tls_appCtx == ctx) {
        g_origD11RSSetState(ctx, tls_appRS);
        g_origD11Draw(ctx, vertexCount, startVertex);
        g_origD11RSSetState(ctx, ov);
        return;
    }
    g_origD11Draw(ctx, vertexCount, startVertex);
}

static void STDMETHODCALLTYPE HookD11DrawIndexedInstanced(ID3D11DeviceContext* ctx, UINT indexCountPerInst, UINT instCount, UINT startIndex, INT baseVertex, UINT startInst) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    ID3D11RasterizerState* ov = g_overrideRS.load(std::memory_order_acquire);
    if (ov && indexCountPerInst <= 6 && instCount <= 1 && tls_appCtx == ctx) {
        g_origD11RSSetState(ctx, tls_appRS);
        g_origD11DrawIndexedInstanced(ctx, indexCountPerInst, instCount, startIndex, baseVertex, startInst);
        g_origD11RSSetState(ctx, ov);
        return;
    }
    g_origD11DrawIndexedInstanced(ctx, indexCountPerInst, instCount, startIndex, baseVertex, startInst);
}

static void STDMETHODCALLTYPE HookD11DrawInstanced(ID3D11DeviceContext* ctx, UINT vertexCountPerInst, UINT instCount, UINT startVertex, UINT startInst) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    ID3D11RasterizerState* ov = g_overrideRS.load(std::memory_order_acquire);
    if (ov && vertexCountPerInst <= 6 && instCount <= 1 && tls_appCtx == ctx) {
        g_origD11RSSetState(ctx, tls_appRS);
        g_origD11DrawInstanced(ctx, vertexCountPerInst, instCount, startVertex, startInst);
        g_origD11RSSetState(ctx, ov);
        return;
    }
    g_origD11DrawInstanced(ctx, vertexCountPerInst, instCount, startVertex, startInst);
}

static void STDMETHODCALLTYPE HookD11DrawIndexedInstancedIndirect(ID3D11DeviceContext* ctx, ID3D11Buffer* buf, UINT offset) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origD11DrawIndexedInstancedIndirect(ctx, buf, offset);
}

static void STDMETHODCALLTYPE HookD11DrawInstancedIndirect(ID3D11DeviceContext* ctx, ID3D11Buffer* buf, UINT offset) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origD11DrawInstancedIndirect(ctx, buf, offset);
}

static void HookD3D11ContextMethods(ID3D11DeviceContext* ctx) {
    if (!ctx) return;
    std::lock_guard<std::mutex> lock(g_hookMutex);
    void** vt = *(void***)ctx;
    InstallInlineHook(vt[12], (void*)HookD11DrawIndexed, (void**)&g_origD11DrawIndexed);
    InstallInlineHook(vt[13], (void*)HookD11Draw, (void**)&g_origD11Draw);
    InstallInlineHook(vt[20], (void*)HookD11DrawIndexedInstanced, (void**)&g_origD11DrawIndexedInstanced);
    InstallInlineHook(vt[21], (void*)HookD11DrawInstanced, (void**)&g_origD11DrawInstanced);
    InstallInlineHook(vt[35], (void*)HookD11OMSetBlendState, (void**)&g_origD11OMSetBlendState);
    InstallInlineHook(vt[36], (void*)HookD11OMSetDepthStencilState, (void**)&g_origD11OMSetDepthStencilState);
    InstallInlineHook(vt[39], (void*)HookD11DrawIndexedInstancedIndirect, (void**)&g_origD11DrawIndexedInstancedIndirect);
    InstallInlineHook(vt[40], (void*)HookD11DrawInstancedIndirect, (void**)&g_origD11DrawInstancedIndirect);
    InstallInlineHook(vt[43], (void*)HookD11RSSetState, (void**)&g_origD11RSSetState);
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

static void ApplyOpenGLOverrides(GLsizei count) {
    if (!g_cfgValid) return;
    NullShiftGfxSharedConfig c = g_cfg;
    if (g_pGlPolygonMode) {
        if ((c.polygonMode == 1 || c.polygonMode == 2) && count > 6) {
            g_pGlPolygonMode(0x0408u, c.polygonMode == 1 ? 0x1B01u : 0x1B00u);
        } else if (c.polygonMode >= 0) {
            g_pGlPolygonMode(0x0408u, 0x1B02u);
        }
    }
    if (g_pGlDisable && g_pGlEnable) {
        if (c.depthTestMode == 2) g_pGlDisable(0x0B71u);
        else if (c.depthTestMode == 1) g_pGlEnable(0x0B71u);
        if (c.cullMode == 0) g_pGlDisable(0x0B44u);
        else if (c.cullMode > 0) g_pGlEnable(0x0B44u);
        if (c.depthBiasEnable && g_pGlPolygonOffset) {
            g_pGlEnable(0x8037u);
            g_pGlPolygonOffset(-1.5f, -1.5f);
        }
    }
    if (g_pGlDepthMask) {
        if (c.depthWriteMode == 2) g_pGlDepthMask(0);
        else if (c.depthWriteMode == 1) g_pGlDepthMask(1);
    }
    if (g_pGlColorMask && c.colorWriteMask != 0x0Fu) {
        g_pGlColorMask((c.colorWriteMask & 1u) ? 1 : 0, (c.colorWriteMask & 2u) ? 1 : 0, (c.colorWriteMask & 4u) ? 1 : 0, 1);
    }
}

static void RestoreOpenGLAfterDraw(GLsizei count) {
    if (!g_cfgValid) return;
    NullShiftGfxSharedConfig c = g_cfg;
    if (g_pGlPolygonMode && (c.polygonMode == 1 || c.polygonMode == 2) && count > 6) {
        g_pGlPolygonMode(0x0408u, 0x1B02u);
    }
}

static void WINAPI HookGlDrawElements(GLenum mode, GLsizei count, GLenum type, const void* indices) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    ApplyOpenGLOverrides(count);
    g_origGlDrawElements(mode, count, type, indices);
    RestoreOpenGLAfterDraw(count);
}

static void WINAPI HookGlDrawArrays(GLenum mode, GLint first, GLsizei count) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    ApplyOpenGLOverrides(count);
    g_origGlDrawArrays(mode, first, count);
    RestoreOpenGLAfterDraw(count);
}

static void WINAPI HookGlDrawRangeElements(GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const void* indices) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    ApplyOpenGLOverrides(count);
    g_origGlDrawRangeElements(mode, start, end, count, type, indices);
    RestoreOpenGLAfterDraw(count);
}

static void WINAPI HookGlDrawElementsBaseVertex(GLenum mode, GLsizei count, GLenum type, const void* indices, GLint basevertex) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    ApplyOpenGLOverrides(count);
    g_origGlDrawElementsBaseVertex(mode, count, type, indices, basevertex);
    RestoreOpenGLAfterDraw(count);
}

static void WINAPI HookGlDrawElementsInstanced(GLenum mode, GLsizei count, GLenum type, const void* indices, GLsizei primcount) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    ApplyOpenGLOverrides(count);
    g_origGlDrawElementsInstanced(mode, count, type, indices, primcount);
    RestoreOpenGLAfterDraw(count);
}

static void WINAPI HookGlDrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei primcount) {
    InterlockedIncrement(&g_drawCounter);
    if (g_cfgValid && g_cfg.rasterizerDiscard) return;
    ApplyOpenGLOverrides(count);
    g_origGlDrawArraysInstanced(mode, first, count, primcount);
    RestoreOpenGLAfterDraw(count);
}

static void ResolveOpenGLCoreDrawFunctions() {
    if (!g_glExtResolved.exchange(true, std::memory_order_acq_rel) && g_pWglGetProcAddress) {
        std::lock_guard<std::mutex> lock(g_hookMutex);
        void* p1 = (void*)g_pWglGetProcAddress("glDrawRangeElements");
        void* p2 = (void*)g_pWglGetProcAddress("glDrawElementsBaseVertex");
        void* p3 = (void*)g_pWglGetProcAddress("glDrawElementsInstanced");
        void* p4 = (void*)g_pWglGetProcAddress("glDrawArraysInstanced");
        if (p1) InstallInlineHook(p1, (void*)HookGlDrawRangeElements, (void**)&g_origGlDrawRangeElements);
        if (p2) InstallInlineHook(p2, (void*)HookGlDrawElementsBaseVertex, (void**)&g_origGlDrawElementsBaseVertex);
        if (p3) InstallInlineHook(p3, (void*)HookGlDrawElementsInstanced, (void**)&g_origGlDrawElementsInstanced);
        if (p4) InstallInlineHook(p4, (void*)HookGlDrawArraysInstanced, (void**)&g_origGlDrawArraysInstanced);
    }
}

static BOOL WINAPI HookWglSwapBuffers(HDC hdc) {
    ResolveOpenGLCoreDrawFunctions();
    return g_origWglSwapBuffers(hdc);
}

static BOOL WINAPI HookGdiSwapBuffers(HDC hdc) {
    ResolveOpenGLCoreDrawFunctions();
    return g_origGdiSwapBuffers(hdc);
}

static bool AttachToLoadedOpenGL() {
    HMODULE hGl = GetModuleHandleW(L"opengl32.dll");
    if (!hGl) return false;

    g_pWglGetProcAddress = (PFN_wglGetProcAddress)GetProcAddress(hGl, "wglGetProcAddress");
    g_pGlPolygonMode = (PFN_glPolygonMode)GetProcAddress(hGl, "glPolygonMode");
    g_pGlEnable = (PFN_glEnable)GetProcAddress(hGl, "glEnable");
    g_pGlDisable = (PFN_glDisable)GetProcAddress(hGl, "glDisable");
    g_pGlDepthMask = (PFN_glDepthMask)GetProcAddress(hGl, "glDepthMask");
    g_pGlColorMask = (PFN_glColorMask)GetProcAddress(hGl, "glColorMask");
    g_pGlPolygonOffset = (PFN_glPolygonOffset)GetProcAddress(hGl, "glPolygonOffset");

    void* pDrawElem = (void*)GetProcAddress(hGl, "glDrawElements");
    void* pDrawArr = (void*)GetProcAddress(hGl, "glDrawArrays");
    void* pSwap = (void*)GetProcAddress(hGl, "wglSwapBuffers");
    HMODULE hGdiFull = GetModuleHandleW(L"gdi32full.dll");
    void* pGdiSwap = hGdiFull ? (void*)GetProcAddress(hGdiFull, "SwapBuffers") : nullptr;

    std::lock_guard<std::mutex> lock(g_hookMutex);
    bool ok = false;
    if (pDrawElem && InstallInlineHook(pDrawElem, (void*)HookGlDrawElements, (void**)&g_origGlDrawElements)) ok = true;
    if (pDrawArr && InstallInlineHook(pDrawArr, (void*)HookGlDrawArrays, (void**)&g_origGlDrawArrays)) ok = true;
    if (pSwap && InstallInlineHook(pSwap, (void*)HookWglSwapBuffers, (void**)&g_origWglSwapBuffers)) ok = true;
    if (pGdiSwap && InstallInlineHook(pGdiSwap, (void*)HookGdiSwapBuffers, (void**)&g_origGdiSwapBuffers)) ok = true;
    return ok;
}

static void WINAPI HookVkCmdDraw(void* cmd, uint32_t vCount, uint32_t iCount, uint32_t firstV, uint32_t firstI) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origVkCmdDraw(cmd, vCount, iCount, firstV, firstI);
}

static void WINAPI HookVkCmdDrawIndexed(void* cmd, uint32_t idxCount, uint32_t iCount, uint32_t firstIdx, int32_t vOff, uint32_t firstI) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origVkCmdDrawIndexed(cmd, idxCount, iCount, firstIdx, vOff, firstI);
}

static void WINAPI HookVkCmdDrawIndirect(void* cmd, uint64_t buf, uint64_t off, uint32_t drawCount, uint32_t stride) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origVkCmdDrawIndirect(cmd, buf, off, drawCount, stride);
}

static void WINAPI HookVkCmdDrawIndexedIndirect(void* cmd, uint64_t buf, uint64_t off, uint32_t drawCount, uint32_t stride) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origVkCmdDrawIndexedIndirect(cmd, buf, off, drawCount, stride);
}

static bool AttachToLoadedVulkanLive() {
    HMODULE hVk = GetModuleHandleW(L"vulkan-1.dll");
    if (!hVk) return false;
    void* pDraw = (void*)GetProcAddress(hVk, "vkCmdDraw");
    void* pDrawIdx = (void*)GetProcAddress(hVk, "vkCmdDrawIndexed");
    void* pDrawInd = (void*)GetProcAddress(hVk, "vkCmdDrawIndirect");
    void* pDrawIdxInd = (void*)GetProcAddress(hVk, "vkCmdDrawIndexedIndirect");
    std::lock_guard<std::mutex> lock(g_hookMutex);
    bool ok = false;
    if (pDraw && InstallInlineHook(pDraw, (void*)HookVkCmdDraw, (void**)&g_origVkCmdDraw)) ok = true;
    if (pDrawIdx && InstallInlineHook(pDrawIdx, (void*)HookVkCmdDrawIndexed, (void**)&g_origVkCmdDrawIndexed)) ok = true;
    if (pDrawInd && InstallInlineHook(pDrawInd, (void*)HookVkCmdDrawIndirect, (void**)&g_origVkCmdDrawIndirect)) ok = true;
    if (pDrawIdxInd && InstallInlineHook(pDrawIdxInd, (void*)HookVkCmdDrawIndexedIndirect, (void**)&g_origVkCmdDrawIndexedIndirect)) ok = true;
    return ok;
}

static void STDMETHODCALLTYPE HookD12DrawInstanced(ID3D12GraphicsCommandList* cmd, UINT vPerInst, UINT instCount, UINT startV, UINT startInst) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origD12DrawInstanced(cmd, vPerInst, instCount, startV, startInst);
}

static void STDMETHODCALLTYPE HookD12DrawIndexedInstanced(ID3D12GraphicsCommandList* cmd, UINT iPerInst, UINT instCount, UINT startI, INT baseV, UINT startInst) {
    InterlockedIncrement(&g_drawCounter);
    if (g_rasterDiscard.load(std::memory_order_relaxed)) return;
    g_origD12DrawIndexedInstanced(cmd, iPerInst, instCount, startI, baseV, startInst);
}

static bool AttachToLoadedD3D12() {
    HMODULE hD12 = GetModuleHandleW(L"d3d12.dll");
    if (!hD12) return false;
    auto pCreate12 = (PFN_D3D12CreateDevice)GetProcAddress(hD12, "D3D12CreateDevice");
    if (!pCreate12) return false;

    ID3D12Device* dev = nullptr;
    if (FAILED(pCreate12(nullptr, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), (void**)&dev)) || !dev) return false;

    ID3D12CommandAllocator* alloc = nullptr;
    ID3D12GraphicsCommandList* cmdList = nullptr;
    bool ok = false;
    if (SUCCEEDED(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), (void**)&alloc)) && alloc) {
        if (SUCCEEDED(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc, nullptr, __uuidof(ID3D12GraphicsCommandList), (void**)&cmdList)) && cmdList) {
            std::lock_guard<std::mutex> lock(g_hookMutex);
            void** vt = *(void***)cmdList;
            if (InstallInlineHook(vt[12], (void*)HookD12DrawInstanced, (void**)&g_origD12DrawInstanced)) ok = true;
            if (InstallInlineHook(vt[13], (void*)HookD12DrawIndexedInstanced, (void**)&g_origD12DrawIndexedInstanced)) ok = true;
            cmdList->Release();
        }
        alloc->Release();
    }
    dev->Release();
    return ok;
}

static void CleanupRetiredD3D11Objects() {
    ID3D11RasterizerState* rs = g_overrideRS.exchange(nullptr, std::memory_order_acq_rel);
    if (rs) rs->Release();
    ID3D11DepthStencilState* ds = g_overrideDS.exchange(nullptr, std::memory_order_acq_rel);
    if (ds) ds->Release();
    ID3D11BlendState* bs = g_overrideBS.exchange(nullptr, std::memory_order_acq_rel);
    if (bs) bs->Release();
    for (IUnknown* obj : g_retiredObjects) {
        if (obj) obj->Release();
    }
    g_retiredObjects.clear();
    ID3D11Device* dev = g_gameD11Device.exchange(nullptr, std::memory_order_acq_rel);
    if (dev) dev->Release();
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

    int ticks = 0;
    bool triedOpenGL = false;
    bool triedVulkan = false;
    bool triedD3D12 = false;

    while (!g_shuttingDown) {
        Sleep(80);
        ticks++;
        if (!triedOpenGL && ticks >= 12 && InterlockedCompareExchange(&g_drawCounter, 0, 0) == 0) {
            triedOpenGL = true;
            if (AttachToLoadedOpenGL()) {
                flags |= 4;
                InterlockedExchange(&g_apiFlags, flags);
            }
        }
        if (!triedVulkan && ticks >= 24 && InterlockedCompareExchange(&g_drawCounter, 0, 0) == 0) {
            triedVulkan = true;
            if (AttachToLoadedVulkanLive()) {
                flags |= 16;
                InterlockedExchange(&g_apiFlags, flags);
            }
        }
        if (!triedD3D12 && ticks >= 36 && InterlockedCompareExchange(&g_drawCounter, 0, 0) == 0) {
            triedD3D12 = true;
            if (AttachToLoadedD3D12()) {
                flags |= 8;
                InterlockedExchange(&g_apiFlags, flags);
            }
        }
        if (triedOpenGL && triedVulkan && triedD3D12 && flags == 0) {
            break;
        }
        SyncSharedMemory();
    }

    g_overrideRS.store(nullptr, std::memory_order_release);
    g_overrideDS.store(nullptr, std::memory_order_release);
    g_overrideBS.store(nullptr, std::memory_order_release);
    g_rasterDiscard.store(false, std::memory_order_relaxed);
    RemoveAllInlineHooks();
    Sleep(150);
    CleanupRetiredD3D11Objects();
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

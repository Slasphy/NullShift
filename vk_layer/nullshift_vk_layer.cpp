#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#define VKAPI_CALL __stdcall
#define VK_TRUE 1u
#define VK_FALSE 0u
#define VK_SUCCESS 0

typedef uint32_t VkBool32;
typedef uint32_t VkFlags;
typedef int32_t VkResult;
typedef int32_t VkStructureType;
typedef void* VkInstance;
typedef void* VkPhysicalDevice;
typedef void* VkDevice;
typedef void* VkCommandBuffer;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkRenderPass;
typedef void (VKAPI_CALL* PFN_vkVoidFunction)(void);

struct VkBaseInStructure {
    VkStructureType sType;
    const VkBaseInStructure* pNext;
};

struct VkBaseOutStructure {
    VkStructureType sType;
    VkBaseOutStructure* pNext;
};

struct VkPhysicalDeviceFeatures {
    VkBool32 robustBufferAccess;
    VkBool32 fullDrawIndexUint32;
    VkBool32 imageCubeArray;
    VkBool32 independentBlend;
    VkBool32 geometryShader;
    VkBool32 tessellationShader;
    VkBool32 sampleRateShading;
    VkBool32 dualSrcBlend;
    VkBool32 logicOp;
    VkBool32 multiDrawIndirect;
    VkBool32 drawIndirectFirstInstance;
    VkBool32 depthClamp;
    VkBool32 depthBiasClamp;
    VkBool32 fillModeNonSolid;
    VkBool32 depthBounds;
    VkBool32 wideLines;
    VkBool32 largePoints;
    VkBool32 alphaToOne;
    VkBool32 multiViewport;
    VkBool32 samplerAnisotropy;
    VkBool32 textureCompressionETC2;
    VkBool32 textureCompressionASTC_LDR;
    VkBool32 textureCompressionBC;
    VkBool32 occlusionQueryPrecise;
    VkBool32 pipelineStatisticsQuery;
    VkBool32 vertexPipelineStoresAndAtomics;
    VkBool32 fragmentStoresAndAtomics;
    VkBool32 shaderTessellationAndGeometryPointSize;
    VkBool32 shaderImageGatherExtended;
    VkBool32 shaderStorageImageExtendedFormats;
    VkBool32 shaderStorageImageMultisample;
    VkBool32 shaderStorageImageReadWithoutFormat;
    VkBool32 shaderStorageImageWriteWithoutFormat;
    VkBool32 shaderUniformBufferArrayDynamicIndexing;
    VkBool32 shaderSampledImageArrayDynamicIndexing;
    VkBool32 shaderStorageBufferArrayDynamicIndexing;
    VkBool32 shaderStorageImageArrayDynamicIndexing;
    VkBool32 shaderClipDistance;
    VkBool32 shaderCullDistance;
    VkBool32 shaderFloat64;
    VkBool32 shaderInt64;
    VkBool32 shaderInt16;
    VkBool32 shaderResourceResidency;
    VkBool32 shaderResourceMinLod;
    VkBool32 sparseBinding;
    VkBool32 sparseResidencyBuffer;
    VkBool32 sparseResidencyImage2D;
    VkBool32 sparseResidencyImage3D;
    VkBool32 sparseResidency2Samples;
    VkBool32 sparseResidency4Samples;
    VkBool32 sparseResidency8Samples;
    VkBool32 sparseResidency16Samples;
    VkBool32 sparseResidencyAliased;
    VkBool32 variableMultisampleRate;
    VkBool32 inheritedQueries;
};

struct VkPhysicalDeviceFeatures2 {
    VkStructureType sType;
    void* pNext;
    VkPhysicalDeviceFeatures features;
};

struct VkInstanceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    const void* pApplicationInfo;
    uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
};

struct VkDeviceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueCreateInfoCount;
    const void* pQueueCreateInfos;
    uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
    const VkPhysicalDeviceFeatures* pEnabledFeatures;
};

struct VkPipelineRasterizationStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthClampEnable;
    VkBool32 rasterizerDiscardEnable;
    int32_t polygonMode;
    VkFlags cullMode;
    int32_t frontFace;
    VkBool32 depthBiasEnable;
    float depthBiasConstantFactor;
    float depthBiasClamp;
    float depthBiasSlopeFactor;
    float lineWidth;
};

struct VkPipelineMultisampleStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    int32_t rasterizationSamples;
    VkBool32 sampleShadingEnable;
    float minSampleShading;
    const uint32_t* pSampleMask;
    VkBool32 alphaToCoverageEnable;
    VkBool32 alphaToOneEnable;
};

struct VkStencilOpState {
    uint32_t failOp;
    uint32_t passOp;
    uint32_t depthFailOp;
    uint32_t compareOp;
    uint32_t compareMask;
    uint32_t writeMask;
    uint32_t reference;
};

struct VkPipelineDepthStencilStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthTestEnable;
    VkBool32 depthWriteEnable;
    uint32_t depthCompareOp;
    VkBool32 depthBoundsTestEnable;
    VkBool32 stencilTestEnable;
    VkStencilOpState front;
    VkStencilOpState back;
    float minDepthBounds;
    float maxDepthBounds;
};

struct VkPipelineColorBlendAttachmentState {
    VkBool32 blendEnable;
    uint32_t srcColorBlendFactor;
    uint32_t dstColorBlendFactor;
    uint32_t colorBlendOp;
    uint32_t srcAlphaBlendFactor;
    uint32_t dstAlphaBlendFactor;
    uint32_t alphaBlendOp;
    VkFlags colorWriteMask;
};

struct VkPipelineColorBlendStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 logicOpEnable;
    uint32_t logicOp;
    uint32_t attachmentCount;
    const VkPipelineColorBlendAttachmentState* pAttachments;
    float blendConstants[4];
};

struct VkGraphicsPipelineCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t stageCount;
    const void* pStages;
    const void* pVertexInputState;
    const void* pInputAssemblyState;
    const void* pTessellationState;
    const void* pViewportState;
    const VkPipelineRasterizationStateCreateInfo* pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo* pMultisampleState;
    const VkPipelineDepthStencilStateCreateInfo* pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo* pColorBlendState;
    const void* pDynamicState;
    VkPipelineLayout layout;
    VkRenderPass renderPass;
    uint32_t subpass;
    VkPipeline basePipelineHandle;
    int32_t basePipelineIndex;
};

typedef PFN_vkVoidFunction (VKAPI_CALL* PFN_vkGetInstanceProcAddr)(VkInstance, const char*);
typedef PFN_vkVoidFunction (VKAPI_CALL* PFN_vkGetDeviceProcAddr)(VkDevice, const char*);
typedef VkResult (VKAPI_CALL* PFN_vkCreateInstance)(const VkInstanceCreateInfo*, const void*, VkInstance*);
typedef void (VKAPI_CALL* PFN_vkDestroyInstance)(VkInstance, const void*);
typedef void (VKAPI_CALL* PFN_vkGetPhysicalDeviceFeatures)(VkPhysicalDevice, VkPhysicalDeviceFeatures*);
typedef VkResult (VKAPI_CALL* PFN_vkCreateDevice)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*);
typedef void (VKAPI_CALL* PFN_vkDestroyDevice)(VkDevice, const void*);
typedef VkResult (VKAPI_CALL* PFN_vkCreateGraphicsPipelines)(VkDevice, VkPipelineCache, uint32_t, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*);
typedef void (VKAPI_CALL* PFN_vkDestroyPipeline)(VkDevice, VkPipeline, const void*);
typedef void (VKAPI_CALL* PFN_vkCmdBindPipeline)(VkCommandBuffer, int32_t, VkPipeline);
typedef void (VKAPI_CALL* PFN_vkCmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t);
typedef void (VKAPI_CALL* PFN_vkCmdDrawIndexed)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);

struct VkLayerInstanceLink {
    VkLayerInstanceLink* pNext;
    PFN_vkGetInstanceProcAddr pfnNextGetInstanceProcAddr;
    PFN_vkVoidFunction pfnNextGetPhysicalDeviceProcAddr;
};

struct VkLayerInstanceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    int32_t function;
    union {
        VkLayerInstanceLink* pLayerInfo;
        void* pfnSetInstanceLoaderData;
    } u;
};

struct VkLayerDeviceLink {
    VkLayerDeviceLink* pNext;
    PFN_vkGetInstanceProcAddr pfnNextGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr pfnNextGetDeviceProcAddr;
};

struct VkLayerDeviceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    int32_t function;
    union {
        VkLayerDeviceLink* pLayerInfo;
        void* pfnSetDeviceLoaderData;
    } u;
};

struct VkNegotiateLayerInterface {
    int32_t sType;
    void* pNext;
    uint32_t loaderLayerInterfaceVersion;
    PFN_vkGetInstanceProcAddr pfnGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr pfnGetDeviceProcAddr;
    PFN_vkVoidFunction pfnGetPhysicalDeviceProcAddr;
};

#pragma pack(push, 1)
struct NullShiftVulkanSharedConfig {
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

struct InstanceDispatch {
    PFN_vkGetInstanceProcAddr getInstanceProcAddr;
    PFN_vkDestroyInstance destroyInstance;
    PFN_vkGetPhysicalDeviceFeatures getPhysicalDeviceFeatures;
};

struct TwinPipelines {
    VkPipeline wireframe = 0;
    VkPipeline seeThrough = 0;
    VkPipeline noCull = 0;
};

struct DeviceDispatch {
    PFN_vkGetDeviceProcAddr getDeviceProcAddr;
    PFN_vkDestroyDevice destroyDevice;
    PFN_vkCreateGraphicsPipelines createGraphicsPipelines;
    PFN_vkDestroyPipeline destroyPipeline;
    PFN_vkCmdBindPipeline cmdBindPipeline;
    PFN_vkCmdDraw cmdDraw;
    PFN_vkCmdDrawIndexed cmdDrawIndexed;
    VkPhysicalDeviceFeatures supportedFeatures;
};

static std::mutex g_mutex;
static std::unordered_map<void*, InstanceDispatch> g_instanceDispatch;
static std::unordered_map<void*, DeviceDispatch> g_deviceDispatch;
static std::unordered_map<VkPipeline, TwinPipelines> g_twinPipelines;
static NullShiftVulkanSharedConfig g_liveCfg{};
static volatile LONG g_liveCfgValid = 0;
static volatile LONG g_vkDrawCounter = 0;
static DWORD g_lastSyncTick = 0;

static void* GetDispatchKey(void* obj) {
    return *(void**)obj;
}

static bool ReadSharedConfig(NullShiftVulkanSharedConfig& outCfg) {
    bool canWrite = true;
    HANDLE hMap = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, L"Local\\NullShiftVulkanConfig");
    if (!hMap) hMap = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, L"Global\\NullShiftVulkanConfig");
    if (!hMap) {
        canWrite = false;
        hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\NullShiftVulkanConfig");
        if (!hMap) hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Global\\NullShiftVulkanConfig");
    }
    if (!hMap) return false;
    NullShiftVulkanSharedConfig* view = (NullShiftVulkanSharedConfig*)MapViewOfFile(hMap, canWrite ? (FILE_MAP_READ | FILE_MAP_WRITE) : FILE_MAP_READ, 0, 0, sizeof(NullShiftVulkanSharedConfig));
    bool ok = false;
    if (view) {
        if (view->magic == 0x4E53564Bu) {
            if (canWrite) {
                view->liveApiFlags |= 16u;
                view->liveDrawCalls = (uint32_t)InterlockedCompareExchange(&g_vkDrawCounter, 0, 0);
            }
            std::memcpy(&outCfg, view, sizeof(NullShiftVulkanSharedConfig));
            ok = (outCfg.enabled == 1u);
        }
        UnmapViewOfFile(view);
    }
    CloseHandle(hMap);
    return ok;
}

static void RefreshLiveConfigThrottled() {
    DWORD now = GetTickCount();
    if (now - g_lastSyncTick < 80) return;
    g_lastSyncTick = now;
    NullShiftVulkanSharedConfig tmp{};
    if (ReadSharedConfig(tmp)) {
        g_liveCfg = tmp;
        InterlockedExchange(&g_liveCfgValid, 1);
    } else {
        InterlockedExchange(&g_liveCfgValid, 0);
    }
}

static void PatchDeviceFeatures(VkPhysicalDeviceFeatures& dst, const VkPhysicalDeviceFeatures& avail, const NullShiftVulkanSharedConfig& cfg) {
    if (cfg.featFillModeNonSolid && avail.fillModeNonSolid) dst.fillModeNonSolid = VK_TRUE;
    if (cfg.featWideLines && avail.wideLines) dst.wideLines = VK_TRUE;
    if (cfg.featDepthClamp && avail.depthClamp) dst.depthClamp = VK_TRUE;
    if (cfg.featDepthBiasClamp && avail.depthBiasClamp) dst.depthBiasClamp = VK_TRUE;
    if (cfg.featSamplerAnisotropy && avail.samplerAnisotropy) dst.samplerAnisotropy = VK_TRUE;
    if (cfg.featSampleRateShading && avail.sampleRateShading) dst.sampleRateShading = VK_TRUE;
    if (cfg.featLogicOp && avail.logicOp) dst.logicOp = VK_TRUE;
    if (cfg.featAlphaToOne && avail.alphaToOne) dst.alphaToOne = VK_TRUE;
}

static VkResult VKAPI_CALL LayerCreateInstance(const VkInstanceCreateInfo* pCreateInfo, const void* pAllocator, VkInstance* pInstance) {
    VkLayerInstanceCreateInfo* chainInfo = (VkLayerInstanceCreateInfo*)pCreateInfo->pNext;
    while (chainInfo && !(chainInfo->sType == 47 && chainInfo->function == 0)) {
        chainInfo = (VkLayerInstanceCreateInfo*)chainInfo->pNext;
    }
    if (!chainInfo || !chainInfo->u.pLayerInfo) return -3;

    PFN_vkGetInstanceProcAddr gipa = chainInfo->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    chainInfo->u.pLayerInfo = chainInfo->u.pLayerInfo->pNext;

    PFN_vkCreateInstance nextCreate = (PFN_vkCreateInstance)gipa(nullptr, "vkCreateInstance");
    if (!nextCreate) return -3;

    VkResult res = nextCreate(pCreateInfo, pAllocator, pInstance);
    if (res == VK_SUCCESS && pInstance && *pInstance) {
        InstanceDispatch disp{};
        disp.getInstanceProcAddr = gipa;
        disp.destroyInstance = (PFN_vkDestroyInstance)gipa(*pInstance, "vkDestroyInstance");
        disp.getPhysicalDeviceFeatures = (PFN_vkGetPhysicalDeviceFeatures)gipa(*pInstance, "vkGetPhysicalDeviceFeatures");
        std::lock_guard<std::mutex> lock(g_mutex);
        g_instanceDispatch[GetDispatchKey(*pInstance)] = disp;
    }
    return res;
}

static void VKAPI_CALL LayerDestroyInstance(VkInstance instance, const void* pAllocator) {
    if (!instance) return;
    PFN_vkDestroyInstance nextDestroy = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_instanceDispatch.find(GetDispatchKey(instance));
        if (it != g_instanceDispatch.end()) {
            nextDestroy = it->second.destroyInstance;
            g_instanceDispatch.erase(it);
        }
    }
    if (nextDestroy) nextDestroy(instance, pAllocator);
}

static VkResult VKAPI_CALL LayerCreateDevice(VkPhysicalDevice gpu, const VkDeviceCreateInfo* pCreateInfo, const void* pAllocator, VkDevice* pDevice) {
    VkLayerDeviceCreateInfo* chainInfo = (VkLayerDeviceCreateInfo*)pCreateInfo->pNext;
    while (chainInfo && !(chainInfo->sType == 48 && chainInfo->function == 0)) {
        chainInfo = (VkLayerDeviceCreateInfo*)chainInfo->pNext;
    }
    if (!chainInfo || !chainInfo->u.pLayerInfo) return -3;

    PFN_vkGetInstanceProcAddr gipa = chainInfo->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr gdpa = chainInfo->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    chainInfo->u.pLayerInfo = chainInfo->u.pLayerInfo->pNext;

    PFN_vkCreateDevice nextCreate = (PFN_vkCreateDevice)gipa(nullptr, "vkCreateDevice");
    if (!nextCreate) return -3;

    VkPhysicalDeviceFeatures availFeatures{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_instanceDispatch.find(GetDispatchKey(gpu));
        if (it != g_instanceDispatch.end() && it->second.getPhysicalDeviceFeatures) {
            it->second.getPhysicalDeviceFeatures(gpu, &availFeatures);
        }
    }

    VkDeviceCreateInfo modInfo = *pCreateInfo;
    VkPhysicalDeviceFeatures modFeatures{};
    NullShiftVulkanSharedConfig cfg{};
    if (ReadSharedConfig(cfg)) {
        VkPhysicalDeviceFeatures2* feat2 = nullptr;
        VkBaseOutStructure* node = (VkBaseOutStructure*)modInfo.pNext;
        while (node) {
            if (node->sType == 1000059000) {
                feat2 = (VkPhysicalDeviceFeatures2*)node;
                break;
            }
            node = node->pNext;
        }
        if (feat2) {
            PatchDeviceFeatures(feat2->features, availFeatures, cfg);
        } else {
            if (modInfo.pEnabledFeatures) {
                modFeatures = *modInfo.pEnabledFeatures;
            }
            PatchDeviceFeatures(modFeatures, availFeatures, cfg);
            modInfo.pEnabledFeatures = &modFeatures;
        }
    }

    VkResult res = nextCreate(gpu, &modInfo, pAllocator, pDevice);
    if (res == VK_SUCCESS && pDevice && *pDevice) {
        DeviceDispatch disp{};
        disp.getDeviceProcAddr = gdpa;
        disp.destroyDevice = (PFN_vkDestroyDevice)gdpa(*pDevice, "vkDestroyDevice");
        disp.createGraphicsPipelines = (PFN_vkCreateGraphicsPipelines)gdpa(*pDevice, "vkCreateGraphicsPipelines");
        disp.destroyPipeline = (PFN_vkDestroyPipeline)gdpa(*pDevice, "vkDestroyPipeline");
        disp.cmdBindPipeline = (PFN_vkCmdBindPipeline)gdpa(*pDevice, "vkCmdBindPipeline");
        disp.cmdDraw = (PFN_vkCmdDraw)gdpa(*pDevice, "vkCmdDraw");
        disp.cmdDrawIndexed = (PFN_vkCmdDrawIndexed)gdpa(*pDevice, "vkCmdDrawIndexed");
        disp.supportedFeatures = availFeatures;
        std::lock_guard<std::mutex> lock(g_mutex);
        g_deviceDispatch[GetDispatchKey(*pDevice)] = disp;
    }
    return res;
}

static void VKAPI_CALL LayerDestroyDevice(VkDevice device, const void* pAllocator) {
    if (!device) return;
    PFN_vkDestroyDevice nextDestroy = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(device));
        if (it != g_deviceDispatch.end()) {
            nextDestroy = it->second.destroyDevice;
            g_deviceDispatch.erase(it);
        }
    }
    if (nextDestroy) nextDestroy(device, pAllocator);
}

static VkResult VKAPI_CALL LayerCreateGraphicsPipelines(
    VkDevice device,
    VkPipelineCache pipelineCache,
    uint32_t createInfoCount,
    const VkGraphicsPipelineCreateInfo* pCreateInfos,
    const void* pAllocator,
    VkPipeline* pPipelines)
{
    DeviceDispatch disp{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(device));
        if (it == g_deviceDispatch.end() || !it->second.createGraphicsPipelines) return -3;
        disp = it->second;
    }

    NullShiftVulkanSharedConfig cfg{};
    if (!ReadSharedConfig(cfg) || createInfoCount == 0 || !pCreateInfos) {
        return disp.createGraphicsPipelines(device, pipelineCache, createInfoCount, pCreateInfos, pAllocator, pPipelines);
    }

    std::vector<VkGraphicsPipelineCreateInfo> modInfos(pCreateInfos, pCreateInfos + createInfoCount);
    std::vector<VkPipelineRasterizationStateCreateInfo> modRast(createInfoCount);
    std::vector<VkPipelineDepthStencilStateCreateInfo> modDepth(createInfoCount);
    std::vector<VkPipelineColorBlendStateCreateInfo> modBlend(createInfoCount);
    std::vector<VkPipelineMultisampleStateCreateInfo> modMsaa(createInfoCount);
    std::vector<std::vector<VkPipelineColorBlendAttachmentState>> modAttachments(createInfoCount);

    for (uint32_t i = 0; i < createInfoCount; i++) {
        if (modInfos[i].pRasterizationState) {
            modRast[i] = *modInfos[i].pRasterizationState;
            if (cfg.polygonMode >= 0 && cfg.polygonMode <= 2) {
                if (cfg.polygonMode == 0 || disp.supportedFeatures.fillModeNonSolid) {
                    modRast[i].polygonMode = cfg.polygonMode;
                }
            }
            if (cfg.cullMode >= 0 && cfg.cullMode <= 3) {
                modRast[i].cullMode = (VkFlags)cfg.cullMode;
            }
            if (cfg.frontFace == 0 || cfg.frontFace == 1) {
                modRast[i].frontFace = cfg.frontFace;
            }
            if (cfg.lineWidth > 0.0f) {
                modRast[i].lineWidth = (cfg.lineWidth > 1.0f && !disp.supportedFeatures.wideLines) ? 1.0f : cfg.lineWidth;
            }
            if (cfg.depthClampMode == 1 && disp.supportedFeatures.depthClamp) modRast[i].depthClampEnable = VK_TRUE;
            else if (cfg.depthClampMode == 2) modRast[i].depthClampEnable = VK_FALSE;

            if (cfg.rasterizerDiscard) modRast[i].rasterizerDiscardEnable = VK_TRUE;
            if (cfg.depthBiasEnable) {
                modRast[i].depthBiasEnable = VK_TRUE;
                modRast[i].depthBiasConstantFactor = cfg.depthBiasConstant;
                modRast[i].depthBiasSlopeFactor = cfg.depthBiasSlope;
            }
            modInfos[i].pRasterizationState = &modRast[i];
        }

        if (modInfos[i].pDepthStencilState && (cfg.depthTestMode > 0 || cfg.depthWriteMode > 0)) {
            modDepth[i] = *modInfos[i].pDepthStencilState;
            if (cfg.depthTestMode == 1) modDepth[i].depthTestEnable = VK_TRUE;
            else if (cfg.depthTestMode == 2) modDepth[i].depthTestEnable = VK_FALSE;
            if (cfg.depthWriteMode == 1) modDepth[i].depthWriteEnable = VK_TRUE;
            else if (cfg.depthWriteMode == 2) modDepth[i].depthWriteEnable = VK_FALSE;
            modInfos[i].pDepthStencilState = &modDepth[i];
        }

        if (modInfos[i].pColorBlendState && (cfg.colorWriteMask != 0x0Fu || cfg.logicOpMode >= 0)) {
            modBlend[i] = *modInfos[i].pColorBlendState;
            if (cfg.logicOpMode >= 0 && disp.supportedFeatures.logicOp) {
                modBlend[i].logicOpEnable = VK_TRUE;
                modBlend[i].logicOp = (uint32_t)cfg.logicOpMode;
            }
            if (modBlend[i].attachmentCount > 0 && modBlend[i].pAttachments && cfg.colorWriteMask != 0x0Fu) {
                modAttachments[i].assign(modBlend[i].pAttachments, modBlend[i].pAttachments + modBlend[i].attachmentCount);
                for (auto& att : modAttachments[i]) {
                    att.colorWriteMask &= (cfg.colorWriteMask & 0x0Fu);
                }
                modBlend[i].pAttachments = modAttachments[i].data();
            }
            modInfos[i].pColorBlendState = &modBlend[i];
        }

        if (modInfos[i].pMultisampleState && (cfg.sampleShadingEnable || cfg.alphaToCoverage)) {
            modMsaa[i] = *modInfos[i].pMultisampleState;
            if (cfg.sampleShadingEnable && disp.supportedFeatures.sampleRateShading) {
                modMsaa[i].sampleShadingEnable = VK_TRUE;
                modMsaa[i].minSampleShading = cfg.minSampleShading;
            }
            if (cfg.alphaToCoverage) {
                modMsaa[i].alphaToCoverageEnable = VK_TRUE;
            }
            modInfos[i].pMultisampleState = &modMsaa[i];
        }
    }

    VkResult res = disp.createGraphicsPipelines(device, pipelineCache, createInfoCount, pCreateInfos, pAllocator, pPipelines);
    if (res == VK_SUCCESS && pPipelines && createInfoCount > 0) {
        for (uint32_t i = 0; i < createInfoCount; i++) {
            if (!pPipelines[i] || !pCreateInfos[i].pRasterizationState) continue;
            TwinPipelines twins{};
            if (disp.supportedFeatures.fillModeNonSolid) {
                VkGraphicsPipelineCreateInfo wfInfo = pCreateInfos[i];
                VkPipelineRasterizationStateCreateInfo wfRast = *pCreateInfos[i].pRasterizationState;
                wfRast.polygonMode = 1;
                wfRast.cullMode = 0;
                wfInfo.pRasterizationState = &wfRast;
                disp.createGraphicsPipelines(device, pipelineCache, 1, &wfInfo, pAllocator, &twins.wireframe);
            }
            if (pCreateInfos[i].pDepthStencilState) {
                VkGraphicsPipelineCreateInfo stInfo = pCreateInfos[i];
                VkPipelineDepthStencilStateCreateInfo stDepth = *pCreateInfos[i].pDepthStencilState;
                stDepth.depthTestEnable = VK_FALSE;
                stDepth.depthWriteEnable = VK_FALSE;
                stInfo.pDepthStencilState = &stDepth;
                disp.createGraphicsPipelines(device, pipelineCache, 1, &stInfo, pAllocator, &twins.seeThrough);
            }
            if (pCreateInfos[i].pRasterizationState->cullMode != 0) {
                VkGraphicsPipelineCreateInfo ncInfo = pCreateInfos[i];
                VkPipelineRasterizationStateCreateInfo ncRast = *pCreateInfos[i].pRasterizationState;
                ncRast.cullMode = 0;
                ncInfo.pRasterizationState = &ncRast;
                disp.createGraphicsPipelines(device, pipelineCache, 1, &ncInfo, pAllocator, &twins.noCull);
            }
            if (twins.wireframe || twins.seeThrough || twins.noCull) {
                std::lock_guard<std::mutex> lock(g_mutex);
                g_twinPipelines[pPipelines[i]] = twins;
            }
        }
    }
    return res;
}

static void VKAPI_CALL LayerDestroyPipeline(VkDevice device, VkPipeline pipeline, const void* pAllocator) {
    DeviceDispatch disp{};
    TwinPipelines twins{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(device));
        if (it != g_deviceDispatch.end()) disp = it->second;
        auto pit = g_twinPipelines.find(pipeline);
        if (pit != g_twinPipelines.end()) {
            twins = pit->second;
            g_twinPipelines.erase(pit);
        }
    }
    if (disp.destroyPipeline) {
        if (twins.wireframe) disp.destroyPipeline(device, twins.wireframe, pAllocator);
        if (twins.seeThrough) disp.destroyPipeline(device, twins.seeThrough, pAllocator);
        if (twins.noCull) disp.destroyPipeline(device, twins.noCull, pAllocator);
        disp.destroyPipeline(device, pipeline, pAllocator);
    }
}

static void VKAPI_CALL LayerCmdBindPipeline(VkCommandBuffer cmd, int32_t bindPoint, VkPipeline pipeline) {
    RefreshLiveConfigThrottled();
    DeviceDispatch disp{};
    VkPipeline targetPipe = pipeline;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(cmd));
        if (it != g_deviceDispatch.end()) disp = it->second;
        if (bindPoint == 0 && g_liveCfgValid) {
            auto pit = g_twinPipelines.find(pipeline);
            if (pit != g_twinPipelines.end()) {
                if ((g_liveCfg.polygonMode == 1 || g_liveCfg.polygonMode == 2) && pit->second.wireframe) {
                    targetPipe = pit->second.wireframe;
                } else if ((g_liveCfg.depthTestMode == 2 || g_liveCfg.depthWriteMode == 2) && pit->second.seeThrough) {
                    targetPipe = pit->second.seeThrough;
                } else if (g_liveCfg.cullMode == 0 && pit->second.noCull) {
                    targetPipe = pit->second.noCull;
                }
            }
        }
    }
    if (disp.cmdBindPipeline) disp.cmdBindPipeline(cmd, bindPoint, targetPipe);
}

static void VKAPI_CALL LayerCmdDraw(VkCommandBuffer cmd, uint32_t vCount, uint32_t iCount, uint32_t firstV, uint32_t firstI) {
    InterlockedIncrement(&g_vkDrawCounter);
    if (g_liveCfgValid && g_liveCfg.rasterizerDiscard) return;
    PFN_vkCmdDraw fn = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(cmd));
        if (it != g_deviceDispatch.end()) fn = it->second.cmdDraw;
    }
    if (fn) fn(cmd, vCount, iCount, firstV, firstI);
}

static void VKAPI_CALL LayerCmdDrawIndexed(VkCommandBuffer cmd, uint32_t idxCount, uint32_t iCount, uint32_t firstIdx, int32_t vOff, uint32_t firstI) {
    InterlockedIncrement(&g_vkDrawCounter);
    if (g_liveCfgValid && g_liveCfg.rasterizerDiscard) return;
    PFN_vkCmdDrawIndexed fn = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(cmd));
        if (it != g_deviceDispatch.end()) fn = it->second.cmdDrawIndexed;
    }
    if (fn) fn(cmd, idxCount, iCount, firstIdx, vOff, firstI);
}

extern "C" {

PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device, const char* pName) {
    if (!pName) return nullptr;
    if (std::strcmp(pName, "vkGetDeviceProcAddr") == 0) return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
    if (std::strcmp(pName, "vkDestroyDevice") == 0) return (PFN_vkVoidFunction)LayerDestroyDevice;
    if (std::strcmp(pName, "vkCreateGraphicsPipelines") == 0) return (PFN_vkVoidFunction)LayerCreateGraphicsPipelines;
    if (std::strcmp(pName, "vkDestroyPipeline") == 0) return (PFN_vkVoidFunction)LayerDestroyPipeline;
    if (std::strcmp(pName, "vkCmdBindPipeline") == 0) return (PFN_vkVoidFunction)LayerCmdBindPipeline;
    if (std::strcmp(pName, "vkCmdDraw") == 0) return (PFN_vkVoidFunction)LayerCmdDraw;
    if (std::strcmp(pName, "vkCmdDrawIndexed") == 0) return (PFN_vkVoidFunction)LayerCmdDrawIndexed;

    if (!device) return nullptr;
    PFN_vkGetDeviceProcAddr nextGdpa = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_deviceDispatch.find(GetDispatchKey(device));
        if (it != g_deviceDispatch.end()) nextGdpa = it->second.getDeviceProcAddr;
    }
    return nextGdpa ? nextGdpa(device, pName) : nullptr;
}

PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* pName) {
    if (!pName) return nullptr;
    if (std::strcmp(pName, "vkGetInstanceProcAddr") == 0) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (std::strcmp(pName, "vkCreateInstance") == 0) return (PFN_vkVoidFunction)LayerCreateInstance;
    if (std::strcmp(pName, "vkDestroyInstance") == 0) return (PFN_vkVoidFunction)LayerDestroyInstance;
    if (std::strcmp(pName, "vkCreateDevice") == 0) return (PFN_vkVoidFunction)LayerCreateDevice;
    if (std::strcmp(pName, "vkGetDeviceProcAddr") == 0) return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
    if (std::strcmp(pName, "vkDestroyDevice") == 0) return (PFN_vkVoidFunction)LayerDestroyDevice;
    if (std::strcmp(pName, "vkCreateGraphicsPipelines") == 0) return (PFN_vkVoidFunction)LayerCreateGraphicsPipelines;
    if (std::strcmp(pName, "vkDestroyPipeline") == 0) return (PFN_vkVoidFunction)LayerDestroyPipeline;
    if (std::strcmp(pName, "vkCmdBindPipeline") == 0) return (PFN_vkVoidFunction)LayerCmdBindPipeline;
    if (std::strcmp(pName, "vkCmdDraw") == 0) return (PFN_vkVoidFunction)LayerCmdDraw;
    if (std::strcmp(pName, "vkCmdDrawIndexed") == 0) return (PFN_vkVoidFunction)LayerCmdDrawIndexed;

    if (!instance) return nullptr;
    PFN_vkGetInstanceProcAddr nextGipa = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_instanceDispatch.find(GetDispatchKey(instance));
        if (it != g_instanceDispatch.end()) nextGipa = it->second.getInstanceProcAddr;
    }
    return nextGipa ? nextGipa(instance, pName) : nullptr;
}

VkResult VKAPI_CALL vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface* pVersionStruct) {
    if (!pVersionStruct) return -3;
    if (pVersionStruct->loaderLayerInterfaceVersion > 2) {
        pVersionStruct->loaderLayerInterfaceVersion = 2;
    }
    pVersionStruct->pfnGetInstanceProcAddr = vkGetInstanceProcAddr;
    pVersionStruct->pfnGetDeviceProcAddr = vkGetDeviceProcAddr;
    pVersionStruct->pfnGetPhysicalDeviceProcAddr = nullptr;
    return VK_SUCCESS;
}

}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

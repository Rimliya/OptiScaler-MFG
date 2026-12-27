#pragma once
// D3D12 counterpart of MFG-Unlocker's Vulkan input copy. See tools/xemfg-motion/NOTICE.md.
#include <d3d12.h>
#include <wrl/client.h>
#include <nvsdk_ngx.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <utility>

#include "../../shaders/xemfg_motion/XeMfgMotion_Shader.h"
#include "XeMfgMotionStatus.h"

namespace XeMfgMotion
{
using Microsoft::WRL::ComPtr;
struct Rect
{
    UINT x, y, width, height;

    bool Fits(const D3D12_RESOURCE_DESC& desc) const
    {
        return desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D && desc.DepthOrArraySize == 1 &&
               desc.SampleDesc.Count == 1 && width && height && x < desc.Width && y < desc.Height &&
               width <= desc.Width - x && height <= desc.Height - y;
    }
};

template <class T> T Read(NVSDK_NGX_Parameter* parameters, const char* key, T fallback = {})
{
    T value {};
    return NVSDK_NGX_SUCCEED(parameters->Get(key, &value)) ? value : fallback;
}

inline ID3D12Resource* Resource(NVSDK_NGX_Parameter* parameters, const char* key)
{
    if (auto ptr = Read<void*>(parameters, key))
        return static_cast<ID3D12Resource*>(ptr);
    return Read<ID3D12Resource*>(parameters, key);
}

inline DXGI_FORMAT FloatFormat(DXGI_FORMAT format)
{
    switch (format)
    {
    case DXGI_FORMAT_R16G16_FLOAT:
    case DXGI_FORMAT_R16G16_TYPELESS:
        return DXGI_FORMAT_R16G16_FLOAT;
    case DXGI_FORMAT_R32G32_FLOAT:
    case DXGI_FORMAT_R32G32_TYPELESS:
        return DXGI_FORMAT_R32G32_FLOAT;
    default:
        return DXGI_FORMAT_UNKNOWN;
    }
}

struct Plan
{
    Rect source {}, target {};
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    float scaleX = 0, scaleY = 0;

    bool Select(const D3D12_RESOURCE_DESC& motion, const D3D12_RESOURCE_DESC& depth, UINT outputWidth,
                UINT outputHeight, float x, float y)
    {
        format = FloatFormat(motion.Format);
        // Only explicit, display-resolution motion and lower-resolution depth. Leave aligned inputs,
        // padding, cropped views of unrelated aspect ratios and unsupported formats to the provider.
        if (format == DXGI_FORMAT_UNKNOWN || !source.Fits(motion) || !target.Fits(depth) ||
            source.width != outputWidth || source.height != outputHeight || source.width <= target.width + 31 ||
            source.height <= target.height + 31)
            return false;

        const auto a = uint64_t(target.width) * source.height;
        const auto b = uint64_t(target.height) * source.width;
        if ((a > b ? a - b : b - a) > source.width + source.height)
            return false;

        // NGX supplies pixel units already. Match NgxDlssgMotionScale, including its zero-pair convention.
        if (x == 0.0f && y == 0.0f)
            x = y = 1.0f;
        scaleX = x * float(target.width) / float(source.width);
        scaleY = y * float(target.height) / float(source.height);
        return true;
    }
};

// A read-through view only for the synchronous provider call. Do not change the caller's parameter
// types, missing keys or resource pointers, including when the provider rejects the evaluation.
class Parameters final : public NVSDK_NGX_Parameter
{
    NVSDK_NGX_Parameter* base;
    ID3D12Resource* motion;
    const Plan& plan;

  public:
    Parameters(NVSDK_NGX_Parameter* original, ID3D12Resource* texture, const Plan& p)
        : base(original), motion(texture), plan(p)
    {
    }

    template <class T> NVSDK_NGX_Result GetMotion(const char* key, T** out) const
    {
        if (std::strcmp(key, "DLSSG.MVecs") != 0)
            return base->Get(key, out);
        *out = motion;
        return NVSDK_NGX_Result_Success;
    }

    NVSDK_NGX_Result Get(const char* key, ID3D12Resource** out) const override { return GetMotion(key, out); }
    NVSDK_NGX_Result Get(const char* key, void** out) const override { return GetMotion(key, out); }

    NVSDK_NGX_Result Get(const char* key, unsigned int* out) const override
    {
        if (!std::strcmp(key, "DLSSG.MVecsSubrectWidth"))
            *out = plan.target.width;
        else if (!std::strcmp(key, "DLSSG.MVecsSubrectHeight"))
            *out = plan.target.height;
        else if (!std::strcmp(key, "DLSSG.MVecsSubrectBaseX") || !std::strcmp(key, "DLSSG.MVecsSubrectBaseY"))
            *out = 0;
        else
            return base->Get(key, out);
        return NVSDK_NGX_Result_Success;
    }

    NVSDK_NGX_Result Get(const char* key, float* out) const override
    {
        if (!std::strcmp(key, "DLSSG.MvecScaleX"))
            *out = plan.scaleX;
        else if (!std::strcmp(key, "DLSSG.MvecScaleY"))
            *out = plan.scaleY;
        else
            return base->Get(key, out);
        return NVSDK_NGX_Result_Success;
    }

    NVSDK_NGX_Result Get(const char* k, int* v) const override { return base->Get(k, v); }
    NVSDK_NGX_Result Get(const char* k, double* v) const override { return base->Get(k, v); }
    NVSDK_NGX_Result Get(const char* k, unsigned long long* v) const override { return base->Get(k, v); }
    NVSDK_NGX_Result Get(const char* k, ID3D11Resource** v) const override { return base->Get(k, v); }
    void Set(const char* k, int v) override { base->Set(k, v); }
    void Set(const char* k, unsigned int v) override { base->Set(k, v); }
    void Set(const char* k, unsigned long long v) override { base->Set(k, v); }
    void Set(const char* k, float v) override { base->Set(k, v); }
    void Set(const char* k, double v) override { base->Set(k, v); }
    void Set(const char* k, ID3D11Resource* v) override { base->Set(k, v); }
    void Set(const char* k, ID3D12Resource* v) override { base->Set(k, v); }
    void Set(const char* k, void* v) override { base->Set(k, v); }
    void Reset() override { base->Reset(); }
};

struct Pipeline
{
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> shader;

    bool Init(ID3D12Device* d)
    {
        const D3D12_DESCRIPTOR_RANGE ranges[] = {
            { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0 },
            { D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0, 0, 1 },
        };
        D3D12_ROOT_PARAMETER args[2] {};
        args[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        args[0].DescriptorTable = { 2, ranges };
        args[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        args[1].Constants = { 0, 0, 4 };
        const D3D12_ROOT_SIGNATURE_DESC desc { 2, args, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE };
        ComPtr<ID3DBlob> blob;
        if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr)) ||
            FAILED(d->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root))))
            return false;
        D3D12_COMPUTE_PIPELINE_STATE_DESC state {};
        state.pRootSignature = root.Get();
        state.CS = { XeMfgMotion_cso, sizeof(XeMfgMotion_cso) };
        if (FAILED(d->CreateComputePipelineState(&state, IID_PPV_ARGS(&shader))))
            return false;
        device = d;
        return true;
    }
};

// Copy the active rect to a private SRV. Its descriptors never point into a rotating swap chain,
// are never rewritten in flight and also work for a source with DENY_SHADER_RESOURCE.
struct Images
{
    ComPtr<ID3D12Resource> input, output;
    ComPtr<ID3D12DescriptorHeap> heap;
    UINT width = 0, height = 0, capacityX = 0, capacityY = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;

    bool Fits(const Plan& p) const
    {
        return format == p.format && width == p.source.width && height == p.source.height &&
               capacityX >= p.target.width && capacityY >= p.target.height;
    }

    bool Init(ID3D12Device* device, const Plan& p)
    {
        width = p.source.width;
        height = p.source.height;
        format = p.format;
        capacityX = p.target.width;
        capacityY = p.target.height;
        const D3D12_HEAP_PROPERTIES props { D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                            D3D12_MEMORY_POOL_UNKNOWN, 1, 1 };
        D3D12_RESOURCE_DESC tex { D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                  0,
                                  width,
                                  height,
                                  1,
                                  1,
                                  format,
                                  { 1, 0 },
                                  D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                  D3D12_RESOURCE_FLAG_NONE };
        if (FAILED(device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &tex, D3D12_RESOURCE_STATE_COPY_DEST,
                                                   nullptr, IID_PPV_ARGS(&input))))
            return false;
        tex.Width = capacityX;
        tex.Height = capacityY;
        tex.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        if (FAILED(device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &tex, D3D12_RESOURCE_STATE_COPY_DEST,
                                                   nullptr, IID_PPV_ARGS(&output))))
            return false;

        const D3D12_DESCRIPTOR_HEAP_DESC desc { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 2,
                                                D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
        if (FAILED(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&heap))))
            return false;
        auto cpu = heap->GetCPUDescriptorHandleForHeapStart();
        device->CreateShaderResourceView(input.Get(), nullptr, cpu);
        cpu.ptr += device->GetDescriptorHandleIncrementSize(desc.Type);
        device->CreateUnorderedAccessView(output.Get(), nullptr, nullptr, cpu);
        return true;
    }

    void Record(ID3D12GraphicsCommandList* list, ID3D12Resource* source, const Plan& p, const Pipeline& pipeline)
    {
        constexpr auto copy = D3D12_RESOURCE_STATE_COPY_DEST;
        D3D12_RESOURCE_BARRIER barriers[3] {};
        barriers[0].Transition = { source, 0, copy, D3D12_RESOURCE_STATE_COPY_SOURCE };
        list->ResourceBarrier(1, barriers);
        const D3D12_TEXTURE_COPY_LOCATION dst { input.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} };
        const D3D12_TEXTURE_COPY_LOCATION src { source, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} };
        const auto& r = p.source;
        const D3D12_BOX box { r.x, r.y, 0, r.x + r.width, r.y + r.height, 1 };
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
        barriers[0].Transition = { source, 0, D3D12_RESOURCE_STATE_COPY_SOURCE, copy };
        barriers[1].Transition = { input.Get(), 0, copy, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE };
        barriers[2].Transition = { output.Get(), 0, copy, D3D12_RESOURCE_STATE_UNORDERED_ACCESS };
        list->ResourceBarrier(3, barriers);
        ID3D12DescriptorHeap* heaps[] = { heap.Get() };
        list->SetDescriptorHeaps(1, heaps);
        list->SetComputeRootSignature(pipeline.root.Get());
        list->SetPipelineState(pipeline.shader.Get());
        list->SetComputeRootDescriptorTable(0, heap->GetGPUDescriptorHandleForHeapStart());
        const UINT size[] { p.target.width, p.target.height, r.width, r.height };
        list->SetComputeRoot32BitConstants(1, 4, size, 0);
        list->Dispatch((size[0] + 7) / 8, (size[1] + 7) / 8, 1);
        for (int i : { 1, 2 })
            std::swap(barriers[i].Transition.StateBefore, barriers[i].Transition.StateAfter);
        list->ResourceBarrier(2, barriers + 1);
    }
};

// Lifetime follows one NGX feature. On resize or release, use the host's GPU retirement queue.
class Adapter
{
    void (*defer)(std::shared_ptr<void>);
    std::mutex mutex;
    std::atomic<Status> latest {};
    bool enabledForBatch = false;
    std::shared_ptr<Pipeline> pipeline;
    std::shared_ptr<Images> images;
    UINT lastIndex = 0, lastCount = 0;
    Plan previous {};
    UINT announcements = 0;
    bool loggedSkip = false;

    bool Ensure(ID3D12Device* device, const Plan& p)
    {
        if (pipeline && pipeline->device.Get() != device)
            Reset();
        if (!pipeline)
        {
            auto next = std::make_shared<Pipeline>();
            if (!next->Init(device))
                return false;
            pipeline = std::move(next);
        }
        if (!images || !images->Fits(p))
        {
            auto next = std::make_shared<Images>();
            if (!next->Init(device, p))
                return false;
            if (images)
                defer(std::move(images));
            images = std::move(next);
            lastIndex = 0;
        }
        return true;
    }

  public:
    explicit Adapter(void (*retire)(std::shared_ptr<void>)) : defer(retire) {}
    ~Adapter() { Reset(); }

    // The menu must not wait for a provider call while holding the live handle registry lock.
    Status Latest() const { return latest.load(std::memory_order_relaxed); }

    // Called with the feature locked exclusively, or by Ensure under the adapter lock.
    void Reset()
    {
        if (images)
            defer(std::move(images));
        if (pipeline)
            defer(std::move(pipeline));
        lastIndex = 0;
        previous = {};
        announcements = 0;
        loggedSkip = false;
        latest.store({}, std::memory_order_relaxed);
    }

    template <class Evaluate, class OnChange>
    NVSDK_NGX_Result Run(ID3D12GraphicsCommandList* list, NVSDK_NGX_Parameter* parameters, Evaluate evaluate,
                         OnChange changed, bool enabled = true)
    {
        std::unique_lock lock(mutex);
        const auto index = parameters ? Read<UINT>(parameters, "DLSSG.MultiFrameIndex", 1) : 1;
        // A menu click between two generated frames must not change their input texture.
        if (index == 1 && enabledForBatch != enabled)
        {
            if (!enabled)
                Reset();
            enabledForBatch = enabled;
        }
        if (!enabledForBatch)
        {
            lock.unlock();
            return evaluate(parameters);
        }

        Plan p;
        auto publish = [&](Phase phase, const char* reason = nullptr)
        {
            latest.store({ Status::Clock::now(), phase, p.source.width, p.source.height, p.target.width,
                           p.target.height, reason },
                         std::memory_order_relaxed);
        };
        auto original = [&](Phase phase, const char* reason = nullptr)
        {
            lastIndex = 0;
            publish(phase, reason);
            return evaluate(parameters);
        };
        if (!list || !parameters ||
            (list->GetType() != D3D12_COMMAND_LIST_TYPE_DIRECT && list->GetType() != D3D12_COMMAND_LIST_TYPE_COMPUTE))
            return original(Phase::Skipped, "missing inputs or invalid command list");
        if (!Read<int>(parameters, "DLSSG.EnableInterp", 1))
            return original(Phase::Paused);

        p.source = { Read<UINT>(parameters, "DLSSG.MVecsSubrectBaseX"),
                     Read<UINT>(parameters, "DLSSG.MVecsSubrectBaseY"),
                     Read<UINT>(parameters, "DLSSG.MVecsSubrectWidth"),
                     Read<UINT>(parameters, "DLSSG.MVecsSubrectHeight") };
        p.target = { Read<UINT>(parameters, "DLSSG.DepthSubrectBaseX"),
                     Read<UINT>(parameters, "DLSSG.DepthSubrectBaseY"),
                     Read<UINT>(parameters, "DLSSG.DepthSubrectWidth"),
                     Read<UINT>(parameters, "DLSSG.DepthSubrectHeight") };
        if (!p.source.width || !p.source.height || !p.target.width || !p.target.height)
            return original(Phase::Skipped, "missing input dimensions");

        auto* motion = Resource(parameters, "DLSSG.MVecs");
        auto* depth = Resource(parameters, "DLSSG.Depth");
        auto* backbuffer = Resource(parameters, "DLSSG.Backbuffer");
        if (!motion || !depth || !backbuffer)
            return original(Phase::Skipped, "missing texture");
        if (p.source.width == p.target.width && p.source.height == p.target.height)
            return original(Phase::Matched);
        if (p.source.width <= p.target.width || p.source.height <= p.target.height)
            return original(Phase::Skipped, "motion is not larger than depth");
        const auto output = backbuffer->GetDesc();
        const auto input = motion->GetDesc();
        auto skip = [&](const char* reason)
        {
            if (!loggedSkip)
            {
                loggedSkip = true;
                changed(p, input.Format, reason);
            }
            return original(Phase::Skipped, reason);
        };
        if (!p.Select(input, depth->GetDesc(), UINT(output.Width), output.Height,
                      Read<float>(parameters, "DLSSG.MvecScaleX", 1.0f),
                      Read<float>(parameters, "DLSSG.MvecScaleY", 1.0f)))
            return skip(p.format == DXGI_FORMAT_UNKNOWN ? "unsupported motion format" : "incompatible input rects");

        ComPtr<ID3D12Device> device, owner;
        if (FAILED(list->GetDevice(IID_PPV_ARGS(&device))) || FAILED(motion->GetDevice(IID_PPV_ARGS(&owner))) ||
            device.Get() != owner.Get())
            return skip("device mismatch");
        if (!Ensure(device.Get(), p))
            return skip("compute resources unavailable");

        // Like the plugin's NewBatch: later interpolations consume the same captured frame. A
        // skipped index, a restart or a new set of input sizes must still have a valid first copy.
        const auto count = Read<UINT>(parameters, "DLSSG.MultiFrameCount", 1);
        const bool resized = previous.target.width != p.target.width || previous.target.height != p.target.height ||
                             previous.source.width != p.source.width || previous.source.height != p.source.height ||
                             previous.format != p.format;
        if (!lastIndex || index <= lastIndex || count != lastCount || resized)
        {
            images->Record(list, motion, p, *pipeline);
            if (resized && announcements < 8)
            {
                ++announcements;
                changed(p, input.Format, nullptr);
            }
        }

        Parameters adapted(parameters, images->output.Get(), p);
        const auto result = evaluate(&adapted);
        previous = p;
        lastCount = count;
        lastIndex = NVSDK_NGX_SUCCEED(result) ? index : 0;
        publish(NVSDK_NGX_SUCCEED(result) ? Phase::Active : Phase::Failed);
        return result;
    }
};
} // namespace XeMfgMotion

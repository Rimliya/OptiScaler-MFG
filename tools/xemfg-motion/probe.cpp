// Isolated synthetic D3D12 test. No game, system changes or driver configuration needed.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <framegen/nvngx/XeMfgMotion_Dx12.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
using namespace XeMfgMotion;

#define CHECK(x)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(x))                                                                                                      \
            throw std::runtime_error(#x);                                                                              \
    } while (false)
#define DX(op)                                                                                                         \
    do                                                                                                                 \
    {                                                                                                                  \
        HRESULT hr_ = (op);                                                                                            \
        if (FAILED(hr_))                                                                                               \
        {                                                                                                              \
            printf("HRESULT %08x at %d\n", unsigned(hr_), __LINE__);                                                   \
            throw std::runtime_error(#op);                                                                             \
        }                                                                                                              \
    } while (false)

struct Table final : NVSDK_NGX_Parameter
{
    using Value =
        std::variant<unsigned long long, float, double, unsigned int, int, ID3D11Resource*, ID3D12Resource*, void*>;
    std::unordered_map<std::string, Value> values;
#define FIELD(T)                                                                                                       \
    void Set(const char* k, T v) override { values[k] = v; }                                                           \
    NVSDK_NGX_Result Get(const char* k, T* v) const override                                                           \
    {                                                                                                                  \
        auto it = values.find(k);                                                                                      \
        if (it == values.end())                                                                                        \
            return NVSDK_NGX_Result_Fail;                                                                              \
        if (auto item = std::get_if<T>(&it->second))                                                                   \
        {                                                                                                              \
            *v = *item;                                                                                                \
            return NVSDK_NGX_Result_Success;                                                                           \
        }                                                                                                              \
        return NVSDK_NGX_Result_Fail;                                                                                  \
    }
    FIELD(unsigned long long)
    FIELD(float)
    FIELD(double)
    FIELD(unsigned int)
    FIELD(int)
    FIELD(ID3D11Resource*)
    FIELD(ID3D12Resource*)
    FIELD(void*)
#undef FIELD
    void Reset() override { values.clear(); }
};

struct GPU
{
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    UINT64 tick = 0;
    HANDLE event = nullptr;
    D3D12_COMMAND_LIST_TYPE type;

    explicit GPU(bool warp = false, bool compute = false)
        : type(compute ? D3D12_COMMAND_LIST_TYPE_COMPUTE : D3D12_COMMAND_LIST_TYPE_DIRECT)
    {
        ComPtr<IDXGIFactory6> factory;
        DX(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        if (warp)
            DX(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)));
        else
            DX(factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)));
        DXGI_ADAPTER_DESC1 info {};
        DX(adapter->GetDesc1(&info));
        printf("GPU %ls type=%s\n", info.Description, compute ? "compute" : "direct");
        DX(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)));
        D3D12_COMMAND_QUEUE_DESC desc {};
        desc.Type = type;
        DX(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue)));
        DX(device->CreateCommandAllocator(type, IID_PPV_ARGS(&allocator)));
        DX(device->CreateCommandList(0, type, allocator.Get(), nullptr, IID_PPV_ARGS(&list)));
        DX(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        CHECK(event);
    }
    ~GPU()
    {
        if (event)
            CloseHandle(event);
    }

    void Submit()
    {
        DX(list->Close());
        ID3D12CommandList* lists[] { list.Get() };
        queue->ExecuteCommandLists(1, lists);
        DX(queue->Signal(fence.Get(), ++tick));
        DX(fence->SetEventOnCompletion(tick, event));
        CHECK(WaitForSingleObject(event, 30000) == WAIT_OBJECT_0);
        DX(device->GetDeviceRemovedReason());
        DX(allocator->Reset());
        DX(list->Reset(allocator.Get(), nullptr));
    }

    ComPtr<ID3D12Resource> Texture(UINT width, UINT height, DXGI_FORMAT format,
                                   D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST,
                                   D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE)
    {
        const D3D12_HEAP_PROPERTIES props { D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                            D3D12_MEMORY_POOL_UNKNOWN, 1, 1 };
        const D3D12_RESOURCE_DESC desc {
            D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0,    width, height, 1, 1, format, { 1, 0 },
            D3D12_TEXTURE_LAYOUT_UNKNOWN,       flags
        };
        ComPtr<ID3D12Resource> texture;
        DX(device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr,
                                           IID_PPV_ARGS(&texture)));
        return texture;
    }

    void Transition(ID3D12Resource* r, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
    {
        D3D12_RESOURCE_BARRIER b {};
        b.Transition = { r, 0, before, after };
        list->ResourceBarrier(1, &b);
    }
};

struct Transfer
{
    ComPtr<ID3D12Resource> buffer;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp {};
    UINT64 total = 0;

    Transfer(GPU& gpu, ID3D12Resource* texture, bool upload)
    {
        const auto tex = texture->GetDesc();
        gpu.device->GetCopyableFootprints(&tex, 0, 1, 0, &fp, nullptr, nullptr, &total);
        D3D12_HEAP_PROPERTIES props { upload ? D3D12_HEAP_TYPE_UPLOAD : D3D12_HEAP_TYPE_READBACK,
                                      D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1 };
        const D3D12_RESOURCE_DESC desc { D3D12_RESOURCE_DIMENSION_BUFFER,
                                         0,
                                         total,
                                         1,
                                         1,
                                         1,
                                         DXGI_FORMAT_UNKNOWN,
                                         { 1, 0 },
                                         D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
                                         D3D12_RESOURCE_FLAG_NONE };
        DX(gpu.device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc,
                                               upload ? D3D12_RESOURCE_STATE_GENERIC_READ
                                                      : D3D12_RESOURCE_STATE_COPY_DEST,
                                               nullptr, IID_PPV_ARGS(&buffer)));
    }

    template <class T, class Fn> void Map(bool write, Fn fn)
    {
        BYTE* bytes = nullptr;
        const D3D12_RANGE span { 0, size_t(total) }, empty { 0, 0 };
        DX(buffer->Map(0, write ? &empty : &span, reinterpret_cast<void**>(&bytes)));
        for (UINT y = 0; y < fp.Footprint.Height; y++)
            fn(reinterpret_cast<T*>(bytes + fp.Offset + size_t(y) * fp.Footprint.RowPitch), y, fp.Footprint.Width);
        buffer->Unmap(0, write ? &span : &empty);
    }

    void Copy(GPU& gpu, ID3D12Resource* tex, bool upload, D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST)
    {
        const auto copy = upload ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_COPY_SOURCE;
        if (state != copy)
            gpu.Transition(tex, state, copy);
        D3D12_TEXTURE_COPY_LOCATION a { buffer.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {} };
        a.PlacedFootprint = fp;
        D3D12_TEXTURE_COPY_LOCATION b { tex, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} };
        gpu.list->CopyTextureRegion(upload ? &b : &a, 0, 0, 0, upload ? &a : &b, nullptr);
        if (state != copy)
            gpu.Transition(tex, copy, state);
    }
};

void SetInputs(Table& t, ID3D12Resource* back, ID3D12Resource* depth, Rect d, ID3D12Resource* motion, Rect m, float sx,
               float sy, UINT count = 1)
{
    t.Set("DLSSG.Backbuffer", back);
    t.Set("DLSSG.Depth", depth);
    t.Set("DLSSG.DepthSubrectWidth", d.width);
    t.Set("DLSSG.DepthSubrectHeight", d.height);
    t.Set("DLSSG.DepthSubrectBaseX", d.x);
    t.Set("DLSSG.DepthSubrectBaseY", d.y);
    t.Set("DLSSG.MVecs", motion);
    t.Set("DLSSG.MVecsSubrectWidth", m.width);
    t.Set("DLSSG.MVecsSubrectHeight", m.height);
    t.Set("DLSSG.MVecsSubrectBaseX", m.x);
    t.Set("DLSSG.MVecsSubrectBaseY", m.y);
    t.Set("DLSSG.MvecScaleX", sx);
    t.Set("DLSSG.MvecScaleY", sy);
    t.Set("DLSSG.EnableInterp", 1);
    t.Set("DLSSG.MultiFrameIndex", 1u);
    t.Set("DLSSG.MultiFrameCount", count);
}

template <class T> T Pattern(UINT x, UINT y)
{
    // Two finite channels. Adjacent pixels differ, with sign changes on each axis.
    if constexpr (sizeof(T) == 4)
        return (0x3400u + (x % 4096u) + ((x & 1) << 15)) | ((0x3400u + (y % 4096u) + ((y & 1) << 15)) << 16);
    else
        return (0x3e800000ull + x + (uint64_t(x & 1) << 31)) | ((0x3e800000ull + y + (uint64_t(y & 1) << 31)) << 32);
}

static std::vector<std::shared_ptr<void>> retired;
void Retire(std::shared_ptr<void> p) { retired.push_back(std::move(p)); }

template <class T>
void CheckCopy(GPU& gpu, Adapter& adapter, DXGI_FORMAT format, Rect m, Rect d, UINT padding, float sx, float sy,
               bool asVoid = false)
{
    auto back = gpu.Texture(m.width, m.height, DXGI_FORMAT_R8G8B8A8_UNORM);
    auto depth = gpu.Texture(d.width + padding + d.x, d.height + d.y, DXGI_FORMAT_R32_TYPELESS);
    auto motion = gpu.Texture(m.width + m.x, m.height + m.y, format);
    Transfer upload(gpu, motion.Get(), true);
    upload.Map<T>(true,
                  [](T* row, UINT y, UINT w)
                  {
                      for (UINT x = 0; x < w; ++x)
                          row[x] = Pattern<T>(x, y);
                  });
    upload.Copy(gpu, motion.Get(), true);
    Table t;
    SetInputs(t, back.Get(), depth.Get(), d, motion.Get(), m, sx, sy, 3);
    if (asVoid)
        t.Set("DLSSG.MVecs", static_cast<void*>(motion.Get()));
    UINT validCalls = 0;
    std::unique_ptr<Transfer> read;
    ID3D12Resource* adaptedMotion = nullptr;
    for (UINT i = 1; i <= 3; ++i)
    {
        t.Set("DLSSG.MultiFrameIndex", i);
        const auto snapshot = t.values;
        const auto result = adapter.Run(
            gpu.list.Get(), &t,
            [&](NVSDK_NGX_Parameter* view)
            {
                CHECK(view != &t && Resource(view, "DLSSG.Depth") == depth.Get());
                auto* out = Resource(view, "DLSSG.MVecs");
                CHECK(out && out != motion.Get() && Read<ID3D12Resource*>(view, "DLSSG.MVecs") == out);
                CHECK(Read<UINT>(view, "DLSSG.MVecsSubrectWidth") == d.width);
                CHECK(Read<UINT>(view, "DLSSG.MVecsSubrectHeight") == d.height);
                CHECK(Read<UINT>(view, "DLSSG.MVecsSubrectBaseX", 99u) == 0 &&
                      Read<UINT>(view, "DLSSG.MVecsSubrectBaseY", 99u) == 0);
                CHECK(Read<UINT>(view, "DLSSG.DepthSubrectBaseX") == d.x &&
                      Read<UINT>(view, "DLSSG.DepthSubrectBaseY") == d.y);
                const bool zero = !sx && !sy;
                CHECK(std::abs(Read<float>(view, "DLSSG.MvecScaleX") - float((zero ? 1.0 : sx) * d.width / m.width)) <
                      0.0002f);
                CHECK(std::abs(Read<float>(view, "DLSSG.MvecScaleY") - float((zero ? 1.0 : sy) * d.height / m.height)) <
                      0.0002f);
                if (!adaptedMotion)
                    adaptedMotion = out;
                CHECK(out == adaptedMotion);
                ++validCalls;
                if (i == 3)
                {
                    read = std::make_unique<Transfer>(gpu, out, false);
                    read->Copy(gpu, out, false);
                    return NVSDK_NGX_Result_Fail;
                }
                return NVSDK_NGX_Result_Success;
            },
            // Switching off after subframe 1 must leave this entire batch adapted.
            [](const Plan&, DXGI_FORMAT, const char* reason) { CHECK(!reason); }, i == 1);
        CHECK((i == 3 ? NVSDK_NGX_Result_Fail : NVSDK_NGX_Result_Success) == result);
        const auto s = adapter.Latest();
        CHECK(s.phase == (i == 3 ? Phase::Failed : Phase::Active));
        CHECK(s.sourceWidth == m.width && s.sourceHeight == m.height && s.targetWidth == d.width &&
              s.targetHeight == d.height);
        CHECK(s.Current(s.updated + std::chrono::milliseconds(499)).phase == s.phase);
        CHECK(s.Current(s.updated + std::chrono::milliseconds(500)).phase == Phase::Waiting);
        CHECK(snapshot == t.values);
    }
    CHECK(validCalls == 3 && read);
    // The next base frame takes the new setting. Re-enabling in the middle must also wait.
    for (UINT i = 1; i <= 3; ++i)
    {
        t.Set("DLSSG.MultiFrameIndex", i);
        adapter.Run(
            gpu.list.Get(), &t,
            [&](NVSDK_NGX_Parameter* view)
            {
                CHECK(view == &t);
                return NVSDK_NGX_Result_Success;
            },
            [](const Plan&, DXGI_FORMAT, const char*) { CHECK(false); }, i != 1);
        CHECK(adapter.Latest().phase == Phase::Waiting);
    }
    gpu.Submit();
    retired.clear();
    uint64_t samples = 0, errors = 0;
    read->Map<T>(false,
                 [&](T* row, UINT y, UINT w)
                 {
                     CHECK(w >= d.width);
                     if (y >= d.height)
                         return;
                     const UINT syRef = m.y + UINT(std::floor((double(y) + 0.5) * m.height / d.height));
                     for (UINT x = 0; x < d.width; ++x)
                     {
                         const UINT sxRef = m.x + UINT(std::floor((double(x) + 0.5) * m.width / d.width));
                         ++samples;
                         errors += (row[x] != Pattern<T>(sxRef, syRef));
                     }
                 });
    printf("readback format=%u src=%ux%u+%u,%u dst=%ux%u depthPad=%u samples=%llu errors=%llu\n", UINT(format), m.width,
           m.height, m.x, m.y, d.width, d.height, padding, samples, errors);
    CHECK(!errors && samples == uint64_t(d.width) * d.height);
}

void CheckBypass(GPU& gpu, Adapter& adapter)
{
    auto back = gpu.Texture(2276, 1280, DXGI_FORMAT_R8G8B8A8_UNORM);
    auto depth = gpu.Texture(1512, 840, DXGI_FORMAT_R32_TYPELESS);
    auto motion = gpu.Texture(1512, 840, DXGI_FORMAT_R16G16_TYPELESS);
    Table t;
    SetInputs(t, back.Get(), depth.Get(), { 0, 0, 1512, 840 }, motion.Get(), { 0, 0, 1512, 840 }, 1512, 840);
    auto bypass = [&](Phase expected = Phase::Skipped)
    {
        auto snapshot = t.values;
        const auto result = adapter.Run(
            gpu.list.Get(), &t,
            [&](NVSDK_NGX_Parameter* view)
            {
                CHECK(view == &t);
                return NVSDK_NGX_Result_Success;
            },
            [](const Plan&, DXGI_FORMAT, const char* reason) { CHECK(reason); });
        CHECK(result == NVSDK_NGX_Result_Success && t.values == snapshot);
        const auto status = adapter.Latest();
        CHECK(status.phase == expected && (status.reason != nullptr) == (expected == Phase::Skipped));
    };
    bypass(Phase::Matched);
    auto full = gpu.Texture(2276, 1280, DXGI_FORMAT_R16G16_FLOAT);
    SetInputs(t, back.Get(), depth.Get(), { 0, 0, 1512, 840 }, full.Get(), { 0, 0, 2276, 1280 }, 1, 1);
    bypass(); // incompatible aspect ratio
    t.Set("DLSSG.DepthSubrectWidth", 1494u);
    t.Set("DLSSG.EnableInterp", 0);
    bypass(Phase::Paused);
    t.Set("DLSSG.EnableInterp", 1);
    t.Set("DLSSG.MVecsSubrectBaseX", 0xffffffffu);
    bypass();
    t.Set("DLSSG.MVecsSubrectBaseX", 0u);
    t.values.erase("DLSSG.MVecsSubrectWidth");
    bypass();
    t.Set("DLSSG.MVecsSubrectWidth", 2276u);
    auto unsupported = gpu.Texture(2276, 1280, DXGI_FORMAT_R16G16_UINT);
    t.Set("DLSSG.MVecs", unsupported.Get());
    bypass();
    t.Set("DLSSG.MVecs", full.Get());
    t.Set("DLSSG.DepthSubrectWidth", 1513u);
    bypass();
    t.Set("DLSSG.DepthSubrectWidth", 1494u);
    t.values.erase("DLSSG.Depth");
    bypass();
    printf("bypass: matched ZZZ, unrelated aspect, disabled, offset overflow, absent rect, unsupported, invalid depth, "
           "missing depth OK\n");
}

void PixelTests(bool warp, bool compute)
{
    GPU gpu(warp, compute);
    Adapter adapter(Retire);
    CheckBypass(gpu, adapter);
    const Rect native { 0, 0, 2560, 1440 }, quality { 0, 0, 1707, 960 }, ultra { 0, 0, 1920, 1080 };
    CheckCopy<uint32_t>(gpu, adapter, DXGI_FORMAT_R16G16_TYPELESS, native, quality, 1, 2560, -1440);
    CheckCopy<uint32_t>(gpu, adapter, DXGI_FORMAT_R16G16_FLOAT, native, ultra, 0, 1, 1, true);
    CheckCopy<uint32_t>(gpu, adapter, DXGI_FORMAT_R16G16_FLOAT, native, quality, 1, 0, 0);
    CheckCopy<uint64_t>(gpu, adapter, DXGI_FORMAT_R32G32_FLOAT, native, quality, 1, -1, 1);
    CheckCopy<uint64_t>(gpu, adapter, DXGI_FORMAT_R32G32_TYPELESS, { 9, 5, 1280, 720 }, { 3, 1, 853, 480 }, 3, -1280,
                        720);
    adapter.Reset();
    CHECK(adapter.Latest().phase == Phase::Waiting);
    retired.clear();
    DX(gpu.device->GetDeviceRemovedReason());
    printf("Motion status, timeout and next-batch toggle OK\nPIXEL_TEST_OK\n");
}

void TimestampTests()
{
    GPU gpu;
    constexpr UINT rounds = 150, warmup = 30, n = rounds + warmup;
    UINT64 frequency = 0;
    DX(gpu.queue->GetTimestampFrequency(&frequency));
    CHECK(frequency);
    ComPtr<ID3D12QueryHeap> timestamps;
    D3D12_QUERY_HEAP_DESC q { D3D12_QUERY_HEAP_TYPE_TIMESTAMP, n * 2, 0 };
    DX(gpu.device->CreateQueryHeap(&q, IID_PPV_ARGS(&timestamps)));
    ComPtr<ID3D12QueryHeap> stats;
    const D3D12_QUERY_HEAP_DESC statsDesc { D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS, 1, 0 };
    DX(gpu.device->CreateQueryHeap(&statsDesc, IID_PPV_ARGS(&stats)));
    ComPtr<ID3D12Resource> results;
    const D3D12_HEAP_PROPERTIES props { D3D12_HEAP_TYPE_READBACK, D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                        D3D12_MEMORY_POOL_UNKNOWN, 1, 1 };
    const D3D12_RESOURCE_DESC desc { D3D12_RESOURCE_DIMENSION_BUFFER,
                                     0,
                                     n * 2 * sizeof(UINT64) + sizeof(D3D12_QUERY_DATA_PIPELINE_STATISTICS),
                                     1,
                                     1,
                                     1,
                                     DXGI_FORMAT_UNKNOWN,
                                     { 1, 0 },
                                     D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
                                     D3D12_RESOURCE_FLAG_NONE };
    DX(gpu.device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                           IID_PPV_ARGS(&results)));
    auto motion = gpu.Texture(2560, 1440, DXGI_FORMAT_R16G16_FLOAT);
    auto back = gpu.Texture(2560, 1440, DXGI_FORMAT_R8G8B8A8_UNORM);
    Transfer init(gpu, motion.Get(), true);
    init.Map<uint32_t>(true,
                       [](uint32_t* row, UINT y, UINT w)
                       {
                           for (UINT x = 0; x < w; ++x)
                               row[x] = Pattern<uint32_t>(x, y);
                       });
    init.Copy(gpu, motion.Get(), true);
    gpu.Submit();
    for (Rect d : { Rect { 0, 0, 1707, 960 }, Rect { 0, 0, 1920, 1080 } })
    {
        Adapter adapter(Retire);
        auto depth = gpu.Texture(d.width + (d.width & 1), d.height, DXGI_FORMAT_R32_TYPELESS);
        Table t;
        SetInputs(t, back.Get(), depth.Get(), d, motion.Get(), { 0, 0, 2560, 1440 }, 1, 1, 3);
        gpu.list->BeginQuery(stats.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, 0);
        for (UINT frame = 0; frame < n; ++frame)
        {
            gpu.list->EndQuery(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * frame);
            for (UINT i = 1; i <= 3; ++i)
            {
                t.Set("DLSSG.MultiFrameIndex", i);
                adapter.Run(
                    gpu.list.Get(), &t,
                    [&t](NVSDK_NGX_Parameter* view)
                    {
                        CHECK(view != &t);
                        return NVSDK_NGX_Result_Success;
                    },
                    [](const Plan&, DXGI_FORMAT, const char* reason) { CHECK(!reason); });
            }
            gpu.list->EndQuery(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * frame + 1);
        }
        gpu.list->EndQuery(stats.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, 0);
        gpu.list->ResolveQueryData(stats.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, 0, 1, results.Get(),
                                   n * 2 * sizeof(UINT64));
        gpu.list->ResolveQueryData(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, n * 2, results.Get(), 0);
        gpu.Submit();
        UINT64* values = nullptr;
        DX(results->Map(0, nullptr, reinterpret_cast<void**>(&values)));
        D3D12_QUERY_DATA_PIPELINE_STATISTICS counters {};
        std::memcpy(&counters, values + n * 2, sizeof(counters));
        const UINT64 threads = UINT64((d.width + 7) / 8) * ((d.height + 7) / 8) * 64;
        CHECK(counters.CSInvocations == n * threads);
        printf("GPU_DISPATCH batches=%u calls=%u threads=%llu passes=%llu\n", n, n * 3, counters.CSInvocations,
               counters.CSInvocations / threads);
        std::vector<double> ms;
        for (UINT i = warmup; i < n; ++i)
        {
            CHECK(values[2 * i + 1] >= values[2 * i]);
            ms.push_back(double(values[2 * i + 1] - values[2 * i]) * 1000.0 / double(frequency));
        }
        D3D12_RANGE unused {};
        results->Unmap(0, &unused);
        std::sort(ms.begin(), ms.end());
        printf("GPU_TIMESTAMPS 2560x1440->%ux%u RG16F n=%u median_ms=%.5f p95_ms=%.5f min_ms=%.5f max_ms=%.5f\n",
               d.width, d.height, rounds, ms[rounds / 2], ms[(rounds * 95 + 99) / 100 - 1], ms.front(), ms.back());
    }
    retired.clear();
}
// Drive the real OptiScaler NGX exports. Only synthetic textures enter this process.
struct Host
{
    HMODULE module {};
    using Init = NVSDK_NGX_Result (*)(unsigned long long, const wchar_t*, ID3D12Device*, NVSDK_NGX_Version);
    Init init {};
    decltype(&NVSDK_NGX_D3D12_AllocateParameters) allocate {};
    decltype(&NVSDK_NGX_D3D12_DestroyParameters) destroy {};
    decltype(&NVSDK_NGX_D3D12_CreateFeature) create {};
    decltype(&NVSDK_NGX_D3D12_EvaluateFeature) evaluate {};
    decltype(&NVSDK_NGX_D3D12_ReleaseFeature) release {};
    decltype(&NVSDK_NGX_D3D12_Shutdown1) shutdown {};

    template <typename F> void Bind(F& fn, const char* name)
    {
        FARPROC address = GetProcAddress(module, name);
        CHECK(address);
        std::memcpy(&fn, &address, sizeof(fn));
    }

    Host()
    {
        wchar_t dir[1024] {};
        DWORD length = GetCurrentDirectoryW(DWORD(std::size(dir)), dir);
        CHECK(length && length < std::size(dir));
        const std::wstring path = std::wstring(dir) + L"\\OptiScaler.dll";
        module = LoadLibraryW(path.c_str());
        if (!module)
            printf("LoadLibrary failed %lu\n", GetLastError());
        CHECK(module);
        Bind(init, "NVSDK_NGX_D3D12_Init");
        Bind(allocate, "NVSDK_NGX_D3D12_AllocateParameters");
        Bind(destroy, "NVSDK_NGX_D3D12_DestroyParameters");
        Bind(create, "NVSDK_NGX_D3D12_CreateFeature");
        Bind(evaluate, "NVSDK_NGX_D3D12_EvaluateFeature");
        Bind(release, "NVSDK_NGX_D3D12_ReleaseFeature");
        Bind(shutdown, "NVSDK_NGX_D3D12_Shutdown1");
    }
};

struct Scene
{
    GPU& gpu;
    const UINT w, h;
    const Rect d, m;
    ComPtr<ID3D12Resource> back, depth, motion, out;
    Transfer color, z, velocity, result;
    Table params;
    const UINT* realCurrent = nullptr;
    const UINT* realPrevious = nullptr;
    float expectedDx = 12.0f;

    Scene(GPU& g, UINT width, UINT height, Rect dep, UINT padding, Rect mv, DXGI_FORMAT fmt, bool normalized = false)
        : gpu(g), w(width), h(height), d(dep), m(mv),
          back(g.Texture(w, h, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_STATE_COPY_DEST,
                         D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)),
          depth(g.Texture(dep.width + padding, dep.height, DXGI_FORMAT_R32_TYPELESS)),
          motion(g.Texture(mv.width, mv.height, fmt)),
          out(g.Texture(w, h, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                        D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)),
          color(g, back.Get(), true), z(g, depth.Get(), true), velocity(g, motion.Get(), true),
          result(g, out.Get(), false)
    {
        SetInputs(params, back.Get(), depth.Get(), d, motion.Get(), m, normalized ? float(m.width) : 1.0f,
                  normalized ? float(m.height) : 1.0f);
        params.Set("DLSSG.OutputInterpolated", out.Get());
        params.Set("DLSSG.DepthInverted", 1);
        params.Set("DLSSG.CameraAspectRatio", float(w) / h);
        params.Set("DLSSG.CameraNear", 0.1f);
        params.Set("DLSSG.CameraFar", 2000.0f);
        params.Set("DLSSG.CameraFOV", 1.04719755f);
        params.Set("DLSSG.JitterOffsetX", 0.0f);
        params.Set("DLSSG.JitterOffsetY", 0.0f);
        params.Set("Width", w);
        params.Set("Height", h);
        params.Set("DLSSG.BackbufferFormat", UINT(DXGI_FORMAT_R8G8B8A8_UNORM));
        params.Set("DLSSG.DepthFormat", UINT(DXGI_FORMAT_R32_TYPELESS));
        params.Set("DLSSG.MVecsFormat", UINT(fmt));
        params.Set("DLSSG.RenderWidth", d.width);
        params.Set("DLSSG.RenderHeight", d.height);
        z.Map<float>(true, [](float* row, UINT, UINT widthPixels) { std::fill_n(row, widthPixels, 0.6f); });
        z.Copy(g, depth.Get(), true);
        // A plane moves 12 screen pixels to the right. Negative vectors point back in time.
        if (fmt == DXGI_FORMAT_R32G32_FLOAT)
        {
            const float dx = normalized ? -expectedDx / float(w) : -expectedDx * float(m.width) / float(w);
            velocity.Map<float>(true,
                                [&](float* row, UINT, UINT rowWidth)
                                {
                                    for (UINT x = 0; x < rowWidth; ++x)
                                    {
                                        row[2 * x] = dx;
                                        row[2 * x + 1] = 0;
                                    }
                                });
        }
        else
        {
            CHECK(!normalized && m.width == w);
            velocity.Map<uint32_t>(true, [](uint32_t* row, UINT, UINT rowWidth)
                                   { std::fill_n(row, rowWidth, 0x0000ca00u); }); // half2(-12, 0)
        }
        velocity.Copy(g, motion.Get(), true);
        g.Submit();
    }

    static UINT Pixel(UINT x, UINT y, UINT frame)
    {
        const UINT sx = x + 16384u - 12u * frame;
        const UINT r = ((sx / 48u) & 1u) ? 222u : 34u;
        const UINT g = (sx / 2u + y / 3u) & 255u;
        const UINT b = ((y / 48u) & 1u) ? 190u : 58u;
        return 0xff000000u | (b << 16) | (g << 8) | r;
    }

    void Draw(UINT frame)
    {
        color.Map<UINT>(true,
                        [&](UINT* row, UINT y, UINT width)
                        {
                            for (UINT x = 0; x < width; ++x)
                                row[x] = Pixel(x, y, frame);
                        });
        if (frame)
            gpu.Transition(back.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        color.Copy(gpu, back.Get(), true);
        gpu.Transition(back.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        params.Set("DLSSG.Reset", int(frame == 0));
    }

    void CheckResult(UINT frame, UINT index, UINT count, bool success)
    {
        uint64_t current = 0, previous = 0, nonBlack = 0;
        uint64_t edge[13] {};
        result.Map<UINT>(
            false,
            [&](UINT* row, UINT y, UINT width)
            {
                for (UINT x = 0; x < width; ++x)
                {
                    const UINT rgb = row[x] & 0xffffff;
                    current += rgb != ((realCurrent ? realCurrent[y * w + x] : Pixel(x, y, frame)) & 0xffffff);
                    previous += rgb != ((realPrevious ? realPrevious[y * w + x] : Pixel(x, y, frame ? frame - 1 : 0)) &
                                        0xffffff);
                    nonBlack += rgb != 0;
                    if (x > 100 && x < width - 100 && !(y & 15))
                    {
                        for (UINT shift = 0; shift <= 12; ++shift)
                            edge[shift] += ((rgb & 255) > 128) != ((Pixel(x + shift, y, frame) & 255) > 128);
                    }
                }
            });
        UINT best = 0;
        for (UINT k = 1; k <= 12; ++k)
            if (edge[k] < edge[best])
                best = k;
        printf("out frame=%u index=%u/%u differentCurrent=%llu differentPrevious=%llu nonzero=%llu bestOffset=%u "
               "expected=%.2f\n",
               frame, index, count, current, previous, nonBlack, best, double(12 * (count + 1 - index)) / (count + 1));
        if (!success)
            CHECK(current == 0);
        else if (frame)
        {
            CHECK(std::abs(double(best) - double(12 * (count + 1 - index)) / (count + 1)) <= 1.0);
            CHECK(current > w * h / 20 && previous > w * h / 20 && nonBlack > w * h / 2);
        }
    }
};
struct RealDLSS
{
    Host& host;
    Scene& s;
    ComPtr<ID3D12Resource> low;
    Transfer upload;
    Transfer readColor;
    NVSDK_NGX_Parameter* params {};
    NVSDK_NGX_Handle* feature = nullptr;
    std::vector<UINT> previous, current;

    RealDLSS(Host& h, Scene& scene)
        : host(h), s(scene), low(s.gpu.Texture(s.d.width, s.d.height, DXGI_FORMAT_R8G8B8A8_UNORM)),
          upload(s.gpu, low.Get(), true), readColor(s.gpu, s.back.Get(), false)
    {
        CHECK(NVSDK_NGX_SUCCEED(host.allocate(&params)) && params);
        params->Set("Width", s.d.width);
        params->Set("Height", s.d.height);
        params->Set("OutWidth", s.w);
        params->Set("OutHeight", s.h);
        params->Set("CreationNodeMask", 1u);
        params->Set("VisibilityNodeMask", 1u);
        params->Set("PerfQualityValue", int(NVSDK_NGX_PerfQuality_Value_MaxQuality));
        params->Set("DLSS.Feature.Create.Flags",
                    int(NVSDK_NGX_DLSS_Feature_Flags_DepthInverted | NVSDK_NGX_DLSS_Feature_Flags_AutoExposure));
        const auto created = host.create(s.gpu.list.Get(), NVSDK_NGX_Feature_SuperSampling, params, &feature);
        printf("DLSS create=%x handle=%u input=%ux%u output=%ux%u\n", UINT(created), feature ? feature->Id : 0,
               s.d.width, s.d.height, s.w, s.h);
        CHECK(NVSDK_NGX_SUCCEED(created) && feature);
        s.gpu.Submit();
    }

    void Draw(UINT frame)
    {
        auto& gpu = s.gpu;
        const auto input = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        const auto copy = D3D12_RESOURCE_STATE_COPY_DEST;
        const auto write = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        upload.Map<UINT>(true,
                         [&](UINT* row, UINT y, UINT width)
                         {
                             for (UINT x = 0; x < width; ++x)
                                 row[x] = Scene::Pixel(((2 * x + 1) * s.w) / (2 * width),
                                                       ((2 * y + 1) * s.h) / (2 * s.d.height), frame);
                         });
        upload.Copy(gpu, low.Get(), true);
        gpu.Transition(low.Get(), copy, input);
        gpu.Transition(s.depth.Get(), copy, input);
        gpu.Transition(s.motion.Get(), copy, input);
        gpu.Transition(s.back.Get(), frame ? input : copy, write);
        params->Set("Color", low.Get());
        params->Set("Depth", s.depth.Get());
        params->Set("MotionVectors", s.motion.Get());
        params->Set("Output", s.back.Get());
        params->Set("MV.Scale.X", 1.0f);
        params->Set("MV.Scale.Y", 1.0f);
        params->Set("Jitter.Offset.X", 0.0f);
        params->Set("Jitter.Offset.Y", 0.0f);
        params->Set("DLSS.Render.Subrect.Dimensions.Width", s.d.width);
        params->Set("DLSS.Render.Subrect.Dimensions.Height", s.d.height);
        params->Set("Reset", int(frame == 0));
        params->Set("FrameTimeDeltaInMsec", 16.67f);
        params->Set("DLSS.Pre.Exposure", 1.0f);
        params->Set("DLSS.Exposure.Scale", 1.0f);
        const auto evaluated = host.evaluate(gpu.list.Get(), feature, params, nullptr);
        if (!frame || NVSDK_NGX_FAILED(evaluated))
            printf("DLSS eval=%x\n", UINT(evaluated));
        CHECK(NVSDK_NGX_SUCCEED(evaluated));
        gpu.Transition(low.Get(), input, copy);
        gpu.Transition(s.depth.Get(), input, copy);
        gpu.Transition(s.motion.Get(), input, copy);
        gpu.Transition(s.back.Get(), write, input);
        s.params.Set("DLSSG.Reset", int(frame == 0));
        if (frame <= 8)
        {
            readColor.Copy(gpu, s.back.Get(), false, input);
            gpu.Submit();
            previous.swap(current);
            current.resize(size_t(s.w) * s.h);
            readColor.Map<UINT>(false, [&](UINT* row, UINT y, UINT width)
                                { std::memcpy(current.data() + size_t(y) * width, row, width * sizeof(UINT)); });
            if (frame)
            {
                CHECK(previous != current);
                s.realPrevious = previous.data();
            }
            s.realCurrent = current.data();
        }
        else
        {
            s.realPrevious = s.realCurrent = nullptr;
        }
    }

    void Release()
    {
        CHECK(NVSDK_NGX_SUCCEED(host.release(feature)));
        CHECK(NVSDK_NGX_SUCCEED(host.destroy(params)));
    }
};
void SwitchTests(Host& host, GPU& gpu)
{
    const Rect mv { 0, 0, 2560, 1440 }, q { 0, 0, 1707, 960 }, u { 0, 0, 1920, 1080 };
    Scene a(gpu, 2560, 1440, q, 1, mv, DXGI_FORMAT_R16G16_FLOAT);
    Scene b(gpu, 2560, 1440, u, 0, mv, DXGI_FORMAT_R16G16_FLOAT);
    Scene c(gpu, 2560, 1440, q, 1, q, DXGI_FORMAT_R32G32_FLOAT);
    auto hudless = gpu.Texture(2560, 1440, DXGI_FORMAT_R8G8B8A8_UNORM);
    auto real = gpu.Texture(2560, 1440, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                            D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
    Transfer realRead(gpu, real.Get(), false);
    for (UINT epoch = 0; epoch < 2; ++epoch)
    {
        NVSDK_NGX_Handle* feature {};
        CHECK(NVSDK_NGX_SUCCEED(host.create(gpu.list.Get(), NVSDK_NGX_Feature_FrameGeneration, &a.params, &feature)));
        CHECK(feature);
        gpu.Submit();
        UINT calls = 0, paused = 0;
        for (UINT part = 0; part < 5; ++part)
        {
            Scene& s = (part == 1 ? b : part == 3 ? c : a);
            const UINT count = (part % 3) + 1;
            for (UINT frame = 0; frame < 6; ++frame)
            {
                const bool pause = frame == 2;
                // Only the first Draw for each scene starts in COPY_DEST.
                if (!frame && (epoch || part == 2 || part == 4))
                    gpu.Transition(s.back.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                   D3D12_RESOURCE_STATE_COPY_DEST);
                s.Draw(frame);
                const auto srv = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
                const auto src = D3D12_RESOURCE_STATE_COPY_SOURCE;
                const auto uav = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
                gpu.Transition(s.back.Get(), srv, src);
                gpu.list->CopyResource(hudless.Get(), s.back.Get());
                gpu.Transition(s.back.Get(), src, srv);
                s.params.Set("DLSSG.HUDLess", hudless.Get());
                s.params.Set("DLSSG.OutputReal", real.Get());
                s.params.Set("DLSSG.EnableInterp", int(!pause));
                s.params.Set("DLSSG.MultiFrameCount", count);
                for (UINT i = 1; i <= (pause ? 1u : count); ++i)
                {
                    s.params.Set("DLSSG.MultiFrameIndex", i);
                    CHECK(NVSDK_NGX_SUCCEED(host.evaluate(gpu.list.Get(), feature, &s.params, nullptr)));
                    CHECK(Resource(&s.params, "DLSSG.MVecs") == s.motion.Get());
                    ++calls;
                    paused += pause;
                    if (pause || frame == 5)
                    {
                        s.result.Copy(gpu, s.out.Get(), false, uav);
                        realRead.Copy(gpu, real.Get(), false, uav);
                    }
                    gpu.Submit();
                    if (pause || frame == 5)
                    {
                        s.CheckResult(frame, i, count, !pause);
                        uint64_t bad = 0;
                        realRead.Map<UINT>(false,
                                           [&](UINT* row, UINT y, UINT w)
                                           {
                                               for (UINT x = 0; x < w; ++x)
                                                   bad += row[x] != Scene::Pixel(x, y, frame);
                                           });
                        CHECK(!bad);
                    }
                }
            }
        }
        CHECK(NVSDK_NGX_SUCCEED(host.release(feature)));
        printf("lifecycle epoch=%u calls=%u pauses=%u realCopyErrors=0\n", epoch, calls, paused);
    }
    DX(gpu.device->GetDeviceRemovedReason());
    CHECK(NVSDK_NGX_SUCCEED(host.shutdown(gpu.device.Get())));
    printf("HOST_TEST_OK mode=switch\n");
}
void HostTests(const std::string& mode, unsigned frames)
{
    Host host;
    GPU gpu;
    wchar_t dir[1024] {};
    CHECK(GetCurrentDirectoryW(DWORD(std::size(dir)), dir));
    const auto initialized = host.init(0x1337, dir, gpu.device.Get(), NVSDK_NGX_Version_API);
    printf("OptiScaler init=%x\n", unsigned(initialized));
    CHECK(NVSDK_NGX_SUCCEED(initialized));
    if (mode == "switch")
        return SwitchTests(host, gpu);
    const bool matched = mode == "matched";
    const bool baseline = mode == "off" || mode == "off-dlss";
    const bool high = mode == "ultra" || mode == "off-ultra";
    const bool expect = !(baseline || mode == "off-ultra");
    const bool norm = mode == "normalized";
    const UINT width = matched ? 2276u : 2560u, height = matched ? 1280u : 1440u;
    const Rect dep = matched ? Rect { 0, 0, 1512, 840 } : high ? Rect { 0, 0, 1920, 1080 } : Rect { 0, 0, 1707, 960 };
    const Rect mv = matched ? dep : Rect { 0, 0, width, height };
    const auto fmt = (norm || matched) ? DXGI_FORMAT_R32G32_FLOAT : DXGI_FORMAT_R16G16_TYPELESS;
    Scene scene(gpu, width, height, dep, matched || high ? 0u : 1u, mv, fmt, norm);
    std::unique_ptr<RealDLSS> sr;
    if (mode == "dlss" || mode == "off-dlss")
        sr = std::make_unique<RealDLSS>(host, scene);
    auto& params = scene.params;
    NVSDK_NGX_Handle* feature = nullptr;
    auto res = host.create(gpu.list.Get(), NVSDK_NGX_Feature_FrameGeneration, &params, &feature);
    printf("create=%x handle=%u\n", unsigned(res), feature ? feature->Id : 0);
    CHECK(NVSDK_NGX_SUCCEED(res) && feature);
    gpu.Submit();
    UINT accepted = 0, rejected = 0;
    for (UINT frame = 0; frame < frames; ++frame)
    {
        const UINT count = 1u + (frame / 3u) % 3u;
        if (sr)
            sr->Draw(frame);
        else
            scene.Draw(frame);
        params.Set("DLSSG.MultiFrameCount", count);
        for (UINT i = 1; i <= count; ++i)
        {
            params.Set("DLSSG.MultiFrameIndex", i);
            const auto oldScale = Read<float>(&params, "DLSSG.MvecScaleX");
            const auto code = host.evaluate(gpu.list.Get(), feature, &params, nullptr);
            if (NVSDK_NGX_SUCCEED(code))
                ++accepted;
            else
                ++rejected;
            if (frame < 2 || NVSDK_NGX_FAILED(code))
                printf("evaluate frame=%u index=%u/%u code=%x\n", frame, i, count, unsigned(code));
            CHECK(Resource(&params, "DLSSG.MVecs") == scene.motion.Get());
            CHECK(Read<UINT>(&params, "DLSSG.MVecsSubrectWidth") == mv.width);
            CHECK(Read<float>(&params, "DLSSG.MvecScaleX") == oldScale);
            const bool check = frame <= 8 || (!sr && frame + 1 == frames);
            if (check)
                scene.result.Copy(gpu, scene.out.Get(), false, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            gpu.Submit();
            if (check)
                scene.CheckResult(frame, i, count, expect);
        }
    }
    const auto rel = host.release(feature);
    printf("release=%x\n", unsigned(rel));
    CHECK(NVSDK_NGX_SUCCEED(rel));
    DX(gpu.device->GetDeviceRemovedReason());
    if (sr)
        sr->Release();
    const auto end = host.shutdown(gpu.device.Get());
    printf("shutdown=%x accepted=%u rejected=%u\n", unsigned(end), accepted, rejected);
    CHECK(NVSDK_NGX_SUCCEED(end));
    CHECK(expect ? (accepted > 0 && !rejected) : (rejected > 0 && !accepted));
    printf("HOST_TEST_OK mode=%s\n", mode.c_str());
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        const std::string mode = argc > 1 ? argv[1] : "pixel";
        if (mode == "pixel" || mode == "compute" || mode == "warp")
            PixelTests(mode == "warp", mode == "compute");
        else if (mode == "timing")
            TimestampTests();
        else
            HostTests(mode, argc > 2 ? unsigned(std::stoul(argv[2])) : 9u);
        return 0;
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}

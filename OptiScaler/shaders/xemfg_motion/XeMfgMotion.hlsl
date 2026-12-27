// Match MFG-Unlocker v1.8.2 vk_input_copy.comp: nearest motion sample at each depth pixel centre.
// The NGX motion scale carries the change in pixel units. Do not multiply texture values here.
cbuffer Area : register(b0)
{
    uint2 targetSize;
    uint2 sourceSize;
};
Texture2D<float2> sourceMotion : register(t0);
RWTexture2D<float2> renderMotion : register(u0);

[numthreads(8, 8, 1)]
void CSMain(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= targetSize))
        return;

    uint2 pixel = ((id.xy * 2u + 1u) * sourceSize) / (targetSize * 2u);
    renderMotion[id.xy] = sourceMotion.Load(int3(pixel, 0));
}

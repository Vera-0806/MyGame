cbuffer SkyFrame : register(b0)
{
    float4x4 ClipToWorld;
};

Texture2D tex : register(t0);
SamplerState samplerLinear : register(s0);

struct SkyPixel
{
    float4 position : SV_POSITION;
    float3 ray : TEXCOORD0;
};

SkyPixel VS(uint vertex : SV_VertexID)
{
    const float2 corners[3] = { float2(-1, -1), float2(-1, 3), float2(3, -1) };
    float2 clip = corners[vertex];
    SkyPixel output;
    output.position = float4(clip, 0, 1);
    output.ray = mul(float4(clip, 0.5f, 1.0f), ClipToWorld).xyz;
    return output;
}

float4 PS(SkyPixel input) : SV_Target0
{
    const float pi = 3.14159265f;
    float3 direction = normalize(input.ray);
    float u = atan2(direction.x, direction.z) / (2.0f * pi) + 0.5f;
    float v = acos(clamp(direction.y, -1.0f, 1.0f)) / pi;
    uint width, height;
    tex.GetDimensions(width, height);
    float edge = 0.5f / height;
    return float4(tex.Sample(samplerLinear, float2(u, clamp(v, edge, 1.0f - edge))).rgb, 1.0f);
}

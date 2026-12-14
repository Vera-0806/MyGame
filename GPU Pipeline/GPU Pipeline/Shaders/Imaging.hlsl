cbuffer ImagingTransforms : register(b0)
{
    float4x4 WorldViewProjection;
};

Texture2D tex : register(t0);
SamplerState samplerLinear : register(s0);

struct Vertex
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
};

struct Pixel
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

Pixel ScreenVS(Vertex vertex)
{
    Pixel result;
    result.position = float4(vertex.position, 1.0);
    result.uv = vertex.uv;
    return result;
}

Pixel ModelVS(Vertex vertex)
{
    Pixel result = ScreenVS(vertex);
    result.position = mul(result.position, WorldViewProjection);
    return result;
}

float4 PS(Pixel pixel) : SV_Target0
{
    const float4 colour = tex.Sample(samplerLinear, pixel.uv);
    clip(colour.a - 0.5);
    return float4(colour.rgb, 1.0);
}

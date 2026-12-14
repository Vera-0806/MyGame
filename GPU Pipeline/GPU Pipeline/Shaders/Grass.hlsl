cbuffer GrassFrame : register(b0)
{
    float4x4 ViewProjection;
    float WindTime;
    float3 Padding;
};

Texture2D tex : register(t0);
SamplerState samplerLinear : register(s0);

struct GrassVertex
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
    float phase : TEXCOORD1;
};

struct GrassPixel
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

GrassPixel VS(GrassVertex input)
{
    GrassPixel output;
    float3 position = input.position;
    float height = saturate(1.0f - input.uv.y);
    float sway = sin(WindTime * 2.3f + input.phase) * height * height;
    position.xz += float2(0.21f, 0.07f) * sway;
    output.position = mul(float4(position, 1.0f), ViewProjection);
    output.uv = input.uv;
    return output;
}

float4 PS(GrassPixel input) : SV_Target0
{
    float4 leaf = tex.Sample(samplerLinear, input.uv);
    clip(leaf.a - 0.5f);
    float light = lerp(0.62f, 1.0f, saturate(1.0f - input.uv.y));
    return float4(leaf.rgb * light, 1.0f);
}

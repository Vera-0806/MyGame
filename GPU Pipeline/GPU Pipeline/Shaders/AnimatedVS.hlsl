cbuffer animatedMeshBuffer : register(b0)
{
    float4x4 W;
    float4x4 VP;
    float4x4 bones[256];
};

Texture2D tex : register(t0);
SamplerState samplerLinear : register(s0);

struct RigidVertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
};

struct AnimatedVertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 uv : TEXCOORD;
    uint4 boneIds : BONEIDS;
    float4 boneWeights : BONEWEIGHTS;
};

struct Pixel
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
};

Pixel RigidVS(RigidVertex input)
{
    Pixel result;
    result.position = mul(mul(float4(input.position, 1), W), VP);
    result.normal = mul(input.normal, (float3x3)bones[0]);
    return result;
}

struct SkinnedPixel
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 uv : TEXCOORD;
};

SkinnedPixel VS(AnimatedVertex input)
{
    const float4x4 skin = bones[input.boneIds.x] * input.boneWeights.x
                       + bones[input.boneIds.y] * input.boneWeights.y
                       + bones[input.boneIds.z] * input.boneWeights.z
                       + bones[input.boneIds.w] * input.boneWeights.w;
    SkinnedPixel result;
    result.position = mul(mul(mul(float4(input.position, 1), skin), W), VP);
    result.normal = mul(mul(input.normal, (float3x3)skin), (float3x3)W);
    const float3 tangent = mul(mul(input.tangent.xyz, (float3x3)skin), (float3x3)W);
    result.tangent = float4(tangent * rsqrt(max(dot(tangent, tangent), 1e-12)), input.tangent.w);
    result.uv = input.uv;
    return result;
}

float4 PS(SkinnedPixel input) : SV_Target0
{
    return float4(abs(normalize(input.normal)) * 0.9, 1);
}

float4 TrexSkinPS(SkinnedPixel input) : SV_Target0
{
    const float3 lightDirection = normalize(float3(-0.55f, 0.85f, -0.45f));
    const float3 normal = normalize(input.normal);
    const float diffuse = saturate(dot(normal, lightDirection));
    const float3 skin = tex.Sample(samplerLinear, input.uv).rgb;
    return float4(skin * (0.38f + 0.70f * diffuse), 1.0f);
}

float4 TangentUvPS(SkinnedPixel input) : SV_Target0
{
    const float2 tile = floor(input.uv * 18.0);
    const float checker = frac(0.5 * (tile.x + tile.y)) * 2.0;
    const float3 tangent = input.tangent.xyz * rsqrt(max(dot(input.tangent.xyz, input.tangent.xyz), 1e-12));
    const float3 direction = 0.5 * (tangent * sign(input.tangent.w) + 1.0);
    const float3 colour = (0.18 + 0.82 * direction) * lerp(0.30, 1.0, checker);
    return float4(colour, 1.0);
}

float4 CylinderPS(Pixel input) : SV_Target0
{
    const float light = 0.35 + 0.65 * saturate(dot(normalize(input.normal), normalize(float3(0.4, 0.8, 0.6))));
    return float4(float3(1.0, 0.56, 0.045) * light, 1);
}

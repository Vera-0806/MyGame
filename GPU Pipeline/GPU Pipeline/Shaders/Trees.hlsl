cbuffer TreeFrame : register(b0)
{
    float4x4 ViewProjection;
    float4 Instances[64];
};

Texture2D tex : register(t0);
SamplerState samplerLinear : register(s0);

struct TreeVertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

struct TreePixel
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

TreePixel VS(TreeVertex input, uint instanceId : SV_InstanceID)
{
    const float heightScale = 1.4f;
    const float4 instance = Instances[instanceId];
    float s, c;
    sincos(frac(instanceId * 0.61803399f) * 6.28318531f, s, c);
    const float3x3 rotation = float3x3(c, 0, s, 0, 1, 0, -s, 0, c);
    const float3 position = input.position * float3(1.0f, heightScale, 1.0f);
    const float3 world = mul(rotation, position) * instance.w + instance.xyz;

    TreePixel output;
    output.position = mul(float4(world, 1.0f), ViewProjection);
    output.normal = mul(rotation, input.normal * float3(1.0f, 1.0f / heightScale, 1.0f));
    output.uv = input.uv;
    return output;
}

float4 PS(TreePixel input) : SV_Target0
{
    const float4 albedo = tex.Sample(samplerLinear, input.uv);
    clip(albedo.a - 0.45f);
    const float3 lightDirection = normalize(float3(-0.55f, 0.85f, -0.45f));
    const float light = 0.42f + 0.58f * saturate(dot(normalize(input.normal), lightDirection));
    return float4(albedo.rgb * light, 1.0f);
}

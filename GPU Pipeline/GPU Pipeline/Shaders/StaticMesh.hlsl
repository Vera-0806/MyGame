cbuffer staticMeshBuffer : register(b0)
{
    float4x4 W;
    float4x4 VP;
    float4x4 WorldInverseTranspose;
};

Texture2D tex : register(t0);
Texture2D normalMap : register(t1);
SamplerState samplerLinear : register(s0);

struct VS_INPUT
{
    float4 Pos : POSITION;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
    float3 WorldPosition : TEXCOORD1;
};

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;
    output.Pos = mul(input.Pos, W);
    output.WorldPosition = output.Pos.xyz;
    output.Pos = mul(output.Pos, VP);
    output.Normal = mul(input.Normal, (float3x3) WorldInverseTranspose);
    output.Tangent.xyz = mul(input.Tangent.xyz, (float3x3) W);
    output.Tangent.w = input.Tangent.w;
    output.TexCoords = input.TexCoords;
    return output;
}

float4 PS(PS_INPUT input) : SV_Target0
{
    return float4(abs(normalize(input.Normal)) * 0.9f, 1.0);
}

float4 LitMaterial(float3 normal, float2 uv)
{
    const float3 lightDirection = normalize(float3(-0.55f, 0.85f, -0.45f));
    const float diffuse = saturate(dot(normal, lightDirection));
    const float3 albedo = tex.Sample(samplerLinear, uv).rgb;
    const float3 lighting = float3(0.23f, 0.27f, 0.31f) +
        diffuse * float3(0.92f, 0.85f, 0.71f);
    return float4(albedo * lighting, 1.0f);
}

float4 GroundPS(PS_INPUT input) : SV_Target0
{
    return LitMaterial(normalize(input.Normal), input.WorldPosition.xz * 0.625f);
}

float4 ObstaclePS(PS_INPUT input) : SV_Target0
{
    const float3 normal = normalize(input.Normal);
    const float3 axis = abs(normal);
    float3 tangent = float3(1, 0, 0);
    float3 bitangent = float3(0, 1, 0);
    if (axis.y > 0.5f)
        bitangent = float3(0, 0, 1);
    else if (axis.x > 0.5f)
        tangent = float3(0, 0, 1);
    
    const float2 uv = float2(dot(input.WorldPosition, tangent), dot(input.WorldPosition, bitangent)) * 0.5f;
    const float3 detail = normalMap.Sample(samplerLinear, uv).rgb * 2.0f - 1.0f;
    const float3 mappedNormal = normalize(detail.x * tangent + detail.y * bitangent + detail.z * normal);
    return LitMaterial(mappedNormal, uv);
}

float4 BeaconOffPS(PS_INPUT input) : SV_Target0
{
    const float face = 0.65f + 0.35f * abs(normalize(input.Normal).y);
    return float4(float3(0.24f, 0.06f, 0.01f) * face, 1.0f);
}

float4 BeaconOnPS(PS_INPUT input) : SV_Target0
{
    const float face = 0.72f + 0.28f * abs(normalize(input.Normal).y);
    return float4(float3(1.0f, 0.84f, 0.18f) * face, 1.0f);
}


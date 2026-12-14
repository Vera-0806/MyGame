cbuffer bufferName
{
    float time;
    float2 lights[4];
};
float dist(float2 screenspace_pos, float2 light)
{
    return (length(screenspace_pos - light) / (50.0 * abs(cos(time))));
}
struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 Colour : COLOUR;
};
/*float4 PS(PS_INPUT input) : SV_Target0
{
    float3 accumulated = float3(0, 0, 0);
    for (unsigned int i = 0; i < 4; i++)
    {
        accumulated += 1.0 / dist(input.Pos.xy, lights[i]);
    }
    accumulated *= input.Colour;
    return float4(accumulated, 1.0);
}*/
float4 PS(PS_INPUT input) : SV_Target0
{
    const float3 lightColours[4] =
    {
        float3(1.0, 0.1, 0.1),
        float3(0.1, 1.0, 0.1),
        float3(0.1, 0.4, 1.0),
        float3(1.0, 0.8, 0.1)
    };

    float3 accumulated = float3(0.0, 0.0, 0.0);
    for (unsigned int i = 0; i < 4; i++)
    {
        float intensity = 1.0 / max(dist(input.Pos.xy, lights[i]), 0.1);
        accumulated += lightColours[i] * intensity;
    }

    return float4(input.Colour * 0.15 + accumulated, 1.0);
}
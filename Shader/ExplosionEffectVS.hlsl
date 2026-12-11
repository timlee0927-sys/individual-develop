cbuffer ExplosionBuffer : register(b0)
{
    float4x4 viewProjection;
    float3 center;
    float radius;
    float timeSeconds;
    float opacity;
    float2 padding;
    float4 color;
};
struct VSIn { float3 position : POSITION; float2 texcoord : TEXCOORD0; };
struct VSOut { float4 position : SV_POSITION; float2 texcoord : TEXCOORD0; float3 worldPosition : TEXCOORD1; float3 normal : TEXCOORD2; };
VSOut main(VSIn input)
{
    VSOut output;
    float3 worldPosition = center + input.position * radius;
    output.position = mul(float4(worldPosition, 1.0f), viewProjection);
    output.texcoord = input.texcoord;
    output.worldPosition = worldPosition;
    output.normal = normalize(input.position);
    output.worldPosition = worldPosition;
    output.normal = normalize(input.position);
    return output;
}

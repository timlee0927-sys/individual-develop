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
struct PSIn { float4 position : SV_POSITION; float2 texcoord : TEXCOORD0; float3 worldPosition : TEXCOORD1; float3 normal : TEXCOORD2; };
float hash21(float2 p)
{
    p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y);
}
float noise2(float2 p)
{
    float2 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(hash21(i), hash21(i + float2(1, 0)), f.x), lerp(hash21(i + float2(0, 1)), hash21(i + float2(1, 1)), f.x), f.y);
}
float4 main(PSIn input) : SV_TARGET
{
    float2 uv = input.texcoord;
    float n1 = noise2(float2(uv.x * 18.0 - timeSeconds * 0.65, uv.y * 10.0 + timeSeconds * 0.18));
    float n2 = noise2(float2(uv.x * 37.0 + timeSeconds * 0.42, uv.y * 23.0 - timeSeconds * 0.31));
    float bands = sin((uv.x * 16.0 + uv.y * 5.0) * 6.28318 - timeSeconds * 5.0);
    float energy = smoothstep(0.08, 0.62, saturate(n1 * 0.58 + n2 * 0.28 + bands * 0.14 - 0.28));
    float latitude = abs(uv.y - 0.5) * 2.0;
    float rim = smoothstep(0.35, 0.92, latitude);
    float a = saturate((energy * 0.72 + rim * 0.42) * opacity * color.a);
    float3 rgb = color.rgb * (0.55 + energy * 1.8 + rim * 0.7);
    return float4(rgb * a, a);
}

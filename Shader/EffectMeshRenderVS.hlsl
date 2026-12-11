#include "EffectMeshRender.hlsli"
Texture2D noiseTex : register(t0);
SamplerState samplerLinear : register(s0);

VS_OUT main(VS_IN vin)
{
    //VS_OUT vout;
    
    //float3 worldPosBase = mul(float4(vin.pos, 1.0f), world).xyz;
    //float3 worldNormal = normalize(mul(vin.normal, (float3x3) world));
    
    //float2 noiseUV = vin.uv * float2(2.0f, 4.0f)
    //+ float2(sin(time * 1.6f + vin.uv.y * 8.0f) * 0.08f, -time * 0.7f);

    //float noiseVal = noiseTex.SampleLevel(samplerLinear, noiseUV, 0).r;

    //float heightMask = smoothstep(0.05f, 0.45f, vin.uv.y) * (1.0f - smoothstep(0.75f, 1.0f, vin.uv.y));
    //float displacementAmount = (noiseVal - 0.5f) * displacementStrenth * heightMask;

    //float3 displacedLocalPos = vin.pos + vin.normal * displacementAmount;

    //vout.pos = mul(float4(displacedLocalPos, 1.0f), worldViewProjection);
    //vout.worldPos = mul(float4(displacedLocalPos, 1.0f), world).xyz;
    //vout.worldNormal = worldNormal;
    
    //vout.uv = vin.uv;
    //vout.color = color;
    //return vout;
    VS_OUT vout;

    float3 worldNormal = normalize(mul(vin.normal, (float3x3) world));

    float2 noiseUV = vin.uv * float2(2.0f, 5.0f);

    float height = saturate(vin.uv.y);
    float sway =
        sin(time * 2.0f + vin.uv.y * 12.0f + vin.uv.x * 6.28318f) * 0.08f +
        sin(time * 3.7f + vin.uv.y * 21.0f) * 0.035f;

    noiseUV.x += sway * height;
    noiseUV.y -= time * 0.75f;

    float noiseVal = noiseTex.SampleLevel(samplerLinear, noiseUV, 0).r;

    float bottomMask = smoothstep(0.03f, 0.22f, height);
    float topMask = 1.0f - smoothstep(0.78f, 1.0f, height);
    float heightMask = bottomMask * topMask;

    float displacementAmount = (noiseVal - 0.5f) * displacementStrenth * heightMask;

    float pulse = sin(time * 2.4f) * 0.04f;
    displacementAmount += pulse * heightMask;

    float3 displacedLocalPos = vin.pos + vin.normal * displacementAmount;

    float4 worldPos = mul(float4(displacedLocalPos, 1.0f), world);

    vout.pos = mul(float4(displacedLocalPos, 1.0f), worldViewProjection);
    vout.worldPos = worldPos.xyz;
    vout.worldNormal = worldNormal;
    vout.uv = vin.uv;
    vout.color = color;

    return vout;
}
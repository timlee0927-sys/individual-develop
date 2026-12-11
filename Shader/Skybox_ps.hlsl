#include "Skybox.hlsli"
#include "shading_functions.hlsli"

//Texture2D texture0 : register(t0);
TextureCube texture0 : register(t0);
SamplerState sampler0 : register(s0);

//写真の現像技術を応用した手法で、全体の明るさを自然に保ちつつ、明暗のコントラストを圧縮します
float3 ReinhardToneMapping(float3 color, float exposure)
{
    color *= exposure;
    return color / (color + float3(1.0f, 1.0f, 1.0f));
}

//映画やゲーム開発で広く使われている、フィルムのような柔らかい階調と色合いを再現する手法です。
float3 ACESToneMapping(float3 color, float exposure)
{
    color *= exposure;
    float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
    return saturate((color * (a * color + b)) / (color * (c * color + d) + e));
}

float4 main(VS_OUT pin) : SV_TARGET
{
    
    float3 E = normalize(pin.world_position.xyz - camera_position.xyz);
    float3 hdrColor = texture0.SampleLevel(sampler0, E, 0).rgb;
    
    float exposure = Exposure;
    float3 mapped;
    if (ToneMappings == 0)
        mapped = ReinhardToneMapping(hdrColor.rgb, exposure);
    else if (ToneMappings == 1)
        mapped = ACESToneMapping(hdrColor.rgb, exposure);
    else if (ToneMappings == 2)
        mapped = 1 - exp(-hdrColor.rgb * Exposure);
    else
        mapped = hdrColor;
    
    mapped = pow(max(mapped, 0.0f), 1.0f / Gamma);
    
    return float4(mapped, 1.0f);
    
}
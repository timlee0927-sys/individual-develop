#include "EffectMeshRender.hlsli"

Texture2D noiseTex : register(t0);
Texture2D<float> depthTex : register(t1);
SamplerState samplerLinear : register(s0);
SamplerState samplerWrapLinear
{
    Filter = MIN_MAG_MIP_LINEAR;
    AddressU = Wrap;
    AddressV = Wrap;
};

#define TWO_PI 6.28318530718f

float4 main(VS_OUT pin) : SV_TARGET
{
    // 1. Fresnel 
    float3 V = normalize(cameraPosition.xyz - pin.worldPos);
    float3 N = normalize(pin.worldNormal);
    float NdotV = saturate(dot(N, V));
    float fresnel = pow(1.0 - NdotV, FresnelPower);

    // 2. UV Distortion & double Noise 
    float angle = pin.uv.x * TWO_PI * 2.0f; 
    float2 distortionOffset = float2(
        sin(time * 2.0f + pin.uv.y * 10.0f + angle),
        cos(time * 1.5f + pin.uv.y * 10.0f + angle)
    ) * DistortionStrength;

    float2 uv1 = pin.uv * NoiseTiling1 + float2(time * ScrollSpeed1.x, time * ScrollSpeed1.y) + distortionOffset;
    float2 ddxUV = ddx(pin.uv * NoiseTiling1);
    float2 ddyUV = ddy(pin.uv * NoiseTiling1);
    float noise1 = noiseTex.SampleGrad(samplerLinear, uv1, ddxUV, ddyUV).r;

    float2 noise2UV = pin.uv * NoiseTiling2 + float2(time * ScrollSpeed2.x, noise1 * ScrollSpeed1.y);
    float2 ddxUV2 = ddx(pin.uv * NoiseTiling2);
    float2 ddyUV2 = ddy(pin.uv * NoiseTiling2);
    float rawNoise = noiseTex.SampleGrad(samplerLinear, noise2UV, ddxUV2, ddyUV2).r;

    float smokeShape = smoothstep(0.25f, HeightFocus, rawNoise);
    float smokeCore = pow(smokeShape, NoiseContrast);
    
    // 3. flicker
    float flickerPulse = 1.0;
    if (Flickerfrequency > 0.0)
    {
        float wave1 = sin(time * Flickerfrequency) * 0.05 + 0.95;
        float wave2 = sin(time * Flickerfrequency * 0.5) * 0.15 + 0.85;
        flickerPulse = wave1 * wave2;
    }
    float totalIntensity = (smokeShape * 0.5f + smokeCore * 0.8f + fresnel * 0.4f) * flickerPulse;

    // 4. atmosphereDensity
    float baseFog = BasefogDensity;
    float atmosphereDensity = baseFog + totalIntensity * (1.0f - baseFog);
    
    // 5. color change
    float3 fogColor = FogColor;
    float3 coreColor = float3(CoreColor);
    
    float coreMask = pow(saturate(totalIntensity), 2.5f);
    float3 finalRGB = lerp(fogColor, pin.color.rgb, saturate(totalIntensity));
    finalRGB = lerp(finalRGB, coreColor * 4.0f, coreMask); 
    finalRGB *= (atmosphereDensity * HDRIntensity);

    // 6. edge & bottom (Alpha)
    float edgeSoftener = smoothstep(0.0, EdgeSoftener, NdotV);
    float bottomFade = smoothstep(0.0, bottomTransparency, pin.uv.y);
    
    float finalAlpha = atmosphereDensity * pin.color.a * bottomFade * edgeSoftener * saturate(totalIntensity * 1.5f);

    return float4(finalRGB, saturate(finalAlpha));
}
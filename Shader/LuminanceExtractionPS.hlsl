#include "LuminanceExtraction.hlsli"

Texture2D texture0 : register(t0);
SamplerState sampler0 : register(s0);

float4 main(VS_OUT pin) : SV_TARGET
{
    float4 color = texture0.Sample(sampler0, pin.texcoord);

    float luminance = RGB2Luminance(color.rgb);

    float contribution =
        luminance > 0.0001f
        ? max(0.0f, luminance - threshold) / luminance
        : 0.0f;

    color.rgb *= contribution * intensity;

    return color;
    

}
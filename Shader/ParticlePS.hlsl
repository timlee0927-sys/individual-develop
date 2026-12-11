#include "Particle.hlsli"

Texture2D color_map : register(t0);

#define POINT 0
#define LINEAR 1
#define ANISOTROPIC 2
SamplerState sampler_states[3] : register(s0);

float4 main(PS_IN pin) : SV_TARGET0
{
    return color_map.Sample(sampler_states[ANISOTROPIC], pin.texcoord) * pin.color;
    //float4 tex =color_map.Sample(sampler_states[ANISOTROPIC], pin.texcoord);
    //float luminance = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f));
    //float mask = smoothstep(0.02f, 0.35f, luminance);
    //mask *= tex.a;

    //float2 centered = abs(pin.texcoord - 0.5f) * 2.0f;
    //float edge = max(centered.x, centered.y);
    //float edgeMask = 1.0f - smoothstep(0.65f, 1.0f, edge);
    //mask *= edgeMask;


    //float3 flameColor = tex.rgb * pin.color.rgb;


    //float alpha = mask * pin.color.a;
    //if (alpha <= 0.001f)
    //    discard;


    //float3 finalColor = flameColor * alpha;

    //return float4(finalColor, alpha);
}
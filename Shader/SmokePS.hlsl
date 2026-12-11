#include "Particle.hlsli"

Texture2D color_map : register(t0);
SamplerState sampler_states[3] : register(s0);

float4 main(PS_IN pin) : SV_TARGET0
{
    const float2 uv = pin.texcoord;
    const float time = dummy.x;
    float2 flowUV = uv * float2(1.4f, 0.75f) + float2(0.03125f, 0.21875f) * time;
    float broad = color_map.Sample(sampler_states[1], flowUV).r;
    float detail = color_map.Sample(sampler_states[1],
        flowUV * 2.0f + float2(0.37f, -0.0625f * time)).r;

    float edgeX = smoothstep(0.0f, 0.12f, uv.x) * (1.0f - smoothstep(0.88f, 1.0f, uv.x));
    float edgeY = smoothstep(0.0f, 0.18f, uv.y) * (1.0f - smoothstep(0.82f, 1.0f, uv.y));
    float height = 1.0f - uv.y;
    float bend = (broad - 0.5f) * 0.65f * height;
    float halfWidth = lerp(0.8f, 0.38f, height);
    float side = 1.0f - smoothstep(0.35f, 1.0f,
        abs(uv.x * 2.0f - 1.0f + bend) / halfWidth);
    float density = smoothstep(0.30f, 0.70f, broad * 0.7f + detail * 0.3f);
    float alpha = saturate(edgeX * edgeY * side * density * pin.color.a);

    return float4(pin.color.rgb, alpha);
}

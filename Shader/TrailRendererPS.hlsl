#include "TrailRenderer.hlsli"

Texture2D spriteTexture : register(t0);
SamplerState spriteSampler : register(s0);


float4 main(VS_OUT pin) : SV_TARGET
{
    //pin.color = float4(0, 1, 1, 1);
    //return pin.color;
    return spriteTexture.Sample(spriteSampler, pin.texcoord) * pin.color;
}
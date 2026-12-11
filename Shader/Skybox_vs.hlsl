#include "skybox.hlsli"

VS_OUT main(float4 position : POSITION, float4 color : COLOR, float2 texcoord : TEXCOORD)
{
    VS_OUT vout;
    position.z = 1.0f;
    vout.position = position;
    vout.color = color;
    vout.texcoord = texcoord;
    
    // inverse to world
    position = mul(position, inverse_view_projection);
    vout.world_position = position / position.w;
    vout.world_position.w = 1;
    
    return vout;
}
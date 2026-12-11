#include "ShadowmapCaster.hlsli"
#include "skinning.hlsli"
float4 main(
	float4 position : POSITION,
	float3 normal : NORMAL,
	float3 tangent : TANGENT,
	float2 texcoord : TEXCOORD,
	//float4 color : COLOR,
	float4 boneWeights : BONE_WEIGHTS,
	uint4 boneIndices : BONE_INDICES) : SV_POSITION
{
    float3 p = { 0, 0, 0 };
    float totalWeight = 0.0f;
    for (int i = 0; i < 4; i++)
    {
        totalWeight += boneWeights[i];
    }
    // totalWeight ‚ª 0 ‚È‚ç³‹K‰»‚µ‚È‚¢
    if (totalWeight > 0.0001f)
    {
        for (int i = 0; i < 4; i++)
        {
            float w = boneWeights[i] / totalWeight;
            p += (w * mul(position, boneTransforms[boneIndices[i]])).xyz;
        }
    }
    else
    {
        // ƒ{[ƒ“‚È‚µAidentity ‚Æ‚µ‚Äˆµ‚¤
        p = position.xyz;
    }
    return mul(float4(p, 1.0f), viewProjection);
}
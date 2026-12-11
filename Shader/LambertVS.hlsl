#include "Skinning.hlsli"
#include "PCSS.hlsli"
#include "ShadowmapFunctions.hlsli"

VS_OUT main(
	float4 position		: POSITION,
	float3 normal		: NORMAL,
	float3 tangent		: TANGENT,
	float2 texcoord		: TEXCOORD,
	//float4 color : COLOR,
	float4 boneWeights	: BONE_WEIGHTS,
	uint4 boneIndices : BONE_INDICES )
{
   

    VS_OUT vout = (VS_OUT) 0;
    position = SkinningPosition(position, boneWeights, boneIndices);
    
    vout.vertex = mul(position, viewProjection);
    vout.position = position.xyz;
    vout.normal = SkinningVector(normal, boneWeights, boneIndices);
    vout.tangent = SkinningVector(tangent, boneWeights, boneIndices);
    //vout.tangent = normalize(t);
	//	外積をして算出しよう
    vout.binormal = normalize(cross(vout.normal, vout.tangent));

	//vout.color = color * materialColor;
    vout.color = materialColor;
    vout.texcoord = texcoord;
	
    // シャドウマップで使用する情報を算出
	//vout.shadowTexcoord = CalcShadowTexcoord(p, lightViewProjection);
    for (int j = 0; j < ShadowmapCount; ++j)
    {
        vout.shadowTexcoord[j] = CalcShadowTexcoord(position, lightViewProjection[j]);
    }
    
	return vout;
}

#include "Scene.hlsli"
#include "shading_functions.hlsli"

static const int ShadowmapCount = 2;

struct VS_OUT
{
	float4 vertex	: SV_POSITION;
	float3 position : POSITION;
	float3 normal	: NORMAL;
	float3 tangent	: TANGENT;
	float2 texcoord	: TEXCOORD;
    float3 binormal : BINORMAL;
    float4 color : COLOR;
    float3 shadowTexcoord[ShadowmapCount] : TEXCOORD1; //	シャドウマップから情報を取得するためのUV座標＋深度値
};




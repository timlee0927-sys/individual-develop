#include "FilterFunctions.hlsli"

struct VS_OUT
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float2 texcoord : TEXCOORD;
};

//	スプライト描画単位で指定するパラメーター
cbuffer CBColorGrading : register(b0)
{
    float hueShift; // 色相
    float saturation; // 彩度
    float brightness; // 明度
    float dummy;
};
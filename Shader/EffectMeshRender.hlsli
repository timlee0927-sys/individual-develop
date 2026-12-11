cbuffer CbMesh : register(b0)
{
    row_major float4x4 worldViewProjection;
    row_major float4x4 world;
    float4 color;
    float4 cameraPosition;
  
};

cbuffer CbEffectParms : register(b1)
{
    float3 FogColor;
    float BasefogDensity;

    float3 CoreColor;
    float FresnelPower;

    float2 ScrollSpeed1;
    float2 ScrollSpeed2;

    int NoiseTiling1;
    int NoiseTiling2;
    float DistortionStrength;
    float Flickerfrequency;

    float HDRIntensity;
    float bottomTransparency;
    float EdgeSoftener;
    float displacementStrenth;
    
    float time;
    float NoiseContrast;
    float HeightFocus;
    float padding;
};

struct VS_IN
{
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
};

struct VS_OUT
{
    float4 pos : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 worldNormal : NORMAL;
    float2 uv : TEXCOORD1;
    float4 color : COLOR;
};
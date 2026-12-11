#include "Light.hlsli"

cbuffer CbScene : register(b0)
{
	float4				cameraPosition;
	row_major float4x4	viewProjection;
    row_major float4x4  view_transform;
    row_major float4x4  projection_transform;
    
    float4 ambientLightColor;
    DirectionalLightData directionalLightData;
    
    PointLightData pointLightData[PointLightMax];
    SpotLightData spotLightData[SpotLightMax];
    int pointLightCount;
    int spotLightCount;
    
    float2 dummy2;
};

struct PBR_data_override
{
    int         usePBR;
    float       metalness;
    float       roughness;
    float       occlusionStrength;
	float		normalStrength ;
    float       albedoStrength;
    float       emissiveStrength;
    float       bumpStrength;
    float heightscale;
    int usePom;
    
    float macroScale; 
    float macroStrength; 
    float4 macroColorDry; 
    float4 macroColorWet;
    
    float dissolveThreshold;
    float3 dissolveColor;
    
    float damageAmount;
    float crackScale;
    float crackWidth;
    float damageCoverage;
    float3 damageGlowColor;
    float crackEdgeDarken;
};

cbuffer CbMesh : register(b2)
{
    float4 materialColor;
    float3 emissiveColor;
    //float metalness;
    //float roughness;
    //float occlusionStrength;
    float alphaCutoff;
    int alphaMode;
    int baseIndex;
    int normalIndex;
    int emissiveIndex;
    int occlusionIndex;
    int metalnessRoughnessIndex;
    int bumpIndex;
    float dummyMesh;
    PBR_data_override pbr_data_override;
};

cbuffer FOG_CONSTANT_BUFFER : register(b3)
{
    float4 fogColor;
    float fogDensity;
    float fogHeight;
    float gama;
    float dummyfog;
};

#include "Lambert.hlsli"
//	シャドウマップの枚数
//Percentage-Closer Soft Shadows 

Texture2D shadowMap[ShadowmapCount] : register(t15);
SamplerState shadowMapSamplerState : register(s1);

cbuffer CbShadowmap : register(b1)
{
    row_major float4x4 lightViewProjection[ShadowmapCount]; //	ライトビュープロジェクション行列
    float4 shadowBias; //	深度比較用のオフセット値
    float3 shadowColor; //	影の色 dw
    float lightSizeUV;
    float MinRadius;
    float MaxRadius;
    int BLOCKER_COUNT;
    int PCF_COUNT;
    float ContactRadius;
    float ContactStrength;
    int ShadowMode;
    float csmOverlap;
    float3 csmCameraForward;
    float csmSplit0;
    //float dummy;
};

static const uint BLOCKER_SAMPLE_COUNT = BLOCKER_COUNT;
static const uint PCF_SAMPLE_COUNT = PCF_COUNT;
static const float2 poisson64[64] =
{
    float2(-0.613392f, 0.617481f),
    float2(0.170019f, -0.040254f),
    float2(-0.299417f, 0.791925f),
    float2(0.645680f, 0.493210f),
    float2(-0.651784f, 0.717887f),
    float2(0.421003f, 0.027070f),
    float2(-0.817194f, -0.271096f),
    float2(-0.705374f, -0.668203f),

    float2(0.977050f, -0.108615f),
    float2(0.063326f, 0.142369f),
    float2(0.203528f, 0.214331f),
    float2(-0.667531f, 0.326090f),
    float2(-0.098422f, -0.295755f),
    float2(-0.885922f, 0.215369f),
    float2(0.566637f, 0.605213f),
    float2(0.039766f, -0.396100f),

    float2(0.751946f, 0.453352f),
    float2(0.078707f, -0.715323f),
    float2(-0.075838f, -0.529344f),
    float2(0.724479f, -0.580798f),
    float2(0.222999f, -0.215125f),
    float2(-0.467574f, -0.405438f),
    float2(-0.248268f, -0.814753f),
    float2(0.354411f, -0.887570f),

    float2(0.175817f, 0.382366f),
    float2(0.487472f, -0.063082f),
    float2(-0.084078f, 0.898312f),
    float2(0.488876f, -0.783441f),
    float2(0.470016f, 0.217933f),
    float2(-0.696890f, -0.549791f),
    float2(-0.149693f, 0.605762f),
    float2(0.034211f, 0.979980f),

    float2(0.503098f, -0.308878f),
    float2(-0.016205f, -0.872921f),
    float2(0.385784f, -0.393902f),
    float2(-0.146886f, -0.859249f),
    float2(0.643361f, 0.164098f),
    float2(0.634388f, -0.049471f),
    float2(-0.688894f, 0.007843f),
    float2(0.464034f, -0.188818f),

    float2(-0.440840f, 0.137486f),
    float2(0.364483f, 0.511704f),
    float2(0.034028f, 0.325968f),
    float2(0.099094f, -0.308023f),
    float2(0.693960f, -0.366253f),
    float2(0.678884f, -0.204688f),
    float2(0.001801f, 0.780328f),
    float2(0.145177f, -0.898984f),

    float2(0.062655f, -0.611866f),
    float2(0.315226f, -0.604297f),
    float2(-0.780145f, 0.486251f),
    float2(-0.371868f, 0.882138f),
    float2(0.200476f, 0.494430f),
    float2(-0.494552f, -0.711051f),
    float2(0.612476f, 0.705252f),
    float2(-0.578845f, -0.768792f),

    float2(-0.772454f, -0.090976f),
    float2(0.504440f, 0.372295f),
    float2(0.155736f, 0.065157f),
    float2(0.391522f, 0.849605f),
    float2(-0.620106f, -0.328104f),
    float2(0.789239f, -0.419965f),
    float2(-0.545396f, 0.538133f),
    float2(-0.178564f, -0.596057f),
};

float shadow_compare(float receiverDepth, float sampleDepth, int mapIndex)
{
    return step(receiverDepth, sampleDepth + shadowBias[mapIndex]);
}

float find_average_blocker_depth(float3 texcoord, int mapIndex, float2 tex_size, float searchRadius)
{
    
    float blockerSum = 0.0f;
    float blockerCount = 0.0f;

    [unroll]
    for (uint i = 0; i < BLOCKER_SAMPLE_COUNT; ++i)
    {
        float2 uv = texcoord.xy + poisson64[i] * searchRadius / tex_size;
        float depth = shadowMap[mapIndex].Sample(shadowMapSamplerState, uv).r;
        float bias = shadowBias[mapIndex];
        
        if (depth + bias < texcoord.z)
        {
            blockerSum += depth;
            blockerCount += 1.0f;
        }
    }

    if (blockerCount < 1.0f)
    {
        return -1.0f;
    }

    return blockerSum / blockerCount;
}

float shadowmap_fetch_contact(float3 texcoord, int mapIndex, float radius)
{
    float2 tex_size;
    shadowMap[mapIndex].GetDimensions(tex_size.x, tex_size.y);

    static const uint CONTACT_SAMPLE_COUNT = 8;

    float shadow = 0.0f;

    [unroll]
    for (uint i = 0; i < CONTACT_SAMPLE_COUNT; ++i)
    {
        float2 uv = texcoord.xy + poisson64[i] * radius / tex_size;
        float depth = shadowMap[mapIndex].Sample(shadowMapSamplerState, uv).r;

        shadow += step(texcoord.z, depth + shadowBias[mapIndex]);
    }

    return saturate(shadow / CONTACT_SAMPLE_COUNT);
}

float shadowmap_fetch_pcss_factor(float3 texcoord, int mapIndex)
{
    float2 tex_size;
    shadowMap[mapIndex].GetDimensions(tex_size.x, tex_size.y);

    

    // 1. blocker search
    float LightSizeUV = lightSizeUV;
    float searchRadius = LightSizeUV;

    float avgBlockerDepth = find_average_blocker_depth(texcoord,mapIndex,tex_size,searchRadius);

    if (avgBlockerDepth < 0.0f)
    {
        return 1.0f;
    }

    // 2. penumbra size
    float receiverDepth = texcoord.z;

    float penumbraRatio = (receiverDepth - avgBlockerDepth) / avgBlockerDepth;
    penumbraRatio = saturate(penumbraRatio);

    float minRadius = MinRadius;
    float maxRadius = MaxRadius;

    float filterRadius = lerp(minRadius, maxRadius, penumbraRatio);

    // 3. PCF with dynamic radius
    float attenuation = 0.0f;

    [unroll]
    for (uint i = 0; i < PCF_SAMPLE_COUNT; ++i)
    {
        float2 uv = texcoord.xy + poisson64[i] * filterRadius / tex_size;
        float depth = shadowMap[mapIndex].Sample(shadowMapSamplerState, uv).r;

        attenuation += step(texcoord.z, depth + shadowBias[mapIndex]);
    }

    return attenuation /= PCF_COUNT;

}
float3 shadowmap_fetch_pcss_with_contact(float3 texcoord, int mapIndex)
{
    float pcss = shadowmap_fetch_pcss_factor(texcoord, mapIndex);

    float contactRadius = ContactRadius; // 0.25 ~ 1.5 
    float contact = shadowmap_fetch_contact(texcoord, mapIndex, contactRadius);
    
    float contactStrength = ContactStrength;
    float shadowFactor = lerp(pcss, min(pcss, contact), contactStrength);

    return lerp(shadowColor,float3(1.0f, 1.0f, 1.0f),shadowFactor);
}

///////////////////////////////////////////////////////////
float3 shadowmap_fetch_pcf(float3 texcoord, int mapIndex, float radius = 3.0f)
{
    float2 tex_size;
    shadowMap[mapIndex].GetDimensions(tex_size.x, tex_size.y);

    float attenuation = 0.0f;

    [unroll]
    for (uint i = 0; i < 16; i++)
    {
        float2 uv =texcoord.xy +poisson64[i] * radius / tex_size;
        float depth =shadowMap[mapIndex].Sample(shadowMapSamplerState,uv).r;
        attenuation += step(texcoord.z, depth + shadowBias[mapIndex]);
    }

    attenuation /= 16.0f;

    return lerp(shadowColor,float3(1, 1, 1),attenuation);
}


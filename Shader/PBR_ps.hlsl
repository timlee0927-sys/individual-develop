#include "PCSS.hlsli"
#include "physical_based_rendering_functions.hlsli"
#include "Phase2Damage.hlsli"

#define BASECOLOR           0
#define NORMAL              1
#define EMISSIVE            2
#define OCCLUSION           3
#define METALLIC_ROUGHNESS  4
#define BUMP                5
Texture2D<float4> material_textures[6] : register(t0);

SamplerState LinearSampler : register(s0);

TextureCube diffuseIrradianceMap : register(t20);
TextureCube specularPrefilterMap : register(t21);
Texture2D brdfLutMap : register(t22);

Texture2D noiseMap : register(t23);


float3 GetNormalFromMap1(VS_OUT pin, float2 texcoord, float3 N, float3 T, float3 B)
{
    

    float3x3 TBN = { T, B, N };

//==================================================
// Normal Map
//==================================================

    float3 tangentNormal = float3(0.0f, 0.0f, 1.0f);

    if (normalIndex >= 0)
    {
        tangentNormal = material_textures[NORMAL].Sample(LinearSampler, texcoord).xyz * 2.0f - 1.0f;
        tangentNormal.xy *= pbr_data_override.normalStrength;
        tangentNormal = normalize(tangentNormal);
    }

//==================================================
// Bump Map
//==================================================

    if (bumpIndex >= 0)
    {
        float bumpStrength = pbr_data_override.bumpStrength;

        uint width;
        uint height;
        material_textures[BUMP].GetDimensions(width, height);

        float2 texelSize = 1.0f / float2(width, height);

        float h = material_textures[BUMP].Sample(LinearSampler, texcoord).r;

        float hX = material_textures[BUMP].Sample(LinearSampler, texcoord + float2(texelSize.x, 0.0f)).r;
        float hY = material_textures[BUMP].Sample(LinearSampler, texcoord + float2(0.0f, texelSize.y)).r;

    // Height gradient
        float dHdx = hX - h;
        float dHdy = hY - h;

    // Bump perturbation
        tangentNormal.xy -= float2(dHdx, dHdy) * bumpStrength;
        tangentNormal = normalize(tangentNormal);
    }

    return normalize(mul(tangentNormal, TBN));
}

bool IsShadowCoordValid(float3 tc)
{
    return tc.x >= 0.0f && tc.x <= 1.0f &&
           tc.y >= 0.0f && tc.y <= 1.0f &&
           tc.z >= 0.0f && tc.z <= 1.0f;
}

float3 SampleShadowCascade(float3 tc, int mapIndex)
{
    if (ShadowMode == 0)
    {
        return shadowmap_fetch_pcf(tc, mapIndex);
    }
    else if (ShadowMode == 1)
    {
        float factor = shadowmap_fetch_pcss_factor(tc, mapIndex);
        return lerp(shadowColor, float3(1.0f, 1.0f, 1.0f), factor);
    }
    else
    {
        return shadowmap_fetch_pcss_with_contact(tc, mapIndex);
    }
}

float3 CalcShadow(VS_OUT pin)
{
    float3 tc0 = pin.shadowTexcoord[0];
    float3 tc1 = pin.shadowTexcoord[1];

    bool valid0 = IsShadowCoordValid(tc0);
    bool valid1 = IsShadowCoordValid(tc1);

    float viewDepth = dot(
        pin.position.xyz - cameraPosition.xyz,
        normalize(csmCameraForward.xyz)
    );

    float split = csmSplit0;
    float overlap = max(csmOverlap, 0.001f);

    float3 lit = float3(1.0f, 1.0f, 1.0f);

    // Cascade 0
    if (viewDepth < split - overlap)
    {
        if (valid0)
            return SampleShadowCascade(tc0, 0);

        if (valid1)
            return SampleShadowCascade(tc1, 1);

        return lit;
    }

    // Blend: split - overlap ~ split
    if (viewDepth < split)
    {
        if (valid0 && valid1)
        {
            float t = smoothstep(
                split - overlap,
                split,
                viewDepth
            );

            float3 s0 = SampleShadowCascade(tc0, 0);
            float3 s1 = SampleShadowCascade(tc1, 1);

            return lerp(s0, s1, t);
        }

        if (valid0)
            return SampleShadowCascade(tc0, 0);

        if (valid1)
            return SampleShadowCascade(tc1, 1);

        return lit;
    }

    if (valid1)
        return SampleShadowCascade(tc1, 1);

    return lit;
}

float4 main(VS_OUT pin) : SV_TARGET
{
    
    float3 N0 = normalize(pin.normal);
    float3 T = normalize(pin.tangent);
    float3 B = normalize(pin.binormal);
    float3x3 TBN = { T, B, N0 };
    
    
    float3 CtoP_distance = cameraPosition.xyz - pin.position.xyz;
    float3 V = normalize(CtoP_distance);
    float3 viewDirTS = normalize(float3(dot(V, T), dot(V, B), dot(V, N0)));
    float2 texcoord = pin.texcoord;
  
    //POM
    float distanceSq = dot(CtoP_distance, CtoP_distance);
    
    float minLayers = 0.0f, maxLayers = 0.0f;
    if (distanceSq <25.0f)
    {
        minLayers = 16.0f; maxLayers = 16.0f;
    }
    else
    {
        minLayers = 1.0f; maxLayers = 1.0f;
    }
        
    if (pbr_data_override.usePom == 1)
    {
        texcoord = ParallaxOcclusionMapping(pin.texcoord,viewDirTS,material_textures[BUMP],LinearSampler,
            pbr_data_override.heightscale, minLayers, maxLayers);
    }
    
     //dissolve
    float dissolveEdge = 1.0f;
    if (pbr_data_override.dissolveThreshold > 0.0f)
    {
        float noise = noiseMap.Sample(LinearSampler, pin.texcoord).r;
    
        float remaining = (noise - pbr_data_override.dissolveThreshold);
        clip(remaining);
        dissolveEdge = saturate(remaining / 0.08f);
    }
    
    //baseColor
    float4 baseColor = materialColor;
    if (baseIndex > -1)
    {
        float4 sampled = material_textures[BASECOLOR].Sample(LinearSampler, texcoord);
        sampled.rgb = pow(sampled.rgb, 2.2f);
        baseColor *= sampled;
    }
    
    //metallic金属質/粗さ
    float roughnessValue = pbr_data_override.roughness;
    float metallic = pbr_data_override.metalness;
    if (metalnessRoughnessIndex > -1)
    {
        float4 metallicRoughness = material_textures[METALLIC_ROUGHNESS].Sample(LinearSampler, texcoord);
        roughnessValue = saturate(pbr_data_override.roughness * metallicRoughness.g);
        metallic = saturate(pbr_data_override.metalness * metallicRoughness.b);
        
    }
    
    //Macro Variation
    if (bumpIndex >= 0)
    {
        float2 macroUV = pin.position.xz * pbr_data_override.macroScale;
        float2 warp = float2(fbm(macroUV + float2(5.2, 1.3), 3), fbm(macroUV + float2(1.7, 9.2), 3));
        float macroNoise = fbm(macroUV + warp * 0.5f, 4);
        
        float3 macroColorDry = pbr_data_override.macroColorDry.rgb;
        float3 macroColorWet = pbr_data_override.macroColorWet.rgb;
    
        float3 macroTintDry = macroColorDry.rgb;
        float3 macroTintWet = macroColorWet.rgb;
        float3 macroTint = lerp(macroTintDry, macroTintWet, macroNoise);

        baseColor.rgb *= lerp(float3(1, 1, 1), macroTint, pbr_data_override.macroStrength);

        float macroRoughnessMod = lerp(1.0f, 0.88f, macroNoise);
        roughnessValue = saturate(roughnessValue * macroRoughnessMod);
    }
    
    float damageAmount = saturate(pbr_data_override.damageAmount);
    float2 damageMasks = float2(0, 0);
    [branch]
    if (damageAmount > 0.0f)
    {
        damageMasks = Phase2CrackMasks(pin.texcoord,
            pbr_data_override.crackScale,pbr_data_override.crackWidth,pbr_data_override.damageCoverage);
        float charredRim = damageMasks.x * damageAmount;
        baseColor.rgb *= 1.0f - charredRim * saturate(pbr_data_override.crackEdgeDarken);
        roughnessValue = lerp(roughnessValue, max(roughnessValue, 0.92f), charredRim);
    }
    
    //光の遮蔽値
    float occlusion = 1.0f;
    if (occlusionIndex > -1)
        occlusion = material_textures[OCCLUSION].Sample(LinearSampler, texcoord).r;
        
    const float occlusion_strength = pbr_data_override.occlusionStrength;
    
    //	(非金属部分)
    float3 albedo = baseColor.rgb;
    
    //	入射光のうち拡散反射になる割合
    float3 diffuseReflectance = lerp(albedo, 0.0f, metallic);
    //	垂直反射時のフレネル反射率(非金属でも最低4%は鏡面反射する)
    float albedoStrength = 0.04f * pbr_data_override.albedoStrength;
    float3 F0 = lerp(albedoStrength.xxx, albedo, metallic);

    float3 N = GetNormalFromMap1(pin, texcoord, N0, T, B);

    //	直接光のシェーディング
    float3 totalDiffuse = 0.0f;
    float3 totalSpecular = 0.0f;
    
    //平行光
    {
        float3 L = -normalize(directionalLightData.direction.xyz);
        float3 LC = directionalLightData.color.rgb * directionalLightData.color.a;

        DirectBRDF(diffuseReflectance, F0, N, V, L, LC, roughnessValue, totalDiffuse, totalSpecular);
    }
    float3 shadow = CalcShadow(pin);
    totalDiffuse *= shadow;
    totalSpecular *= shadow;
    
    // Point lights
    for (int i = 0; i < pointLightCount; ++i)
    {
        float3 lightVector = pointLightData[i].position.xyz - pin.position.xyz;
        float lightLength = length(lightVector);

        if (lightLength >= pointLightData[i].range)
            continue;

        float attenuation = saturate(1.0f - lightLength / pointLightData[i].range);
        attenuation *= attenuation;

        lightVector /= lightLength;

        float3 lightColor = pointLightData[i].color.rgb * pointLightData[i].color.a;

        float3 diffuse = 0.0f;
        float3 specular = 0.0f;

        DirectBRDF(diffuseReflectance, F0, N, V, lightVector, lightColor * attenuation,
            roughnessValue, diffuse, specular);

        totalDiffuse += diffuse;
        totalSpecular += specular;
    }

    // Spot lights
    for (int j = 0; j < spotLightCount; ++j)
    {
        float3 lightVector = pin.position.xyz - spotLightData[j].position.xyz;
        float lightLength = length(lightVector);

        if (lightLength >= spotLightData[j].range)
            continue;

        float attenuation = saturate(1.0f - lightLength / spotLightData[j].range);
        attenuation *= attenuation;

        lightVector /= lightLength;

        float3 spotDirection = normalize(spotLightData[j].direction.xyz);
        float angle = dot(spotDirection, lightVector);
        float area = spotLightData[j].innerCorn - spotLightData[j].outerCorn;

        attenuation *= saturate(1.0f - (spotLightData[j].innerCorn - angle) / area);

        float3 lightColor = spotLightData[j].color.rgb * spotLightData[j].color.a;

        float3 diffuse = 0.0f;
        float3 specular = 0.0f;

        DirectBRDF(diffuseReflectance, F0, N, V, lightVector, lightColor * attenuation,
            roughnessValue, diffuse, specular);

        totalDiffuse += diffuse;
        totalSpecular += specular;
    }
    
    //IBL
    {
        float3 ambient = ambientLightColor.rgb * ambientLightColor.a;
        
        totalDiffuse += ambient * DiffuseIBL(N, V, roughnessValue, diffuseReflectance,
                F0, diffuseIrradianceMap, LinearSampler);
        
        totalSpecular += ambient * SpecularIBL(N, V, roughnessValue, F0,
                brdfLutMap, specularPrefilterMap, LinearSampler);
    }
        
    //	遮蔽処理
    totalDiffuse = lerp(totalDiffuse, totalDiffuse * occlusion, occlusion_strength);
    totalSpecular = lerp(totalSpecular, totalSpecular * occlusion, occlusion_strength);
    
    //自己発光色
    //float3 emissive = float3(0, 0, 0);
    float3 emissive = emissiveColor;
    if (emissiveIndex > -1)
    {
        float3 emissiveSample = material_textures[EMISSIVE].Sample(LinearSampler, texcoord).rgb;
        emissive *= pow(max(emissiveSample, 0.0f), 2.2f);
    }
    emissive += damageMasks.y * damageAmount * pbr_data_override.damageGlowColor;
    emissive *= pbr_data_override.emissiveStrength;
    float3 color = totalDiffuse + totalSpecular + emissive;
    
    // Fog
    color = CalcFog(color, fogColor, fogDensity, fogHeight, pin.position.y, CtoP_distance);
    
    // Dissolve Edge
    color = lerp(float3(pbr_data_override.dissolveColor), color, dissolveEdge);
    
    // Linear -> sRGB
    color.rgb = pow(color.rgb, 1.0f / gama);
   
   
    
    return float4(color, baseColor.a);

}
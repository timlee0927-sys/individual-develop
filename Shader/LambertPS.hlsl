#include "PCSS.hlsli"

#define BASECOLOR           0
#define NORMAL              1
#define EMISSIVE            2
#define OCCLUSION           3
#define METALLIC_ROUGHNESS  4
Texture2D<float4> material_textures[5] : register(t0);

SamplerState LinearSampler	: register(s0);


float4 main(VS_OUT pin) : SV_TARGET
{
    float4 diffuse_color = material_textures[BASECOLOR].Sample(LinearSampler, pin.texcoord);

    float3 E = normalize(pin.position.xyz - cameraPosition.xyz);
    float3 L = normalize(directionalLightData.direction.xyz);
    float3x3 mat = { normalize(pin.tangent), normalize(pin.binormal), normalize(pin.normal) };
    float3 N = material_textures[NORMAL].Sample(LinearSampler, pin.texcoord).rgb;
    N = normalize(mul(N * 2.0f - 1.0f, mat));
    
    // マテリアル定数
    float3 ka = float3(1, 1, 1);
    float3 kd = float3(1, 1, 1);
    float3 ks = float3(1, 1, 1);
    float shiness = 128;
    
    float3 ambient = ka * ambientLightColor.rgb;
    
    
    float3 directional_diffuse = CalcLambert(N, L, directionalLightData.color.rgb, kd.rgb);
    float3 directional_specular = CalcPhongSpecular(N, L, E, directionalLightData.color.rgb, ks.rgb);
    {
        float3 shadow = 1;
        for (int k = 0; k < ShadowmapCount; ++k)
        {
            float3 shadowTexcoord = pin.shadowTexcoord[k];
		// シャドウマップのUV範囲内か、深度値が範囲内か判定する
            if (shadowTexcoord.z >= 0 && shadowTexcoord.z <= 1 &&
			shadowTexcoord.x >= 0 && shadowTexcoord.x <= 1 &&
			shadowTexcoord.y >= 0 && shadowTexcoord.y <= 1)
            {
			// シャドウマップから深度値取得
   //             float depth = shadowMap[k].Sample(shadowMapSamplerState, shadowTexcoord.xy).r;
			//// 深度値を比較して影かどうかを判定する
   //             if (shadowTexcoord.z - depth > shadowBias[k])
   //                 shadow = shadowColor;
                
                shadow = float3(1, 1, 1);;
                break;
            }
        }

        directional_diffuse *= shadow;
        directional_specular *= shadow;
    }
    // 点光源の処理
    float3 pointDiffuse = (float3) 0;
    float3 pointSpecular = (float3) 0;
    int i;
    for (i = 0; i < pointLightCount; ++i)
    {
		// ライトベクトルを算出
        float3 lightVector = pin.position.xyz - pointLightData[i].position.xyz;

		// ライトベクトルの長さを算出
        float lightLength = length(lightVector);

		// ライトの影響範囲外なら後の計算をしない。
        if (lightLength >= pointLightData[i].range)
            continue;

		// 距離減衰を算出する
        float attenuate = saturate(1.0f - lightLength / pointLightData[i].range);

        lightVector = lightVector / lightLength;
        pointDiffuse += CalcLambert(N, lightVector,
			pointLightData[i].color.rgb, kd) * attenuate;
        pointSpecular += CalcPhongSpecular(N, lightVector, E, 
            pointLightData[i].color.rgb, ks.rgb) * attenuate;

    }

	// スポットライトの処理
    float3 spotDiffuse = (float3) 0;
    float3 spotSpecular = (float3) 0;
    int j;
    for (j = 0; j < spotLightCount; ++j)
    {
		// ライトベクトルを算出
        float3 lightVector = pin.position.xyz - spotLightData[j].position.xyz;

		// ライトベクトルの長さを算出
        float lightLength = length(lightVector);

        if (lightLength >= spotLightData[j].range)
            continue;

		// 距離減衰を算出する
        float attenuate = saturate(1.0f - lightLength / spotLightData[j].range);

        lightVector = normalize(lightVector);

		// 角度減衰を算出してattenuateに乗算する
        float3 spotDirection = normalize(spotLightData[j].direction.xyz);
        float angle = dot(spotDirection, lightVector);
        float area = spotLightData[j].innerCorn - spotLightData[j].outerCorn;
        attenuate *= saturate(1.0f - (spotLightData[j].innerCorn - angle) / area);

        spotDiffuse += CalcLambert(N, lightVector,
			spotLightData[j].color.rgb, kd) * attenuate;
        spotSpecular += CalcPhongSpecular(N, lightVector, E,
            spotLightData[j].color.rgb, ks.rgb) * attenuate;
    }

    float4 color = float4(0,0,0, diffuse_color.a);
    color.rgb += diffuse_color.rgb * (ambient + directional_diffuse + pointDiffuse + spotDiffuse);
    color.rgb += directional_specular + pointSpecular + spotSpecular;
    return color;

}

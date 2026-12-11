#include "Finalpass.hlsli"

// シーンテクスチャ
Texture2D sceneTexture : register(t0);
Texture2D depthTexture : register(t1);
SamplerState sceneSampler : register(s0);

#if	defined( UNIT_GN_01 )
//  乱数関数
float rand(float2 seeds)
{
    return frac(sin(dot(seeds, float2(12.9898f, 78.233f))) * 43758.5453123f);
}
float rand(float t)
{
    return rand(float2(t, t));
}

//  グリッチノイズ用時間取得関数
float getTickedTime(float fps)
{
    float delta = 1.0f / fps;
    float garbage = fmod(gn_time, delta);
    return gn_time - garbage;
}

float blockNoise(float2 seeds)
{
    return rand(floor(seeds));
}
#endif	//	defined( UNIT_GN_01 )

float4 main(VS_OUT pin) : SV_TARGET
{
	// メインテクスチャ
    float4 color = sceneTexture.Sample(sceneSampler, pin.texcoord) * pin.color;
	
#if defined( UNIT_RB_01 )
    // メインテクスチャのサイズ情報などを取得
    float2 sceneTextureDimensions;
    sceneTexture.GetDimensions(sceneTextureDimensions.x, sceneTextureDimensions.y);

    // ラジアルブラー処理
    if (rb_samplingCount > 1 && rb_radius > 0.001f)
    {
        // 1. ブラーの中心からピクセル位置へのベクトル（中心から外側へ）
        float2 dir = pin.texcoord - rb_center;
        
        // 画面のアスペクト比を補正（円形が横に伸びるのを防ぐ）
        float aspect = sceneTextureDimensions.x / sceneTextureDimensions.y;
        float2 dir_aspect = dir * float2(aspect, 1.0f);
        float dist = length(dir_aspect);

        // 2. マスク処理（エルデンリング風：中心/爆発範囲内が強くブラー、外側はクリア）
#if defined( UNIT_RB_02 )
        // rb_mask_radius を UV 空間スケールに変換 (例: 0.0 ~ 1.0 の範囲で調整できるように調整)
        // ImGui でピクセル指定（例: 200.0）している場合は sceneTextureDimensions.y で割る
        float mask_radius = (rb_mask_radius > 1.0f) ? (rb_mask_radius / sceneTextureDimensions.y) : rb_mask_radius;
        float spatialMask = 1.0f - smoothstep(0.0f, mask_radius, dist);
        
        float pixelDepth = depthTexture.Sample(sceneSampler, pin.texcoord).r;
        float centerDepth = depthTexture.Sample(sceneSampler, rb_center).r;
        
        float depthDiff = centerDepth - pixelDepth;
        float depthMask = smoothstep(0.01f, 0.001f, depthDiff);
        
        float finalMask = spatialMask * depthMask;
        // 中心(0.0)で 1.0、mask_radius に達すると 0.0 になる減衰マスク
#else
        float finalMask = 1.0f; // UNIT_RB_02 が未定義の場合は全体適用
#endif

        // 3. ブラーの移動量を計算（距離・強度・マスク値を反映）
        // ※ rb_radius は ImGui のスライダー感度に合わせ 0.01f を乗算
        float2 blur_vector = dir * (rb_radius * 0.01f) * finalMask;
        float4 result_color = color;

        // 4. サンプリング処理
        for (int index = 1; index < rb_samplingCount; ++index)
        {
            float scale = (float) index / (float) rb_samplingCount;
            // 外側に向かって放射状にサンプリング
            result_color += sceneTexture.Sample(sceneSampler, pin.texcoord - blur_vector * scale);
        }

        // サンプリング平均化
        result_color /= (float) rb_samplingCount;

        // 5. 最終カラー合成（マスク値に応じて元の画像と補間）
        color.rgb = lerp(color.rgb, result_color.rgb, finalMask);
    }
#endif // defined( UNIT_RB_01 )
    
#if	defined( UNIT_GN_01 )
    //  グリッチノイズ
    //  本来は別枠で処理した方が良い
    //  グリッチノイズ処理　＞　ファイナルパス処理 といった感じに。
    {
        float2 uv = pin.texcoord;
        
        //  ベースのグリッチノイズ計算
        //  状況に応じてブロック化して壊れている感を演出
        float glitch_step = lerp(gn_base_amount.x, gn_base_amount.y, rand(getTickedTime(gn_base_fps)));
        float base_uv = round(uv.x * glitch_step) / glitch_step;
        uv.x = lerp(uv.x, base_uv, gn_base_intensity);

        float3 glitch_color;
#if defined( UNIT_GN_02 )
        //  色毎にずれを加えてみる
        float2 uv_r = uv + gn_ca_color_factor.x * lerp(-0.01f, 0.01f, rand(getTickedTime(gn_ca_fps * 1)));
        float2 uv_g = uv + gn_ca_color_factor.y * lerp(-0.01f, 0.01f, rand(getTickedTime(gn_ca_fps * 2)));
        float2 uv_b = uv + gn_ca_color_factor.z * lerp(-0.01f, 0.01f, rand(getTickedTime(gn_ca_fps * 3)));
        uv_r = lerp(uv, uv_r, gn_ca_intensity);
        uv_g = lerp(uv, uv_g, gn_ca_intensity);
        uv_b = lerp(uv, uv_b, gn_ca_intensity);

        //  色を取得
        glitch_color.r = sceneTexture.Sample(sceneSampler, uv_r).r;
        glitch_color.g = sceneTexture.Sample(sceneSampler, uv_g).g;
        glitch_color.b = sceneTexture.Sample(sceneSampler, uv_b).b;
#else   //  defined( UNIT_GN_02 )
        glitch_color = sceneTexture.Sample(sceneSampler, uv).rgb;
#endif  //  defined( UNIT_GN_02 )

#if defined( UNIT_GN_03 )
        //  色ノイズ
        float w_c = step(pow(rand(int2(uv * rand(getTickedTime(gn_base_fps)) * gn_cs_size)), 3.5f), 0.5f);
        float3 color_shift = lerp(glitch_color, glitch_color - color.bbg * 2 + glitch_color.grr * 2, w_c);
        glitch_color = lerp(glitch_color, color_shift, gn_cs_intensity);
#endif  //  defined( UNIT_GN_03 )

        //  ノイズ設定
        color.rgb = lerp(color.rgb, glitch_color, gn_intensity);
    }
#endif	//	defined( UNIT_GN_01 )

	// 色調補正処理
	{
		// RGB > HSVに変換
        color.rgb = RGB2HSV(color.rgb);

		// 色相調整
        color.r += cg_hueShift;

		// 彩度調整
        color.g *= cg_saturation;

		// 明度調整
        color.b *= cg_brightness;

		// HSV > RGBに変換
        color.rgb = HSV2RGB(color.rgb);
    }

#if	defined( UNIT_VN_01 )
    //  ヴィネット処理
    if (vn_intensity > 0)
    {
#if	defined( UNIT_VN_02 )
        if (vn_iris > 0.5f) //  アイリスイン/アウト
        {
            float2 vn_vector = pin.texcoord - vn_center;
            float aspect = sceneTextureDimensions.x / sceneTextureDimensions.y;
            vn_vector.x *= lerp(1.0f, aspect, vn_rounded);
            float intensity = lerp(lerp(0.3f, 1.0f, vn_intensity), vn_intensity, vn_rounded);
            float factor = step(1 - intensity, length(vn_vector));
            color.rgb *= lerp((float3) 1.0f, vn_color.rgb, saturate(factor));
        }
        else //  ビネット
#endif	//  defined( UNIT_VN_02 )
        {
            float2 d = abs(pin.texcoord - vn_center) * vn_intensity;
            //  減光をスクリーンに合わすかどうか
            d.x *= lerp(1.0f, sceneTextureDimensions.x / sceneTextureDimensions.y, vn_rounded);
            d = pow(saturate(d), vn_roundness);
            //  強度を算出
            float factor = pow(saturate(1.0f - dot(d, d)), vn_smoothness);
            color.rgb *= lerp(vn_color.rgb, (float3) 1.0f, factor);
        }
    }
#endif	//  defined( UNIT_VN_01 )
    
    return color;
}

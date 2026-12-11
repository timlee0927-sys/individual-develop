#pragma once
#include <memory>
#include <vector>
#include <DirectXMath.h>
#include "System/DepthStencil.h"
#include "System/RenderContext.h"
#include "System/Model.h"

// シャドウマップのサイ
//static const UINT SHADOWMAP_SIZE = 4096;
static const int SHADOWMAP_SIZES[ShadowmapCount] = { 2048,2048 };

class Light;
class Model;

// フラスタム平面
FrustumPlanes ExtractFrustumPlanes(const DirectX::XMFLOAT4X4& vp);

class ShadowmapRenderer
{
public:
    ShadowmapRenderer() ;

    // 通常描画用にシャドウマップデータをRenderContextに設定
    void PushRenderContext(RenderContext& rc);


    void RenderShadowmap(Light* mainDirectionalLight);

    // デバッグGUI
    void DrawDebugGUI();

private:
    DirectX::XMFLOAT4X4				lightViewProjection[ShadowmapCount];
    float							shadowBias[ShadowmapCount] = { 0.00001f,0.00002f };
    DirectX::XMFLOAT3				shadowColor = { 0.0f, 0.0f, 0.0f };
    float                           splitAreaScale[3] = {10.0f, 35.0f,100.0f };
    float				            lightSizeUV = 2;
    float				            minRadius = 3;
    float				            maxRadius = 20;
    int                             BLOCKER_COUNT = 16;
    int                             PCF_COUNT = 32;
    float				            ContactRadius = 0.01;
    float				            ContactStrength = 0.1;
    int                             shadowMode = 0;
    std::unique_ptr<DepthStencil>	shadowmapDepthStencil[ShadowmapCount];

    float cascadeOverlap = 4.0f;

    bool                enableFrustum = false;
    bool                enableFrustum_model = false;
    
};
#pragma once
#include <vector>
#include <unordered_map>
#include <string>
#include <DirectXMath.h>
#include "System/RenderContext.h"
#include "EffectMeshRender.h"

struct EffectMeshDesc
{
    std::string name = "";
    std::string psTextureFileName = "";
    std::string vsTextureFileName = "";

    float duration = 0.0f;
    DirectX::XMFLOAT3 position = { 0,0.8,0 };

    float startRadius = 3.0f;
    float endRadius = 3.0f;
    DirectX::XMFLOAT4 startColor = { 1, 1, 1, 1 };
    DirectX::XMFLOAT4 endColor = { 1, 1, 1, 0 };

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> psTextureSRV;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> vsTextureSRV;

    EffectParmsData effectParms;
    bool isHalfSphere = true;
};

class EffectMeshManager
{
public:
    void Initialize();
    void Finalize() { m_meshEffects.clear(); m_meshEffectPresets.clear(); }
    void Update(float elapsedTime);
    void Render(const RenderContext& rc);
    void DrawDebugGUI();
    void PlayEffectPreset(const std::string& presetName, DirectX::XMFLOAT3 pos);

private:
    int PlayEffectMesh(const EffectMeshDesc& desc);

private:
    struct EffectMeshInstance
    {
        EffectMeshDesc desc;
        float currentTime = 0.0f;
        bool active = false;
        bool render = true;
        bool isExpired = false;

        EffectParmsData liveEffectParms;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> psTextureSRV;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> vsTextureSRV;
    };

    std::vector<EffectMeshInstance> m_meshEffects;
    std::unordered_map<std::string, EffectMeshDesc> m_meshEffectPresets;
};


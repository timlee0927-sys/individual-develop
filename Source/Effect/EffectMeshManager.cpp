#include "EffectMeshManager.h"
#include "System/Graphics.h"
#include "System/Browse.h"
#include <imgui.h>
#include <algorithm>

void EffectMeshManager::Initialize()
{
    m_meshEffects.clear();
    m_meshEffectPresets.clear();

    float startRadius = 0.9f;
    float endRadius = 3.0f;

    EffectMeshDesc desc;
    desc.name = "BossExplosion1";
    desc.duration = 0.5f;
    desc.startRadius = 1.0;
    desc.endRadius = 0.0;

    desc.startColor = { 0.0f, 0.0f, 0.000f, 1.0f };
    desc.endColor = { 0.0f, 0.0f, 0.000f, 0.0f };
    desc.psTextureFileName = "Data\\Noise\\T_ElectricNoise.PNG";
    desc.vsTextureFileName = "Data\\Noise\\T_Perlin.PNG";
    desc.effectParms.fogColor = { 0.125f,0.125f,0.125f };
    desc.effectParms.BasefogDensity = 0.0f;
    desc.effectParms.coreColor = { 0.078f,0.066f,0.031f };
    desc.effectParms.FresnelPower = 0.6f;
    desc.effectParms.ScrollSpeed1 = { 0.13f,0.2f };
    desc.effectParms.ScrollSpeed2 = { 0.4f,0.3f };
    desc.effectParms.HeightFocus = 1.0f;
    desc.effectParms.NoiseContrast = 0.47f;
    desc.effectParms.HDRIntensity = 1.0f;
    
    m_meshEffectPresets["BossExplosion1"] = desc;

    desc.name = "BossExplosion2";
    desc.duration = 1.0f;
    desc.startRadius = startRadius ;
    desc.endRadius = endRadius + 0.1f;
    desc.startColor = { 0.992f, 0.789f, 0.379f, 1.0f };
    desc.endColor = { 0.973f, 0.757f, 0.323f, 0.2f };

    desc.psTextureFileName = "Data\\Noise\\T_Noise_Anisotropic2_height2.PNG";
    desc.vsTextureFileName = "Data\\Noise\\T_Perlin.PNG";
    desc.effectParms.fogColor = { 0.965f,0.667f,0.358f };
    desc.effectParms.BasefogDensity = 0.16f;
    desc.effectParms.coreColor = { 0.205f,0.138f,0.082f };
    desc.effectParms.FresnelPower = 1.0f;
    desc.effectParms.ScrollSpeed1 = { 0.19f,0.18f };
    desc.effectParms.ScrollSpeed2 = { 0.24f,0.3f };
    desc.effectParms.NoiseTiling1 = 1;
    desc.effectParms.NoiseTiling2 = 2;
    desc.effectParms.HDRIntensity = 1.0f;
    desc.effectParms.displacementStrenth = 0.15f;
    desc.effectParms.NoiseContrast = 0.46f;
    desc.effectParms.HeightFocus = 1.73f;
    m_meshEffectPresets["BossExplosion2"] = desc;

    desc.name = "BossExplosion3";
    desc.startRadius = startRadius + 0.1f;
    desc.endRadius = endRadius + 0.25f;
    desc.startColor = { 0.934f, 0.843f, 0.00f, 1.0f };
    desc.endColor = { 0.517f, 0.467f, 0.00f, 0.2f };

    desc.psTextureFileName = "Data\\Noise\\ColorNoise.PNG";
    desc.vsTextureFileName = "Data\\Noise\\T_Perlin.PNG";
    desc.effectParms.fogColor = { 0.0f,0.0f,0.0f };
    desc.effectParms.BasefogDensity = 0.15f;
    desc.effectParms.coreColor = { 0.927f,0.927f,0.369f };
    desc.effectParms.FresnelPower = 1.0f;
    desc.effectParms.ScrollSpeed1 = { 0.22f,0.49f };
    desc.effectParms.ScrollSpeed2 = { 0.41f,2.66f };
    desc.effectParms.NoiseTiling1 = 2;
    desc.effectParms.NoiseTiling2 = 4;
    desc.effectParms.displacementStrenth = 0.1f;
    desc.effectParms.NoiseContrast = 2.2f;
    desc.effectParms.HeightFocus = 1.66f;
    m_meshEffectPresets["BossExplosion3"] = desc;

    desc.name = "BossExplosion4";
    desc.startRadius = startRadius;
    desc.endRadius = endRadius;
    desc.startColor = { 0.12f, 0.101f, 0.064f, 1.0f };
    desc.endColor = { 0.12f, 0.101f, 0.064f, 0.0f };

    desc.psTextureFileName = "Data\\Noise\\T_CloudNoise.PNG";
    desc.vsTextureFileName = "Data\\Noise\\T_Perlin.PNG";
    desc.effectParms.fogColor = { 0.201f,0.199f,0.196f };
    desc.effectParms.BasefogDensity = 1.0f;
    desc.effectParms.coreColor = { 0.0f,0.0f,0.0f };
    desc.effectParms.FresnelPower = 0.0f;
    desc.effectParms.ScrollSpeed1 = { 0.3f,0.0f };
    desc.effectParms.ScrollSpeed2 = { 0.0f,0.0f };
    desc.effectParms.NoiseTiling2 = 0.0f;
    desc.effectParms.displacementStrenth = 0.0f;
    desc.effectParms.HeightFocus = 2.44f;
    desc.effectParms.NoiseContrast = 1.0f;
    m_meshEffectPresets["BossExplosion4"] = desc;
}

int EffectMeshManager::PlayEffectMesh(const EffectMeshDesc& desc)
{
    EffectMeshInstance instance;
    instance.desc = desc;
    instance.currentTime = 0.0f;
    instance.active = true;
    instance.liveEffectParms = desc.effectParms;

    // 載入貼圖 (若有需要)
    EffectMeshRenderer* renderer = Graphics::Instance().GetEffectMeshRenderer();
    if (renderer)
    {
        if (!desc.psTextureFileName.empty())
            renderer->AddTexture(Graphics::Instance().GetDevice(), desc.psTextureFileName.c_str(), instance.psTextureSRV.ReleaseAndGetAddressOf());

        if (!desc.vsTextureFileName.empty())
            renderer->AddTexture(Graphics::Instance().GetDevice(), desc.vsTextureFileName.c_str(), instance.vsTextureSRV.ReleaseAndGetAddressOf());
    }

    m_meshEffects.push_back(std::move(instance));
    return static_cast<int>(m_meshEffects.size() - 1);
}

void EffectMeshManager::PlayEffectPreset(const std::string& presetName, DirectX::XMFLOAT3 pos)
{
    auto it = m_meshEffectPresets.find(presetName);
    if (it != m_meshEffectPresets.end())
    {
        EffectMeshDesc desc = it->second; // 複製 Preset 設定
        desc.position = pos;              // 注入 Gameplay 實時位置

        PlayEffectMesh(desc); // 生成真正會消失的 Gameplay 特效實例
    }
}

void EffectMeshManager::Update(float elapsedTime)
{
    for (auto& effect : m_meshEffects)
    {
        if (!effect.active) continue;

        effect.currentTime += elapsedTime;

        if (effect.desc.duration > 0.0f && effect.currentTime >= effect.desc.duration)
        {
            effect.currentTime = effect.desc.duration;
            effect.isExpired = true;
            effect.active = false;
        }
    }

    m_meshEffects.erase(
        std::remove_if(m_meshEffects.begin(), m_meshEffects.end(),
            [](const EffectMeshInstance& effect) {
                return !effect.active;
            }),
        m_meshEffects.end());
}

void EffectMeshManager::Render(const RenderContext& rc)
{
    EffectMeshRenderer* renderer = Graphics::Instance().GetEffectMeshRenderer();
    if (!renderer) return;

    auto Lerp = [](float a, float b, float t)
        {
            return a + t * (b - a);
        };

    for (const auto& effect : m_meshEffects)
    {
        if (!effect.active) continue;
        if (!effect.render) continue;
        if (effect.isExpired) continue;

        // 計算動畫進度 0.0 ~ 1.0
        float progress = 0.0f;
        if (effect.desc.duration > 0.0f)
            progress = (std::clamp)(effect.currentTime / effect.desc.duration, 0.0f, 1.0f);
        else
            progress = 0.0f;

        // 1. 半徑插值 (帶 Easing 效果，例如 EaseOutSin)
        float currentRadius = Lerp(effect.desc.startRadius, effect.desc.endRadius, sinf(progress * DirectX::XM_PIDIV2));

        // 2. 顏色與 Alpha 插值
        DirectX::XMFLOAT4 currentColor;
        currentColor.x = Lerp(effect.desc.startColor.x, effect.desc.endColor.x, progress);
        currentColor.y = Lerp(effect.desc.startColor.y, effect.desc.endColor.y, progress);
        currentColor.z = Lerp(effect.desc.startColor.z, effect.desc.endColor.z, progress);
        currentColor.w = Lerp(effect.desc.startColor.w, effect.desc.endColor.w, progress);

        EffectParmsData liveParms = effect.liveEffectParms;
        liveParms.HDRIntensity = Lerp(effect.desc.effectParms.HDRIntensity, 1.0f, progress);
        // 3. 更新時間參數給 Shader (例如噪音滾動)
        renderer->settime(effect.currentTime);

        // 4. 發送給 Renderer
        renderer->DrawSphere(effect.desc.position, currentRadius, currentColor, liveParms,
            effect.psTextureSRV.Get(), effect.vsTextureSRV.Get(), effect.desc.isHalfSphere);

        renderer->Render(rc, rc.view, rc.projection);
    }
}


void EffectMeshManager::DrawDebugGUI()
{
    //Mesh Effect
    if (ImGui::TreeNode("Effect Mesh Manager"))
    {
        // ---------------------------------------------------------
        // 1. Presets 編輯區（修改 Preset 參數，下次 PlayEffectPreset 會使用新參數）
        // ---------------------------------------------------------
        if (ImGui::TreeNode("Presets Editor"))
        {
            for (auto& [presetName, desc] : m_meshEffectPresets)
            {
                if (ImGui::TreeNode(presetName.c_str()))
                {
                    // 一鍵測試播放該 Preset (以玩家/原點位置)
                    if (ImGui::Button("Spawn Test Instance"))
                    {
                        PlayEffectMesh(desc);
                    }

                    ImGui::Checkbox("Is Half Sphere", &desc.isHalfSphere);
                    ImGui::DragFloat("Duration (s)", &desc.duration, 0.1f, 0.1f, 30.0f);
                    ImGui::DragFloat("Start Radius", &desc.startRadius, 0.05f, 0.01f, 50.0f);
                    ImGui::DragFloat("End Radius", &desc.endRadius, 0.05f, 0.01f, 50.0f);
                    ImGui::ColorEdit4("Start Color", &desc.startColor.x, ImGuiColorEditFlags_Float);
                    ImGui::ColorEdit4("End Color", &desc.endColor.x, ImGuiColorEditFlags_Float);

                    if (ImGui::TreeNodeEx("2. Texture Settings", ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        constexpr size_t PATH_BUF_SIZE = 512;

                        // 定義載入與更新 Preset Texture 的通用 Lambda
                        auto loadTextureUI = [&](const char* label, const char* id, std::string& textureFileName, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& srv)
                            {
                                ImGui::PushID(id);

                                char pathBuf[PATH_BUF_SIZE] = "";
                                strcpy_s(pathBuf, textureFileName.c_str());

                                // 輔助 Lambda：負責呼叫 Renderer 載入貼圖
                                auto reloadSRV = [&](const char* path) {
                                    ID3D11Device* device = Graphics::Instance().GetDevice();
                                    EffectMeshRenderer* renderer = Graphics::Instance().GetEffectMeshRenderer();
                                    if (device && renderer && path && strlen(path) > 0)
                                    {
                                        renderer->AddTexture(device, path, srv.ReleaseAndGetAddressOf());
                                    }
                                    };

                                // 1. 文字輸入框 (按下 Enter 時更新並載入貼圖)
                                if (ImGui::InputText(label, pathBuf, PATH_BUF_SIZE, ImGuiInputTextFlags_EnterReturnsTrue))
                                {
                                    textureFileName = pathBuf;
                                    reloadSRV(pathBuf);
                                }

                                // 如果點擊輸入框外導致 Lose Focus，也同步更新檔案路徑
                                if (ImGui::IsItemDeactivatedAfterEdit())
                                {
                                    textureFileName = pathBuf;
                                }

                                ImGui::SameLine();

                                // 2. 檔案選擇視窗 (Browse Button)
                                if (ImGui::Button("Browse"))
                                {
                                    if (OpenFileFromWindow(pathBuf, static_cast<int>(PATH_BUF_SIZE)))
                                    {
                                        textureFileName = pathBuf;
                                        reloadSRV(pathBuf);
                                    }
                                }

                                ImGui::SameLine();

                                // 3. 手動重新載入按鈕 (Reload Button)
                                if (ImGui::Button("Reload"))
                                {
                                    reloadSRV(textureFileName.c_str());
                                }

                                // 顯示目前 SRV 狀態
                                ImGui::Text("  Status: %s", srv ? "Loaded" : "Null / Missing");

                                ImGui::PopID();
                            };

                        // 呼叫方式：傳入 Preset (desc) 裡面的路徑與 SRV
                        loadTextureUI("PS Noise", "PSNoise", desc.psTextureFileName, desc.psTextureSRV);
                        loadTextureUI("VS Noise", "VSNoise", desc.vsTextureFileName, desc.vsTextureSRV);

                        ImGui::TreePop();
                    }

                    // Shader 參數直接改 Preset 的 effectParms
                    EffectParmsData& parms = desc.effectParms;
                    if (ImGui::TreeNode("Shader Parameters"))
                    {
                        ImGui::ColorEdit3("Fog Color", &parms.fogColor.x, ImGuiColorEditFlags_Float);
                        ImGui::DragFloat("Base Fog Density", &parms.BasefogDensity, 0.01f);
                        ImGui::ColorEdit3("Core Color", &parms.coreColor.x, ImGuiColorEditFlags_Float);
                        ImGui::DragFloat("Fresnel Power", &parms.FresnelPower, 0.05f);
                        ImGui::DragFloat2("Scroll Speed 1", &parms.ScrollSpeed1.x, 0.01f);
                        ImGui::DragFloat2("Scroll Speed 2", &parms.ScrollSpeed2.x, 0.01f);
                        ImGui::DragInt("NoiseTiling1", &parms.NoiseTiling1, 1, 0);
                        ImGui::DragInt("NoiseTiling2", &parms.NoiseTiling2, 1, 0);
                        ImGui::DragFloat("DistortionStrength", &parms.DistortionStrength, 0.01f,0.0,5.0f);
                        ImGui::DragFloat("Flickerfrequency", &parms.Flickerfrequency, 0.1f,0.0,60.0f);
                        ImGui::DragFloat("HDR Intensity", &parms.HDRIntensity, 0.1f);
                        ImGui::DragFloat("bottomTransparency", &parms.bottomTransparency, 0.1f);
                        ImGui::DragFloat("EdgeSoftener", &parms.EdgeSoftener, 0.1f);
                        ImGui::DragFloat("displacementStrenth", &parms.displacementStrenth, 0.1f);
                        ImGui::DragFloat("NoiseContrast", &parms.NoiseContrast, 0.1f);
                        ImGui::DragFloat("HeightFocus", &parms.HeightFocus, 0.01f);

                        ImGui::TreePop();
                    }

                    ImGui::TreePop();
                }
            }
            ImGui::TreePop();
        }

        ImGui::Separator();
        ImGui::Text("Active Runtime Effects: %zu", m_meshEffects.size());
        if (ImGui::Button("Delete"))
        {
            m_meshEffects.clear();
        }
        ImGui::TreePop();
    }

}
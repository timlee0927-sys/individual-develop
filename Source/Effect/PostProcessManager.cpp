#include "PostProcessManager.h"
#include "System/Graphics.h"
#include <imgui.h>

void PostProcessManager::Initialize()
{
    m_postProcess.clear();

    PostProcessImpulse explosion;
    explosion.duration = 2.0f;
    explosion.bloomIntensity = 10.0f;       
    explosion.bloomThreshold = 0.27f;       
    explosion.radialBlurStrength = 50.0f;   
    explosion.radialBlurRadius = 1500.0f;   
    m_postProcess["Explosion"] = explosion;

    PostProcessImpulse funnel;
    funnel.duration = 1.0f;
    funnel.bloomIntensity = 2.0f;
    funnel.bloomThreshold = 0.5f;
    funnel.radialBlurStrength = 0.0f;
    funnel.radialBlurRadius = 0.0f;
    m_postProcess["Funnel"] = funnel;

    PostProcessImpulse Execution;
    Execution.duration = 1.0f;
    Execution.bloomIntensity = 2.0f;
    Execution.bloomThreshold = 0.5f;
    Execution.radialBlurStrength = 50.0f;
    Execution.radialBlurRadius = 500.0f;
    m_postProcess["Execution"] = Execution;

    PostProcessImpulse BossDeath;
    BossDeath.duration = 0.7f;
    BossDeath.bloomIntensity = 2.0f;
    BossDeath.bloomThreshold = 0.5f;
    BossDeath.radialBlurStrength = 50.0f;
    BossDeath.radialBlurRadius = 1550.0f;
    m_postProcess["BossDeath"] = BossDeath;

    PostProcessImpulse BossRoar;
    BossRoar.duration = 7.0f;
    BossRoar.colorHueShift = 351.0f;
    BossRoar.colorSaturation = 1.4f;
    BossRoar.colorBrightness = 1.5f;
    BossRoar.radialBlurStrength = 50.0f;
    BossRoar.radialBlurRadius = 1500.0f;
    m_postProcess["BossRoar"] = BossRoar;

    PostProcessImpulse BossEntranceRoar;
    BossEntranceRoar.duration = 7.0f;
    BossEntranceRoar.radialBlurStrength = 50.0f;
    BossEntranceRoar.radialBlurRadius = 1500.0f;
    m_postProcess["BossEntranceRoar"] = BossEntranceRoar;

    PostProcessImpulse Counter;
    Counter.duration = 13.0f;
    Counter.vignetteColor = { 0.0f,0.0f,0.0f,1 };
    Counter.vignetteStrength = 0.35f;
    m_postProcess["Counter"] = Counter;

    
}

void PostProcessManager::SetPostProcess(const std::string& presetName, DirectX::XMFLOAT3 pos)
{
    auto it = m_postProcess.find(presetName);
    if (it != m_postProcess.end())
    {
        PostProcessImpulse impulse = it->second; // パラメーターを複製
        impulse.radialBlurPosition = pos;        // 3D 位置を動的に反映

        Graphics::Instance().GetPostprocessingRenderer()->TriggerImpulse(impulse);
    }
}

void PostProcessManager::DrawDebugGUI()
{
    //PostProcess
    if (ImGui::TreeNode("Gameplay PostProcess"))
    {
        // Gameplay 中に使うすべての Preset を走査
        for (auto& [name, impulse] : m_postProcess)
        {
            if (ImGui::TreeNode(name.c_str())) // 各技の名前ごとにツリー項目を作成
            {
                ImGui::DragFloat("Duration", &impulse.duration, 0.1f, 0.1f, 3.0f, "%.2f s");


                bool ColorGrading = impulse.colorHueShift.has_value() && impulse.colorSaturation.has_value() && impulse.colorBrightness.has_value();
                if (ImGui::Checkbox("Enable ColorGrading", &ColorGrading))
                {
                    if (ColorGrading)
                    {
                        impulse.colorHueShift = 0.0f;
                        impulse.colorSaturation = 1.4f;
                        impulse.colorBrightness = 1.5f;
                    }
                    else
                    {
                        impulse.colorHueShift.reset();
                        impulse.colorSaturation.reset();
                        impulse.colorBrightness.reset();
                    }
                }
                if (ColorGrading)
                {
                    ImGui::DragFloat("colorHueShift", &impulse.colorHueShift.value(), 0.01, 0.0f, 360.0f);
                    ImGui::DragFloat("colorSaturation", &impulse.colorSaturation.value(), 0.01, 0.0f, 2.0f);
                    ImGui::DragFloat("colorBrightness", &impulse.colorBrightness.value(), 0.01, 0.0f, 2.0f);
                }

                // Bloom の制御
                bool hasBloom = impulse.bloomIntensity.has_value();
                if (ImGui::Checkbox("Enable Bloom", &hasBloom))
                {
                    if (hasBloom)
                    {
                        impulse.bloomIntensity = 5.0f;
                        impulse.bloomThreshold = 0.5f;
                    }
                    else 
                    { 
                        impulse.bloomIntensity.reset(); 
                        impulse.bloomThreshold.reset();
                    }
                }
                if (hasBloom)
                {
                    ImGui::DragFloat("Bloom Intensity", &impulse.bloomIntensity.value(), 0.01,0.0f, 30.0f);
                    ImGui::DragFloat("Bloom Threshold", &impulse.bloomThreshold.value(), 0.01,0.0f, 1.0f);
                }

                // Radial Blur の制御
                bool hasBlur = impulse.radialBlurStrength.has_value();
                if (ImGui::Checkbox("Enable Radial Blur", &hasBlur))
                {
                    if (hasBlur)
                    {
                        impulse.radialBlurStrength = 50.0f;
                        impulse.radialBlurRadius = 1500.0f;
                    }
                    else
                    {
                        impulse.radialBlurStrength.reset();
                        impulse.radialBlurRadius.reset();
                    }
                }
                if (hasBlur)
                {
                    ImGui::SliderFloat("Radial Strength", &impulse.radialBlurStrength.value(), 0.0f, 200.0f);
                    ImGui::SliderFloat("Radial Radius", &impulse.radialBlurRadius.value(), 0.0f, 5000.0f);
                }

                // Vignette の制御
                bool hasVignette = impulse.vignetteStrength.has_value();
                if (ImGui::Checkbox("Enable Vignette", &hasVignette))
                {
                    if (hasVignette) impulse.vignetteStrength = 0.5f;
                    else impulse.vignetteStrength.reset();
                }
                if (hasVignette)
                {
                    ImGui::ColorEdit4("color", &impulse.vignetteColor->x,ImGuiColorEditFlags_Float);
                    ImGui::SliderFloat("Vignette Strength", &impulse.vignetteStrength.value(), 0.0f, 1.0f);
                }

                ImGui::TreePop();
            }
        }

        ImGui::TreePop();
    }
}

#include "LightManager.h"
#include <imgui.h>
#include <string>
LightManager::~LightManager()
{
	Clear();
}

void LightManager::Register(Light* light)
{
	lights.emplace_back(light);
}

void LightManager::Remove(Light* light)
{
	std::vector<Light*>::iterator	it = std::find(lights.begin(), lights.end(), light);
	if (it != lights.end())
	{
		lights.erase(it);
		delete	light;
	}
}

void LightManager::Clear()
{
	for (Light* light : lights)
	{
		delete	light;
	}
	lights.clear();
}

void LightManager::PushRenderContext(RenderContext& rc)
{
	// ŠÂ‹«Œõ‚Ìî•ñ‚ð’Ç‰Á
	rc.ambientLightColor = ambientColor;

	// “o˜^‚³‚ê‚Ä‚¢‚éŒõŒ¹‚Ìî•ñ‚ðÝ’è
	for (Light* light : lights)
	{
		light->PushRenderContext(rc);
	}
}

void LightManager::DrawDebugGUI()
{
    
    if (ImGui::TreeNode("Directional"))
    {
        ImGui::ColorEdit3("AmbientColor", &ambientColor.x);
        int index = 0;
        for (Light* light : lights)
        {
            if (light->GetLightType() != LightType::Directional)
                continue;

            ImGui::PushID(index);
            light->DrawDebugGUI();
            ImGui::PopID();

            ++index;
        }
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Point"))
    {
        int index = 0;
        for (Light* light : lights)
        {
            if (light->GetLightType() != LightType::Point)
                continue;

            std::string label = "Point " + std::to_string(index);

            if (ImGui::TreeNode(label.c_str()))
            {
                ImGui::PushID(index);
                light->DrawDebugGUI();
                ImGui::PopID();
                ImGui::TreePop();
            }
            ++index;
        }
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Spot"))
    {
        int index = 0;
        for (Light* light : lights)
        {
            if (light->GetLightType() != LightType::Spot)
                continue;

            std::string label = "Spot " + std::to_string(index);

            if (ImGui::TreeNode(label.c_str()))
            {
                ImGui::PushID(index);
                light->DrawDebugGUI();
                ImGui::PopID();

                ImGui::TreePop();
            }

            ++index;
        }
        ImGui::TreePop();
    }
}


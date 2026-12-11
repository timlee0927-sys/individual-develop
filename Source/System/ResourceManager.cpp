#include <filesystem>
#include "Graphics.h"
#include "ResourceManager.h"
#include <imgui.h>
#include "GpuResourceUtils.h"
#include "Misc.h"

//第2次loading 極快
std::shared_ptr<Model> ResourceManager::LoadModel(ID3D11Device* device, const char* filename, float sampleRate)
{
    // キャッシュ確認
    auto it = modelCache.find(filename);
    if (it != modelCache.end())
    {
        std::shared_ptr<Model> model = it->second.lock();
        if (model != nullptr)
        {
            return model; // 既に読み込み済み
        }
    }

    // 新規読み込み
    std::shared_ptr<Model> model = std::make_shared<Model>(device, filename, sampleRate);
    modelCache[filename] = model;
    return model;
}


void ResourceManager::DrawDebugGUI()
{
    if (ImGui::CollapsingHeader("Resource", ImGuiTreeNodeFlags_DefaultOpen))
    {
        for (auto& it : modelCache)
        {
            std::filesystem::path filepath(it.first);
            int use_count = it.second.use_count();
            ImGui::Text("use_count = %5d : %s", use_count, filepath.filename().u8string().c_str());
        }
    }
}
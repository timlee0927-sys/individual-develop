#pragma once

#include <unordered_map>
#include <string>
#include <wrl/client.h>
#include <d3d11.h>

// リソースマネージャー
class ResourceManager
{
public:
	static ResourceManager& Instance()
    {
        static ResourceManager instance;
        return instance;
    }

public:
    std::shared_ptr<Model> LoadModel(ID3D11Device* device, const char* filename, float sampleRate = 60.0f);

    void DrawDebugGUI();
    void ClearModelCache() { modelCache.clear(); }

private:

    std::unordered_map<std::string, std::weak_ptr<Model>> modelCache;
};

#pragma once
#include <vector>
#include <string>
#include <d3d11.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include "System/RenderContext.h"
#include "System/Model.h"
#include <unordered_map>

struct TrailDesc
{
    std::string name = "";
    std::string groupName = "";
    Model* model = nullptr;
    int boneIndex = -1;
    std::string textureFileName = "";
    DirectX::XMFLOAT3 rootOffset = { 0, 0, 0 };
    bool autoTip = false;
    DirectX::XMFLOAT3 tipOffset = { 0, 0, 1.8f };
    float lengthScale = 1.0f;
    DirectX::XMFLOAT4 color[2] = { { 3, 1.5f, 0.5f, 1 }, { 3, 1.5f, 0.5f, 1 } };
    int maxPolygon = 32;
    float fadeOutDuration = 0.18f;
    float fadeEdge = 0.15f;
};

class TrailManager
{
public:
    void Initialize();
    void Finalize();
    void Update(float elapsedTime);
    void Render(const RenderContext& rc);
    void DrawDebugGUI();

    int CreateTrail(const TrailDesc& desc);
    void AddTrail(Model* model, const char* groupName, const char* name, const char* boneName, std::string textureFileName, const DirectX::XMFLOAT3& rootOffset,
        const DirectX::XMFLOAT3& tipOffset, const DirectX::XMFLOAT4& color0, const DirectX::XMFLOAT4& color1, std::initializer_list<int> attacks, bool autoTip = false, float lengthScale = 1.0f,int maxPolygon = 20);
    void StartTrail(int id);
    void StopTrail(int id);
    void StopTrailByGroup(const std::string& groupName);
    void ResetTrail(int id);

    void StopAllTrails();

private:
    struct TrailInstance
    {
        bool active = false;
        bool initialized = false;
        bool freeze = false;
        bool alwaysOn = false;
        bool renderDebug = true;

        std::string name = "";
        std::string groupName = "";
        Model* model = nullptr;
        int boneIndex = -1;
        std::string textureFileName = "";
        char texturePath[512] = {};

        DirectX::XMFLOAT3 rootOffset = {};
        DirectX::XMFLOAT3 tipOffset = {};
        DirectX::XMFLOAT4 color[2] = {};
        int tipMeshIndex = -1;
        int tipVertexIndex = -1;
        float lengthScale = 1.0f;
        int maxPolygon = 64;
        float fadeOutDuration = 0.18f;
        float fadeEdge = 0.15f;
        float fadeElapsed = 0.0f;

        std::vector<DirectX::XMFLOAT3> rootPositions;
        std::vector<DirectX::XMFLOAT3> tipPositions;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> textureSRV;
    };

    bool IsValidTrail(int id) const;
    std::vector<TrailInstance> m_trails;
    std::unordered_map<int, std::vector<int>> m_attackTrails;
    int Subdivisions = 6; //ñ˙ëÂñ˙ïΩääÅCñ˙è¨ñ˙êÎ?
};
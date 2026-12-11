#pragma once
#include "system/ModelRenderer.h"
#include "Shader/Skybox.h"
#include "System/ShapeRenderer.h"
#include "NavMesh/ArenaNavMesh.h"
#include <vector>
#include <string>

class Stage
{
public:
    Stage() {};
    ~Stage() {};

    void Initialize();
    void Finalize();
    void Update(float elapsedTime);

    void BeginOpenDoor();
    void BeginCloseDoor();
    void CloseDoorImmediately();
   
    bool ExtractStageWorldTriangles(const Model& model,const DirectX::XMFLOAT4X4& stageWorld,
        std::vector<float>& verticesXYZ,std::vector<int>& triangles);

    void Render( RenderContext& rc, ModelRenderer* renderer);
    void RenderShadow(const RenderContext& rc, ModelRenderer* renderer);

    void DrawDebugGUI();
    void RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer);

    const DirectX::XMFLOAT4X4& GetTransform() const { return terrain.transform; }
    void SetDoorCollision(bool enable)  { entranceScene.Collision = enable; }
    const ArenaNavMesh& GetNavigation() const { return m_navMesh; }

private:
    
    enum  
    {
        Terrain, Door, blockcount
    };

    uint64_t CollisionID[blockcount] = { 0 };

    std::shared_ptr<SkyBox> skyBox;
    PBR_data_override m_pbr_data_override;

    struct Transform
    {
        std::shared_ptr<Model> model;
        DirectX::XMFLOAT3 scale = { 1,1,1 };
        DirectX::XMFLOAT3 rotation = { 0,0,0 };
        DirectX::XMFLOAT3 position = { 0,0,0 };
        DirectX::XMFLOAT4X4 transform = { 1,0,0,0,
                                         0,1,0,0,
                                         0,0,1,0,
                                         0,0,0,1 };
    };
    Transform terrain;
    Transform door;

    struct FogData
    {
        DirectX::XMFLOAT4		fogColor = { 39.0f / 255.0f, 23.0f / 255.0f, 5.0f / 255.0f, 255.0f / 255.0f };
        float					fogDensity = 0.01f;
        float                   fogHeight = 40.0f;
        float                  gama = 2.2f;
    }m_fogData;

    struct EntranceScene
    {
        bool Collision = false;
        float doorDuration = 2.0f;
        float doorProgress = 0.0f;
        float doorTarget = 0.0f;
        float closedDoorY = 0.0f;
        float doorOpenHeight = 1.2f;
    }entranceScene;

    bool m_divide = true;

    ArenaNavMesh m_navMesh;
    ArenaNavConfig m_navConfig{};
    bool m_showNavMesh = false;
    std::vector<DirectX::XMFLOAT3> m_navDebugTriangles;
    std::string m_navBuildMessage;

private:
    void UpdateTransform(Transform& transform);
    void UpdateEntranceDoor(float elapsedTime);
    void InitializeNavMesh();
    void BuildNavMesh();

public:
    static Stage& Instance()
    {
        static Stage stage;
        return stage;
    }
};
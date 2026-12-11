#pragma once
#include <vector>
#include <string>
#include <DirectXMath.h>
#include "System/Model.h"
#include "Bone/PhysicalBone.h"
#include "Effect/ParticleRender.h"
#include "System/ShapeRenderer.h"

struct HairBoneGroup
{
    std::string              name;      // 顯示用嘅名（同 debug UI 用）
    std::vector<PhysicsBone> bones;
    bool                     visible = false;
    bool                     enabled = true;
    DirectX::XMFLOAT3 force = { 0, 0, 0 };
};

class PlayerPhysicsBoneComponent
{
public:
    std::vector<HairBoneGroup> hairGroups;          // 取代 12 條 vector + 12 個 bool
    std::vector<CollisionBone> CollisionBones;
    float windToHairScale = 0.3f;

    //debug
    bool visibleCollisionBones = false;
    float debugSize = 0.03f;

private:
    PhysicalBone physicalBoneSolver;

public:
    void SetUpBone(Model* model);
    void Update(float elapsedTime, ParticleRender* particleRender);
    void DrawDebugGUI();
    void RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer);

};


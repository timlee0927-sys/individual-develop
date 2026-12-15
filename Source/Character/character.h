#pragma once
#include <DirectXMath.h>
#include <memory>

#include "System/ShapeRenderer.h"
#include "System/RenderContext.h"
#include "System/Model.h"
#include "System/ModelRenderer.h"
#include "System/Audio.h"
#include "Effect/ParticleRender.h"

#include "Animation/AnimationController.h"

#include "MovementComponent.h"
#include "CombatComponent.h"
#include "IKComponent.h"
#include "Scene/GameMode.h"

enum class CharacterType : uint32_t
{
    Player = 1 << 0,
    AI = 1 << 1
};

class Character
{
public:
    Character() {};
    virtual ~Character() {};
    void UpdateTransform();

    //setter/getter
    const DirectX::XMFLOAT3& GetPosition() const { return Body.position; }
    const float GetFacingYaw() const { return Body.angle.y; }
    DirectX::XMFLOAT3 GetBodynodePostion(const std::string& nodeName);
    const DirectX::XMFLOAT3 GetBodynodeForward(const std::string& nodeName);

    void SetGameStart(bool start) { gameStart = start; }
    bool GetGameStart() { return gameStart; }

    CharacterAnimationController& GetAnimationController() { return c_animation; }
    MovementComponent& GetMovement() { return c_movementComp; }
    CombatComponent& GetCombat() { return c_combatComp; }

    void SetAnimationPreview(bool value) { animationFactor.previewMode = value; }
    bool IsAnimationPreview() const { return animationFactor.previewMode; }
    void PrepareAnimationPreview();
    void UpdateAnimationPreview(float elapsedTime);
    void FinishAnimationPreview();

    void DrawDebugGUI(std::string label);
    virtual void RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer);

protected:
    AudioSource* hitBGM = nullptr;
    CharacterAnimationController c_animation;
    std::unique_ptr<ParticleRender> c_particleRender;
    PBR_data_override m_pbr_data_override;

    struct Transform
    {
        std::shared_ptr<Model> model;
        float scaleFactor = 1.0f;
        DirectX::XMFLOAT3 scale = { 1,1,1 };
        DirectX::XMFLOAT3 angle = { 0,0,0 };
        DirectX::XMFLOAT3 position = { 0,0,0 };
        DirectX::XMFLOAT4X4 transform = { 1,0,0,0,
                                         0,1,0,0,
                                         0,0,1,0,
                                         0,0,0,1 };

    };
    Transform Body;
    Transform Monster;

    MovementComponent c_movementComp;
    CombatComponent c_combatComp;
    IKComponent c_ikComp;

    struct AnimationFactor
    {
        DirectX::XMFLOAT3 rootMotionMove{ 0.0f, 0.0f, 0.0f };
        bool previewMode = false;
    }animationFactor;

    bool gameStart = false;

protected:
    virtual void ResetAnimationPreviewEffects() {}
    virtual void ResetAnimationPreviewToggles() {}
    virtual float AnimationPreviewDelta(float elapsedTime) { return elapsedTime; }
    virtual void DispatchAnimationPreviewEvent(const AnimationEvent&) {}
    virtual void ApplyAnimationPreviewIK(float elapsedTime) {}
    virtual void TickAnimationPreviewEffects(float elapsedTime) {}
    size_t m_lastPreviewRevision = static_cast<size_t>(-1);
    std::string m_lastPreviewAction;
    std::vector<AnimationEvent> m_previewToggleEvents;

    void SetEquipment(Transform& equipment, const char* nodeName);
    void AddRootMotion(const DirectX::XMFLOAT3& localMotion, float MotionScale);

    virtual void OnLanding() {}
    virtual void OnDemage() {}
    virtual void OnDead() {}

};
#include "Boss/Boss.h"
#include "Collision/Spherecast.h"

void Boss::QueueAreaHitbox(const std::string& eventName)
{
    const std::string& action = c_animation.CurrentAction(AnimationLayer::Base);
    const auto* params = m_specialAttack.FindAreaAttack(action);
    if (params && params->Event == eventName) m_pendingAreaAction = action;
}

void Boss::ResetAreaHitboxes()
{
    m_pendingAreaAction.clear();
    m_activeAreaAction.clear();
    m_specialAttack.StopActionAreas();
}

void Boss::UpdateAreaHitboxes()
{
    const std::string& action = c_animation.CurrentAction(AnimationLayer::Base);
    const bool interrupted = !Body.model || deadParms.isDead || c_combatComp.StatusData.health <= 0 ||
        m_executionActive || stunParms.isStunned || stunParms.pendingStun ||
        action == "Hitback1" || action == "Hitback4" || action == "Stun" || action == "Death";

    if (interrupted)
    {
        m_specialAttack.StopAllAreas();
        ResetAreaHitboxes();
        return;
    }
    if (c_animation.GetCurrentAttackID() == AttackID::None ||
        (!m_activeAreaAction.empty() && m_activeAreaAction != action))
    {
        ResetAreaHitboxes();
        return;
    }
    if (m_pendingAreaAction.empty()) return;
    const std::string requested = m_pendingAreaAction;
    m_pendingAreaAction.clear();
    const auto* found = m_specialAttack.FindAreaAttack(requested);
    if (requested != action || !found) return;
    const auto& params = *found;
    if (!params.Bone.empty() && Body.model->GetNodeIndex(params.Bone.c_str()) < 0) return;

    auto center = params.Bone.empty() ? Body.position : GetBodynodePostion(params.Bone);
    center.x += params.WorldOffset.x;
    center.z += params.WorldOffset.z;
    if (params.ProjectToGround)
    {
        const DirectX::XMFLOAT3 start{ center.x, center.y + params.GroundSearchUp, center.z };
        const DirectX::XMFLOAT3 end{ center.x, center.y - params.GroundSearchDown, center.z };
        DirectX::XMFLOAT3 ground{}, normal{};
        if (Spherecast::Instance().RayCast(start, end, ground, normal) && normal.y > 0.3f)
            center.y = ground.y;
        else center.y = Body.position.y; 
    }
    center.y += params.WorldOffset.y;
    const AttackID ownerAttackID = c_animation.GetCurrentAttackID();
    const auto& tuning = BossPhaseTurning::Select(m_phaseProfiles, phase2.enable).Get(ownerAttackID);
    if (m_specialAttack.SpawnArea(requested, center, ownerAttackID, tuning.echoes) != 0)
        m_activeAreaAction = action;
}

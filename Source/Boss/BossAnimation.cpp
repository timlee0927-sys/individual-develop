#include "BossAnimation.h"
#include "Boss/Boss.h"
#include<imgui.h>

namespace Action
{
    constexpr const char* Idle = "Idle";
    constexpr const char* RunLoop = "Run";
    constexpr const char* WalkLoop = "WalkLoop";
    constexpr const char* WalkBackLoop = "WalkBackLoop";

    constexpr const char* RightHandAttack = "RightHandAttack";
    constexpr const char* RightHandAttack2 = "RightHandAttack2";

    constexpr const char* LeftHandAttack1 = "LeftHandAttack1";
    constexpr const char* LeftHandAttack2 = "LeftHandAttack2";
    constexpr const char* LeftHandAttack3 = "LeftHandAttack3";

    constexpr const char* LeftLegAttack = "LeftLegAttack";
    constexpr const char* LeftFootShock = "LeftFootShock";

    constexpr const char* Hit = "Hit";
    constexpr const char* Hitback1 = "Hitback1";
    constexpr const char* Hitback4 = "Hitback4";

    constexpr const char* Stun = "Stun";
    constexpr const char* SitDown = "SitDown";
    constexpr const char* StandUp = "StandUp";

    constexpr const char* Roar = "Roar";

    constexpr const char* JumpStart = "JumpStart";
    constexpr const char* JumpFly = "JumpFly";
    constexpr const char* JumpEnd = "JumpEnd";
    constexpr const char* JumpAttack = "JumpAttack";

    constexpr const char* Death = "Death";

}

void BossAnimation::Configure(CharacterAnimationController& animation)
{
    m_animation = &animation;
    // 動作 key、glb clip 名、loop、root、速度、blend 時間、再生後の次の動作、In、Out、event
    // Locomotion ------------------------------------------------------------
    animation.AddAction({ .name = Action::Idle,    .clipName = "Anim_BattleIdle_7",       .loop = true,  .blendInSeconds = 0.30f });
    
    animation.AddAction({ .name = Action::RunLoop,  .clipName = "Anim_Run_30",  .loop = true,
        .speed = 1.2f,.blendInSeconds = 0.2f,.events = {{ "WalkSound", 0.18f } ,{ "WalkSound", 0.70f } } });

    animation.AddAction({ .name = Action::WalkLoop,  .clipName = "Anim_Walk_45",       .loop = true, .blendInSeconds = 0.2f, .events = {{ "WalkSound", 0.05f } ,{ "WalkSound", 0.56f } } });

    animation.AddAction({ .name = Action::WalkBackLoop,  .clipName = "Anim_WalkBack_46",       .loop = true,.blendInSeconds = 0.2f, .events = {{ "WalkSound", 0.53f } ,{ "WalkSound", 0.895f } } });
    
    // Attack Combo ----------------------------------------------------------------
    animation.AddAction({ .name = Action::RightHandAttack, .clipName = "Anim_Attack1_0", .attackID = AttackID::Boss_RightHandAttack, .speed = 0.5f,.blendInSeconds = 0.21f,
        .events = {{ "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .33f }, { "HitEnd", .42f },{ "TrackStart", .0f },{ "TrackEnd", .35f },{ "TrackRecover", .79f },{"SpeedUp",0.35f},
        { "Particle", .42f },{ "Charge", .52f }, {"Explosion", .53f},{"Funnel", .645f},{ "AttackSound", 0.165f }  } });

    animation.AddAction({ .name = Action::LeftHandAttack1, .clipName = "Anim_Attack3_2", .attackID = AttackID::Boss_LeftHandAttack1,.speed = 0.5f,.blendInSeconds = 0.6f,
        .events = { { "AttackStart", 0.0f },{ "AttackEnd", .99f },{ "HitStart", .35f }, { "HitEnd", .48f },  { "TrailOpen", .36f }, { "TrailClose", .48f },{"SpeedUp",0.35f},
        { "TrackStart", .34f },{ "TrackEnd", .43f }, { "TrackRecover", .50f },{ "AttackSound", 0.24f } } });

    animation.AddAction({ .name = Action::LeftHandAttack2, .clipName = "Anim_Attack4_3", .attackID = AttackID::Boss_LeftHandAttack2,.speed = 0.5f,.blendInSeconds = 0.5f,
        .events = { { "AttackStart", 0.0f },{ "AttackEnd", .99f },{ "HitStart", .35f }, { "HitEnd", .48f },  { "TrailOpen", .36f }, { "TrailClose", .48f },{"SpeedUp",0.34f},
        { "TrackStart", .0f },{ "TrackEnd", .34f }, { "TrackRecover", .50f },{ "ComboCheck", .505f },{ "AttackSound", 0.165f } }});

    animation.AddAction({ .name = Action::LeftHandAttack3, .clipName = "Anim_Attack5_4", .attackID = AttackID::Boss_LeftHandAttack3,.speed = 0.5f,.blendInSeconds = 0.5f,
        .events = {{ "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .30f }, { "HitEnd", .50f },  { "TrailOpen", .34f }, { "TrailClose", .51f },{ "TrackStart", .0f },{ "TrackEnd", .34f }, { "TrackRecover", .50f },{"SpeedUp",0.34f},{ "ComboCheck", .505f },{ "AttackSound", 0.165f } } });

    animation.AddAction({ .name = Action::RightHandAttack2, .clipName = "Anim_Attack2_1", .attackID = AttackID::Boss_RightHandAttack2,.speed = 0.5f,.blendInSeconds = 0.5f,
        .events = {{ "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .30f }, { "HitEnd", .50f },  { "TrailOpen", .34f }, { "TrailClose", .51f },{ "TrackStart", .34f },{ "TrackEnd", .465f }, { "TrackRecover", .50f },{"SpeedUp",0.34f}, { "ComboCheck", .505f },{ "AttackSound", 0.2f } } });

    animation.AddAction({ .name = Action::LeftLegAttack, .clipName = "Anim_Attack6_5", .attackID = AttackID::Boss_LeftLegAttack,.speed = 0.6f,.blendInSeconds = 0.06f,
        .events = { { "AttackStart", 0.0f },{ "AttackEnd", .99f },{ "HitStart", .10f }, { "HitEnd", .45f },{ "TrackStart", .25f },{ "TrackEnd", .37f }, { "TrackRecover", .55f },{"SpeedUp",0.25f},{ "AttackSound", 0.115f }   } });

    animation.AddAction({ .name = Action::LeftFootShock, .clipName = "Anim_Attack7_6", .attackID = AttackID::Boss_LeftFootShock,.speed = 0.6f,.blendInSeconds = 0.2f,
        .events = {{ "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .34f }, { "HitEnd", .44f },{ "TrackStart", .1f },{ "TrackEnd", .20f }, { "TrackRecover", .55f },{"SpeedUp",0.34f}, { "Particle", .43f }, { "AreaHit", .43f }, }});

    // Jump Attack---------------------------------------------------------
    animation.AddAction({ .name = Action::JumpStart,   .clipName = "Anim_JumpStart_29", .attackID = AttackID::Boss_JumpAttack,.speed = 1.0f, .blendInSeconds = 0.2f,.nextAction = Action::Idle,.events = { { "AttackStart", 0.0f },},.sequenceName = "jumpAttack" });

    animation.AddAction({ .name = Action::JumpFly,   .clipName = "Anim_JumpFly_28", .loop = true, .speed = 1.0f, .blendInSeconds = 0.2f });

    animation.AddAction({ .name = Action::JumpEnd,   .clipName = "Anim_JumpEnd_26", .speed = 1.0f, .blendInSeconds = 0.2f,.nextAction = Action::Idle,.sequenceName = "Entrance" });

    animation.AddAction({ .name = Action::JumpAttack,   .clipName = "Anim_Attack7_6", .attackID = AttackID::Boss_JumpAttack,.speed = 0.6f, .blendInSeconds = 0.1f,.AnimationInTime = 0.45,.events = {  { "AttackEnd", 0.99f },{ "ComboCheck", .75f },} });

    // Roar ---------------------------------------------------------
    animation.AddAction({ .name = Action::Roar,   .clipName = "Anim_BattleRoar_8",  .attackID = AttackID::Boss_Roar,.speed = 0.6f, .blendInSeconds = 0.2f,.events = { { "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "Phase2", 0.32f },{ "AreaHit", .32f },} });

    // Stun ------------------------------------------------------------------
    animation.AddAction({ .name = Action::Stun,   .clipName = "Anim_Stun_37", .loop = true,.speed = 1.0f, .blendInSeconds = 0.6f });

    animation.AddAction({ .name = Action::SitDown,   .clipName = "Anim_SitDown_32", .loop = false,.speed = 1.0f, .blendInSeconds = 0.24f,.AnimationInTime = 0.20f });

    animation.AddAction({ .name = Action::StandUp,   .clipName = "Anim_StandUp_36", .loop = false,.speed = 1.5f, .blendInSeconds = 0.24f,.AnimationOutTime = 0.83f });

    // Hit ---------------------------------------------------------
    animation.AddAction({ .name = Action::Hit,   .clipName = "Anim_IdleGetHit_25", .speed = 2.0f, .blendInSeconds = 0.04f });

    animation.AddAction({ .name = Action::Hitback1,   .clipName = "Anim_GetHit1_18", .speed = 1.0f, .blendInSeconds = 0.2f,.nextAction = Action::Idle,.events = { { "SpeedDown", 0.2f }} });

    animation.AddAction({ .name = Action::Hitback4,   .clipName = "Anim_GetHit4_21", .speed = 1.0f, .blendInSeconds = 0.2f,.nextAction = Action::Idle,.events = { { "SpeedDown", 0.2f }} });

   
    // Death ---------------------------------------------------------
    animation.AddAction({ .name = Action::Death, .clipName = "Anim_Death_15",         .rootMotion = true, .blendInSeconds = 0.05f,.events = {{ "WalkSound", 0.755f }, { "Death", 1.0f }} });

    animation.Play(Action::Idle);
}

void BossAnimation::Update(const BossAnimationInput& input)
{
    if (!m_animation)
        return;

    if (input.intent == BossIntent::Death)
    {
        if (!m_animation->IsPlaying(Action::Death))
        {
            m_animation->Play(Action::Death,AnimationLayer::Base,false);
        }
        
        return;
    }
    
    if (m_animation->IsPlaying(Action::Death))
        return;

    if (input.intent == BossIntent::Stun)
    {
        if (!m_animation->IsPlaying(Action::Stun))
        {
            m_animation->Play(Action::Stun, AnimationLayer::Base, true);
        }
        return;
    }

    const std::string& action = m_animation->CurrentAction();
    if ((action == Action::StandUp) &&
        !m_animation->IsFinished(AnimationLayer::Base))
    {
        return;
    }

    if (input.intent == BossIntent::Hitback1 ||
        input.intent == BossIntent::Hitback4)
    {
        const char* action = input.intent == BossIntent::Hitback1
            ? Action::Hitback1 : Action::Hitback4;

        if (!m_animation->IsPlaying(action))
            m_animation->Play(action, AnimationLayer::Base, true);

        return;
    }
    // 攻撃アニメーションが終わるまでは、AI が動作を上書きできない。
    if (IsBusyAttack())
        return;

    if (input.intent == BossIntent::Roar)
    {
        if (!m_animation->IsPlaying(Action::Roar))
        {
            m_animation->Play(Action::Roar, AnimationLayer::Base, true);
        }
        return;
    }

    switch (input.intent)
    {
    case BossIntent::LegAttack:
        if (!m_animation->IsPlaying(Action::LeftLegAttack))
            m_animation->Play(Action::LeftLegAttack);
        break;


    case BossIntent::RightHandAttack:
        if (!m_animation->IsPlaying(Action::RightHandAttack))
            m_animation->Play(Action::RightHandAttack);
        break;

    case BossIntent::RightHandAttack2:
        if (!m_animation->IsPlaying(Action::RightHandAttack2))
            m_animation->Play(Action::RightHandAttack2);
        break;

    case BossIntent::LeftHandAttack1:
        if (!m_animation->IsPlaying(Action::LeftHandAttack1))
            m_animation->Play(Action::LeftHandAttack1);
        break;

    case BossIntent::LeftHandAttack2:
        if (!m_animation->IsPlaying(Action::LeftHandAttack2))
            m_animation->Play(Action::LeftHandAttack2);
        break;

    case BossIntent::LeftHandAttack3:
        if (!m_animation->IsPlaying(Action::LeftHandAttack3))
            m_animation->Play(Action::LeftHandAttack3);
        break;

    case BossIntent::LeftFootShock:
        if (!m_animation->IsPlaying(Action::LeftFootShock))
            m_animation->Play(Action::LeftFootShock);
        break;

    case BossIntent::JumpStart:
        if (!m_animation->IsPlaying(Action::JumpStart))
            m_animation->Play(Action::JumpStart);
        break;

    case BossIntent::JumpFly:
        if (!m_animation->IsPlaying(Action::JumpFly))
            m_animation->Play(Action::JumpFly);
        break;

    case BossIntent::JumpEnd:
        if (!m_animation->IsPlaying(Action::JumpEnd))
            m_animation->Play(Action::JumpEnd);
        break;

    case BossIntent::Walkforward:
        if (!m_animation->IsPlaying(Action::WalkLoop))
            m_animation->Play(Action::WalkLoop);
        break;
    case BossIntent::Walkback:
        if (!m_animation->IsPlaying(Action::WalkBackLoop))
            m_animation->Play(Action::WalkBackLoop);
        break;

    case BossIntent::Run:
        if (!m_animation->IsPlaying(Action::RunLoop))
            m_animation->Play(Action::RunLoop);
        break;

    default:
        if (!m_animation->IsPlaying(Action::Idle))
            m_animation->Play(Action::Idle);
        break;
    }
}

bool BossAnimation::IsAttacking() const
{
    if (!m_animation)
        return false;

    const std::string& action = m_animation->CurrentAction();

    return action == Action::RightHandAttack ||
        action == Action::RightHandAttack2 ||
        action == Action::LeftHandAttack1 ||
        action == Action::LeftHandAttack2 ||
        action == Action::LeftHandAttack3 ||
        action == Action::LeftLegAttack ||
        action == Action::LeftFootShock ||
        action == Action::JumpStart ||
        action == Action::JumpFly ||
        action == Action::JumpEnd ||
        action == Action::JumpAttack ||
        action == Action::Roar;
}

bool BossAnimation::IsBusyAttack() const
{
    if (!m_animation) return false;
    return IsAttacking() && !m_animation->IsFinished(AnimationLayer::Base);
}

void BossAnimation::ProcessAnimationEvent()
{
    if (!m_animation)
        return;

    for (const auto& e : m_animation->EventsThisFrame())
    {
        m_eventDispatcher.Dispatch(e);
    }
    //editor
    for (const auto& e : m_animation->ScrubEvents())
    {
        m_eventDispatcher.Dispatch(e);
    }

    m_animation->ClearScrubEvents();
}

void BossAnimation::PlayAdditiveAction(float force)
{
    m_animation->PlayAdditive(Action::Hit,force);
}

void BossAnimation::DrawDebugGUI()
{
    float t = m_animation->NormalizedTime(AnimationLayer::Base);
    ImGui::Text("Base action: %s", m_animation->CurrentAction(AnimationLayer::Base).c_str());
    ImGui::SameLine();
    ImGui::Text("Normalized Time: %.3f", t);
    float playback = m_animation->GetPlayBackRate();
    ImGui::Text("Playback Rate: %.2f", playback);

    ImGui::Separator();
  
}
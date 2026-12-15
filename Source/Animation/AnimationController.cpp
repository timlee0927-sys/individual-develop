#include "AnimationController.h"
#include <algorithm>
#include <cmath>

bool CharacterAnimationController::Initialize(Model* model)
{
    ClearActions();
    m_eventsThisFrame.clear();
    m_scrubEvents.clear();
    sequenceData.gameplayFloats.clear();

    m_upperMask.clear();
    m_additiveMask.clear();
    m_additiveWeight = 0.0f;

    locomotionBlend.ActionName.clear();
    locomotionBlend.OtherClipIndex = -1;
    locomotionBlend.BlendWeight = 0.0f;
    locomotionBlend.BlendTarget = 0.0f;
    locomotionBlend.OtherPlaybackSpeed = 1.0f;
    locomotionBlend.OtherPhaseOffset = 0.0f;
    locomotionBlend.RunCycleCount = 3; 
    locomotionBlend.OtherPose.clear();

    m_deferPreviewNextAction = false;

    m_model = model;
    if (!m_model) return false;
    m_clipIndices.clear();
    m_bindPose.clear();
    m_basePose.clear();
    m_upperPose.clear();
    m_finalPose.clear();
    const auto& clips = m_model->GetAnimations();
    for (int i = 0; i < static_cast<int>(clips.size()); ++i) m_clipIndices[clips[i].name] = i;
    m_model->GetNodePoses(m_bindPose);
    m_basePose = m_upperPose = m_finalPose = m_bindPose;
    return true;
}

void CharacterAnimationController::AddAction(AnimationAction action)
{
    std::sort(action.events.begin(), action.events.end(),
        [](const AnimationEvent& a, const AnimationEvent& b) 
        { return a.normalizedTime < b.normalizedTime; });
    m_actions[action.name] = std::move(action);
}

void CharacterAnimationController::ClearActions()
{
    Stop(AnimationLayer::Base);
    Stop(AnimationLayer::UpperBody);
    Stop(AnimationLayer::Additive);
    m_actions.clear();
    m_Sequences.clear();
}

bool CharacterAnimationController::ConfigureLocomotionBlend(const std::string& actionName, 
    const std::string& otherClipName)
{
    if (!m_model) return false;

    const AnimationAction* baseAction = Definition(actionName);
    if (!baseAction || !baseAction->loop || baseAction->rootMotion ||
        !baseAction->sequenceName.empty() ||
        m_clipIndices.find(baseAction->clipName) == m_clipIndices.end())
        return false;

    const auto other = m_clipIndices.find(otherClipName);
    if (other == m_clipIndices.end()) return false;

    locomotionBlend.ActionName = actionName;
    locomotionBlend.OtherClipIndex = other->second;
    locomotionBlend.BlendWeight = 0.0f;
    locomotionBlend.BlendTarget = 0.0f;
    locomotionBlend.OtherPlaybackSpeed = 1.0f;
    if (const auto it = m_actions.find("Dash");
        it != m_actions.end() && it->second.clipName == otherClipName)
    {
        locomotionBlend.OtherPlaybackSpeed = (std::max)(0.01f, it->second.speed);
    }
    locomotionBlend.OtherPhaseOffset = 0.0f;
    locomotionBlend.OtherPose = m_bindPose;
    return true;
}

void CharacterAnimationController::SetLocomotionBlendTarget(float target, bool snap)
{
    locomotionBlend.BlendTarget = std::clamp(target, 0.0f, 1.0f);
    if (snap) locomotionBlend.BlendWeight = locomotionBlend.BlendTarget;
}

void CharacterAnimationController::AdvanceLocomotionBlend(float elapsedTime)
{
    if (locomotionBlend.OtherClipIndex < 0 || m_base.action != locomotionBlend.ActionName ||
        m_base.playbackRate <= 0.0f)
        return;

    const float response = locomotionBlend.BlendTarget > locomotionBlend.BlendWeight
        ? locomotionBlend.BlendInResponse : locomotionBlend.BlendOutResponse;
    const float alpha = 1.0f - std::exp(-elapsedTime / (std::max)(0.001f, response));
    locomotionBlend.BlendWeight +=
        (locomotionBlend.BlendTarget - locomotionBlend.BlendWeight) * alpha;
}

void CharacterAnimationController::SampleLocomotionBlend(std::vector<Model::NodePose>& out)
{
    if (m_base.clipIndex < 0)
    {
        Sample(m_base, out);
        return;
    }

    const auto& clips = m_model->GetAnimations();
    const float baseLength = clips[m_base.clipIndex].secondsLength;
    const float otherLength = clips[locomotionBlend.OtherClipIndex].secondsLength;
    if (baseLength <= 0.0f || otherLength <= 0.0f)
    {
        Sample(m_base, out);
        return;
    }

    const float jogClipPhase = std::clamp(m_base.seconds / baseLength, 0.0f, 1.0f);
    const float gaitPhase = std::fmod(
        jogClipPhase * static_cast<float>(locomotionBlend.RunCycleCount), 1.0f);
    const float dashPhase = std::fmod(gaitPhase + locomotionBlend.OtherPhaseOffset, 1.0f);
    const float otherSeconds = dashPhase * otherLength;

    out = m_bindPose;
    m_model->ComputeAnimation(m_base.clipIndex, m_base.seconds, out);
    locomotionBlend.OtherPose = m_bindPose;
    m_model->ComputeAnimation(locomotionBlend.OtherClipIndex, otherSeconds, locomotionBlend.OtherPose);

    if (out.size() == locomotionBlend.OtherPose.size())
    {
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = Blend(out[i], locomotionBlend.OtherPose[i], locomotionBlend.BlendWeight);
    }

    if (m_base.blendSeconds > 0.0f && m_base.fromPose.size() == out.size())
    {
        const float t = std::clamp(m_base.blendTime / m_base.blendSeconds, 0.0f, 1.0f);
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = Blend(m_base.fromPose[i], out[i], t);
    }
}

bool CharacterAnimationController::Play(const std::string& name, AnimationLayer layerId, bool forceRestart)
{
    if (layerId == AnimationLayer::Base && m_Sequences.find(name) != m_Sequences.end())
    {
        if (!forceRestart && sequenceData.Active && m_activeSequence.name == name && m_base.action == name && !m_base.finished)
            return true;
        return PlaySequence(name);
    }

    const auto actionIt = m_actions.find(name);
    if (actionIt == m_actions.end()) return false;

    const AnimationAction* action = &actionIt->second;
    if (layerId == AnimationLayer::Base && !action->sequenceName.empty())
    {
        if (!forceRestart && sequenceData.Active && m_base.action == name &&
            m_activeSequence.name == action->sequenceName && !m_base.finished)
            return true;
        if (!PlaySequence(action->sequenceName, action->loop)) return false;
        m_base.action = name;
        m_sequenceAction.name = name;
        m_sequenceAction.nextAction = action->nextAction;
        m_sequenceAction.attackID = action->attackID;
        return true;
    }

    const auto found = m_clipIndices.find(action->clipName);
    if (found == m_clipIndices.end()) return false;

    LayerState& layer = Layer(layerId);
    if (layerId == AnimationLayer::Base) sequenceData.Active = false;
    if (!forceRestart && layer.action == name && !layer.finished) return true;

    if (layerId == AnimationLayer::Base)
    {
        ++m_previewRevision;
        m_scrubEvents.clear();
    }
    layer.action = name;
    layer.clipIndex = found->second;

    const auto& anim = m_model->GetAnimations()[layer.clipIndex];
    layer.seconds = anim.secondsLength * (std::clamp)(action->AnimationInTime, 0.0f, 1.0f);
    
    layer.finished = false;
    layer.blendSeconds = (std::max)(0.0f, action->blendInSeconds);
    layer.blendTime = 0.0f;
    layer.playbackRate = 1.0f;
    layer.firedEvent.assign(action->events.size(), false);
    layer.fromPose = m_finalPose.empty() ? m_bindPose : m_finalPose;

    layer.fadingOut = false;
    layer.fadeOutSeconds = 0.0f;
    layer.fadeOutTime = 0.0f;
    layer.fadeOutPose.clear();
    
    return true;
}

void CharacterAnimationController::Stop(AnimationLayer layerId)
{
    Layer(layerId) = LayerState{};
    if (layerId == AnimationLayer::Base)
    {
        sequenceData.Active = false;
        sequenceData.UsesConditions = false;
        sequenceData.Segment = -1;
        m_activeSequence = {};
        sequenceData.Spans.clear();
        m_rootMotion = {};
    }
}

void CharacterAnimationController::Update(float elapsedTime, const DirectX::XMFLOAT4X4& characterWorld)
{
    if (!m_model) return;
    m_eventsThisFrame.clear();
    const LayerState previousBase = m_base;

    if (elapsedTime > 0.0f)
    {
        AdvanceLocomotionBlend(elapsedTime);
        if (sequenceData.Active) AdvanceSequence(elapsedTime);
        else Advance(m_base, AnimationLayer::Base, elapsedTime);
        Advance(m_upper, AnimationLayer::UpperBody, elapsedTime);
        Advance(m_additive, AnimationLayer::Additive, elapsedTime,false);
        if (!sequenceData.Active) ExtractRootMotion(previousBase, m_base);
    }
    Apply(characterWorld);
}


float CharacterAnimationController::NormalizedTime(AnimationLayer layerId) const
{
    const LayerState& layer = Layer(layerId);
    if (!m_model || layer.clipIndex < 0) return 0.0f;
    const float length = m_model->GetAnimations()[layer.clipIndex].secondsLength;
    return length > 0.0f ? std::clamp(layer.seconds / length, 0.0f, 1.0f) : 0.0f;
}

void CharacterAnimationController::SetNormalizedTime(AnimationLayer layerId, float normalizedTime)
{
    LayerState& layer = Layer(layerId);
    if (!m_model || layer.clipIndex < 0) return;

    const float length = m_model->GetAnimations()[layer.clipIndex].secondsLength;
    layer.seconds = std::clamp(normalizedTime, 0.0f, 1.0f) * length;

    layer.blendTime = layer.blendSeconds;

    const AnimationAction* action = Definition(layer.action);
    if (action)
    {
        
        layer.finished = !action->loop &&
            normalizedTime >= (std::clamp)(action->AnimationOutTime, 0.0f, 1.0f);
        layer.firedEvent.resize(action->events.size(), false);
        for (size_t i = 0; i < action->events.size(); ++i)
            layer.firedEvent[i] = action->events[i].normalizedTime < normalizedTime;
    }
}

void CharacterAnimationController::Advance(LayerState& layer, AnimationLayer layerId,
    float elapsedTime, bool allowNextAction)
{
    if (layer.fadingOut)
    {
        layer.fadeOutTime += elapsedTime;
        if (layer.fadeOutTime >= layer.fadeOutSeconds) layer = LayerState{};
        return;
    }

    if (layer.clipIndex < 0) return;
    if (layer.playbackRate <= 0.0f) return;

    const AnimationAction* action = Definition(layer.action);
    if (!action) return;

    const float previous = NormalizedTime(layerId);
    
    layer.firedEvent.resize(action->events.size(), false);

    const auto& animation = m_model->GetAnimations()[layer.clipIndex];

    const float outPercent = std::clamp(action->AnimationOutTime, 0.0f, 1.0f);
    const float endTime = animation.secondsLength * outPercent;

    float stepSeconds = elapsedTime * action->speed * layer.playbackRate;
    if (layerId == AnimationLayer::Base &&
        layer.action == locomotionBlend.ActionName &&
        locomotionBlend.OtherClipIndex >= 0 && action->loop)
    {
        const float runLength = endTime;  // RunLoop uses the entire clip.
        const float dashLength =
            m_model->GetAnimations()[locomotionBlend.OtherClipIndex].secondsLength;
        if (runLength > 0.0001f && dashLength > 0.0001f)
        {
            const float runGaits = static_cast<float>(locomotionBlend.RunCycleCount);
            const float runGaitHz = action->speed * runGaits / runLength;
            const float dashGaitHz = locomotionBlend.OtherPlaybackSpeed / dashLength;
            const float w = std::clamp(locomotionBlend.BlendWeight, 0.0f, 1.0f);
            const float gaitHz = runGaitHz + (dashGaitHz - runGaitHz) * w;
            stepSeconds = elapsedTime * layer.playbackRate *
                (runLength / runGaits) * gaitHz;
        }
    }
    layer.seconds += stepSeconds;
    layer.blendTime += elapsedTime;

    bool wrapped = false;

    if (endTime > 0.0f && layer.seconds >= endTime)
    {
        if (action->loop)
        {
            // Loop
            layer.seconds = std::fmod(layer.seconds, endTime);
            std::fill(layer.firedEvent.begin(), layer.firedEvent.end(), false);
            wrapped = true;
        }
        else
        {
            // 非 Loop の場合は最後のフレームで停止
            layer.seconds = endTime;
            layer.finished = true;
        }
    }

    const float now = NormalizedTime(layerId);
    for (size_t i = 0; i < action->events.size(); ++i)
    {
        if (!layer.firedEvent[i] &&
            (wrapped ? (action->events[i].normalizedTime >= previous ||
                    action->events[i].normalizedTime <= now)
                : (previous <= action->events[i].normalizedTime &&
                    now >= action->events[i].normalizedTime)))
        {
            layer.firedEvent[i] = true;
            m_eventsThisFrame.push_back(action->events[i]);
        }
    }
    
    std::stable_sort(m_eventsThisFrame.begin(), m_eventsThisFrame.end(),
        [](const AnimationEvent& a, const AnimationEvent& b)
        { return a.normalizedTime < b.normalizedTime; });
    
    if (allowNextAction && layer.finished && !action->nextAction.empty())
        Play(action->nextAction, layerId, true);
}

void CharacterAnimationController::Sample(const LayerState& layer, std::vector<Model::NodePose>& out) const
{
    if (layer.clipIndex < 0) { out = m_bindPose; return; }
    m_model->ComputeAnimation(layer.clipIndex, layer.seconds, out);
    if (layer.blendSeconds > 0.0f && layer.fromPose.size() == out.size())
    {
        const float t = std::clamp(layer.blendTime / layer.blendSeconds, 0.0f, 1.0f);
        for (size_t i = 0; i < out.size(); ++i) out[i] = Blend(layer.fromPose[i], out[i], t);
    }
}

void CharacterAnimationController::Apply(const DirectX::XMFLOAT4X4& characterWorld)
{
    ApplyBase();
    ApplyUpperBody();
    ApplyAdditive();
    ApplyRootMotion();

    m_model->SetNodePoses(m_finalPose);
    m_model->UpdateTransform(characterWorld);
}

void CharacterAnimationController::ApplyBase()
{
    if (sequenceData.Active)
        SampleSequence(m_basePose);
    else if (locomotionBlend.OtherClipIndex >= 0 && m_base.action == locomotionBlend.ActionName)
        SampleLocomotionBlend(m_basePose);
    else
        Sample(m_base, m_basePose);
    m_finalPose = m_basePose;
}

void CharacterAnimationController::ApplyUpperBody()
{
    if (m_upper.fadingOut)
    {
        const float t = std::clamp(m_upper.fadeOutTime / m_upper.fadeOutSeconds,0.0f,1.0f);

        if (m_upper.fadeOutPose.size() == m_finalPose.size())
        {
            for (size_t i = 0; i < m_finalPose.size(); ++i)
            {
                m_finalPose[i] = Blend(m_upper.fadeOutPose[i], m_basePose[i], t);
            }
        }
        return;
    }

    if (m_upper.clipIndex < 0) return;

    Sample(m_upper, m_upperPose);

    for (const auto& [node, weight] : m_upperMask)
    {
        if (node < 0 || node >= static_cast<int>(m_finalPose.size()))
            continue;

        m_finalPose[node] = Blend(m_basePose[node], m_upperPose[node], weight);
    }
}

void CharacterAnimationController::ApplyAdditive()
{
    if (m_additive.clipIndex < 0 || m_additive.finished || m_additiveWeight <= 0.0f)
    {
        if (m_additive.finished || m_additiveWeight <= 0.0f)
        {
            m_additive = {}; m_additiveWeight = 0.0f;
        }
        return;
    }

    const AnimationAction* action = Definition(m_additive.action);

    if (!action) return;

    Sample(m_additive, m_additivePose);

    const AdditiveAction& settings = action->additive;
    const float progress = NormalizedTime(AnimationLayer::Additive);

    float fadeWeight = 1.0f;

    if (progress < settings.blendInPercent)
    {
        fadeWeight = progress / settings.blendInPercent;
    }
    else if (progress > settings.blendOutPercent)
    {
        fadeWeight =(1.0f - progress) /(1.0f - settings.blendOutPercent);
    }

    fadeWeight = std::clamp(fadeWeight, 0.0f, 1.0f);

    // SmoothStep
    fadeWeight = fadeWeight * fadeWeight * (3.0f - 2.0f * fadeWeight);

    const float weight = std::clamp(m_additiveWeight * fadeWeight, 0.0f, 1.0f);

    for (size_t i = 0; i < m_finalPose.size(); ++i)
    {
        float boneWeight = 1.0f;

        if (!m_additiveMask.empty())
        {
            auto it = m_additiveMask.find(static_cast<int>(i));
            boneWeight = it != m_additiveMask.end() ? it->second : 0.0f;
        }

        const float finalWeight = weight * boneWeight;
        if (finalWeight <= 0.0001f) continue;

        ApplyAdditiveBone(i, finalWeight, settings.posScale);
    }
}

void CharacterAnimationController::ApplyAdditiveBone(size_t index, float weight, float posScale)
{
    DirectX::XMVECTOR qBind = DirectX::XMLoadFloat4(&m_bindPose[index].rotation);
    DirectX::XMVECTOR qAdd = DirectX::XMLoadFloat4(&m_additivePose[index].rotation);
    DirectX::XMVECTOR qBase = DirectX::XMLoadFloat4(&m_finalPose[index].rotation);

    DirectX::XMVECTOR qDelta = DirectX::XMQuaternionMultiply(qAdd, DirectX::XMQuaternionInverse(qBind));
    qDelta = DirectX::XMQuaternionNormalize(qDelta);

    DirectX::XMVECTOR qWeightedDelta = DirectX::XMQuaternionSlerp(DirectX::XMQuaternionIdentity(), qDelta, weight);
    DirectX::XMVECTOR qFinal = DirectX::XMQuaternionMultiply(qWeightedDelta, qBase);

    DirectX::XMStoreFloat4(&m_finalPose[index].rotation, DirectX::XMQuaternionNormalize(qFinal));

    const DirectX::XMFLOAT3& add = m_additivePose[index].position;
    const DirectX::XMFLOAT3& bind = m_bindPose[index].position;

    m_finalPose[index].position.x += (add.x - bind.x) * weight * posScale;
    m_finalPose[index].position.y += (add.y - bind.y) * weight * posScale;
    m_finalPose[index].position.z += (add.z - bind.z) * weight * posScale;
}


const AnimationAction* CharacterAnimationController::Definition(const std::string& name) const
{
    if (sequenceData.Active && name == m_base.action) return &m_sequenceAction;
    const auto it = m_actions.find(name);
    return it == m_actions.end() ? nullptr : &it->second;
}

AnimationAction* CharacterAnimationController::FindAction(const std::string& actionName)
{
    const auto it = m_actions.find(actionName);
    return it == m_actions.end() ? nullptr : &it->second;
}

bool CharacterAnimationController::FindNodeIndex(const char* nodeName,int& outIndex) const
{
    outIndex = -1;

    if (!m_model || !nodeName)
        return false;

    const auto& nodes = m_model->GetNodes();

    for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
    {
        if (nodes[i].name == nodeName)
        {
            outIndex = i;
            return true;
        }
    }

    return false;
}

AttackID CharacterAnimationController::GetCurrentAttackID() const
{
    const AnimationAction* action = Definition(Layer(AnimationLayer::Base).action);

    if (!action)
        return AttackID::None;

    return action->attackID;
}

bool CharacterAnimationController::GetfootIK(AnimationLayer layer) const
{
    const AnimationAction* action = Definition(Layer(layer).action);
    return action ? action->footIK : false;
}

bool CharacterAnimationController::SetRootMotionSourceNode(const char* nodeName)
{
    m_rootMotion = {};
    return FindNodeIndex(nodeName, m_rootMotionSourceNode);
}

bool CharacterAnimationController::SetRootMotionRootNode(const char* nodeName)
{
    return FindNodeIndex(nodeName, m_rootMotionRootNode);
}

RootMotion CharacterAnimationController::ConsumeRootMotion(AnimationLayer layer)
{
    const RootMotion result = m_rootMotion;
    m_rootMotion.translation = {};
    const AnimationAction* action = Definition(Layer(layer).action);
    if (action)
    {
        m_rootMotion.rootMotionScale = action->rootMotion ? action->rootMotionScale : 0.0f;
    }

    return result;
}


void CharacterAnimationController::ApplyRootMotion()
{
    const AnimationAction* action = Definition(m_base.action);
    if (!action || !action->rootMotion) return;

    if (m_rootMotionRootNode < 0 || m_rootMotionRootNode >= static_cast<int>(m_finalPose.size())) return;

    float weight = 1.0f;
    if (m_base.blendSeconds > 0.0f)
        weight = std::clamp(m_base.blendTime / m_base.blendSeconds, 0.0f, 1.0f);

    m_finalPose[m_rootMotionRootNode].position.x -= m_base.rootMotionVisualOffset.x * weight;
    m_finalPose[m_rootMotionRootNode].position.z -= m_base.rootMotionVisualOffset.z * weight;
}

void CharacterAnimationController::AddRootMotionDelta(const DirectX::XMFLOAT3& delta)
{
    m_rootMotion.translation.x += delta.x;
    m_rootMotion.translation.y += delta.y;
    m_rootMotion.translation.z += delta.z;
}

bool CharacterAnimationController::SampleNodeGlobalPosition(int clipIndex,float seconds,
    int nodeIndex,DirectX::XMFLOAT3& outPosition) const
{

    if (!m_model || clipIndex < 0 || nodeIndex < 0 || 
        nodeIndex >= static_cast<int>(m_bindPose.size()))
    {
        return false;
    }

    // bind pose を基準にし、keyframe がない bone は bind pose を維持する。
    std::vector<Model::NodePose> poses = m_bindPose;
    m_model->ComputeAnimation(clipIndex, seconds, poses);

    const auto& nodes = m_model->GetNodes();

    // 対象の bone から parent を順にたどる。
    std::vector<int> hierarchy;

    for (int index = nodeIndex; index >= 0;)
    {
        hierarchy.push_back(index);
        index = nodes[index].parentIndex;
    }

    DirectX::XMMATRIX global = DirectX::XMMatrixIdentity();

    for (auto it = hierarchy.rbegin(); it != hierarchy.rend(); ++it)
    {
        const Model::NodePose& pose = poses[*it];

        const DirectX::XMMATRIX scale = DirectX::XMMatrixScaling(
            pose.scale.x,pose.scale.y,pose.scale.z);

        const DirectX::XMMATRIX rotation = DirectX::XMMatrixRotationQuaternion(
            DirectX::XMLoadFloat4(&pose.rotation));

        const DirectX::XMMATRIX translation = DirectX::XMMatrixTranslation(
            pose.position.x,pose.position.y,pose.position.z);

        const DirectX::XMMATRIX local = scale * rotation * translation;
        global = local * global;
    }

    DirectX::XMStoreFloat3(&outPosition,
        DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(), global));

    return true;
}

void CharacterAnimationController::ExtractRootMotion(const LayerState& previousLayer,
    LayerState& currentLayer)
{
    if (m_rootMotionSourceNode < 0 || m_rootMotionRootNode < 0)
        return;

    // 現在 / 前の Action の設定を取得
    const AnimationAction* previousAction = Definition(previousLayer.action);
    const AnimationAction* currentAction = Definition(currentLayer.action);

    if (!previousAction || !currentAction)
    {
        currentLayer.rootMotionVisualOffset = {};
        return;
    }

    // 新しい動作の最初のフレーム:
    // 異なる clip の座標をそのまま差し引かない。
    if (previousLayer.clipIndex != currentLayer.clipIndex ||
        previousLayer.action != currentLayer.action)
    {
        currentLayer.rootMotionVisualOffset = {};
        return;
    }

    if (!previousAction->rootMotion || !currentAction->rootMotion)
    {
        currentLayer.rootMotionVisualOffset = {};
        return;
    }

    DirectX::XMFLOAT3 previousPosition;
    DirectX::XMFLOAT3 currentPosition;

    if (!SampleNodeGlobalPosition(previousLayer.clipIndex,previousLayer.seconds,m_rootMotionSourceNode,
        previousPosition) || !SampleNodeGlobalPosition(currentLayer.clipIndex, currentLayer.seconds,m_rootMotionSourceNode, currentPosition))
    {
        return;
    }

    DirectX::XMFLOAT3 delta
    {
        currentPosition.x - previousPosition.x,
        currentPosition.y - previousPosition.y,
        currentPosition.z - previousPosition.z
    };

    const auto& animation = m_model->GetAnimations()[currentLayer.clipIndex];
    const float startTime = animation.secondsLength * std::clamp(currentAction->AnimationInTime,0.0f,1.0f);
    const float endTime = animation.secondsLength * std::clamp(currentAction->AnimationOutTime, 0.0f,1.0f);

    DirectX::XMFLOAT3 startPosition;

    if (!SampleNodeGlobalPosition(currentLayer.clipIndex,startTime, m_rootMotionSourceNode,startPosition))
        return;

    if (currentAction->loop && currentLayer.seconds < previousLayer.seconds)
    {
        DirectX::XMFLOAT3 endPosition;

        if (SampleNodeGlobalPosition(currentLayer.clipIndex,endTime,
            m_rootMotionSourceNode,endPosition))
        {
            delta.x =
                (endPosition.x - previousPosition.x) +
                (currentPosition.x - startPosition.x);

            delta.y =
                (endPosition.y - previousPosition.y) +
                (currentPosition.y - startPosition.y);

            delta.z =
                (endPosition.z - previousPosition.z) +
                (currentPosition.z - startPosition.z);
        }
    }

    AddRootMotionDelta(delta);

    currentLayer.rootMotionVisualOffset =
    {
        currentPosition.x - startPosition.x,
        currentPosition.y - startPosition.y,
        currentPosition.z - startPosition.z
    };
}

void CharacterAnimationController::SetAdditiveMask(const std::vector<const char*>& names, float weight)
{
    if (!m_model) return;
    const auto& nodes = m_model->GetNodes();
    const float w = std::clamp(weight, 0.0f, 1.0f);

    for (const char* name : names)
    {
        for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
        {
            if (nodes[i].name == name)
            {
                m_additiveMask[i] = w;
                break;
            }
        }
    }
}

void CharacterAnimationController::PlayAdditive(const std::string& actionName,float force)
{
    if (Play(actionName, AnimationLayer::Additive, true))
    {
        m_additiveWeight = std::clamp(force,  0.0f, 1.0f);

        m_additive.blendSeconds = 0.0f;
        m_additive.blendTime = 0.0f;
        m_additive.finished = false;
        m_additive.seconds = 0.0f;
        m_additive.fromPose.clear();
    }
}

std::vector<std::string> CharacterAnimationController::GetClipNames() const
{
    std::vector<std::string> names;
    for (const auto& [name, index] : m_clipIndices) names.push_back(name);
    std::sort(names.begin(), names.end());
    return names;
}

float CharacterAnimationController::ClipLength(const std::string& name) const
{
    const auto it = m_clipIndices.find(name);
    return m_model && it != m_clipIndices.end()
        ? m_model->GetAnimations()[it->second].secondsLength : 0.0f;
}

void CharacterAnimationController::ScrubTo(AnimationLayer layerId, float normalizedTime)
{
    
    const LayerState& layer = Layer(layerId);
    const AnimationAction* action = Definition(layer.action);
    if (!m_model || layer.clipIndex < 0 || !action) return;
    const float previous = NormalizedTime(layerId);
    const float now = (std::clamp)(normalizedTime, 0.0f, 1.0f);
    m_scrubEvents.clear();
    m_eventsThisFrame.clear();
    m_rootMotion = {};
    if (now > previous)
        for (const auto& event : action->events)
            if (event.normalizedTime > previous && event.normalizedTime <= now &&
                event.normalizedTime >= action->AnimationInTime &&
                event.normalizedTime <= action->AnimationOutTime &&
                !IsPreviewStateEvent(event) && !IsPreviewGameplayEvent(event))
                m_scrubEvents.push_back(event);
    std::stable_sort(m_scrubEvents.begin(), m_scrubEvents.end(),
        [](const AnimationEvent& a, const AnimationEvent& b)
        { return a.normalizedTime < b.normalizedTime; });
    SetNormalizedTime(layerId, now);
    Layer(layerId).rootMotionVisualOffset = {};
    ++m_previewRevision;
}

void CharacterAnimationController::UpdatePreview(float elapsedTime,
    const DirectX::XMFLOAT4X4& characterWorld)
{
    if (!m_model) return;
    m_eventsThisFrame.clear();
    m_rootMotion.translation = {};
    const AnimationAction* action = Definition(m_base.action);
    if (m_base.playbackRate > 0.0f)
    {
        if (m_base.finished && action && !action->loop && !action->nextAction.empty())
        {
            const std::string next = action->nextAction;
            const float rate = m_base.playbackRate;
            if (Play(next, AnimationLayer::Base, true)) m_base.playbackRate = rate;
        }
        m_deferPreviewNextAction = true;
        if (sequenceData.Active) AdvanceSequence(elapsedTime);
        else Advance(m_base, AnimationLayer::Base, elapsedTime, false);
        Advance(m_upper, AnimationLayer::UpperBody, elapsedTime, false);
        Advance(m_additive, AnimationLayer::Additive, elapsedTime, false);
        m_deferPreviewNextAction = false;
    }
    m_base.rootMotionVisualOffset = {};
    m_rootMotion.rootMotionScale = action->rootMotionScale;
    Apply(characterWorld);
}

bool CharacterAnimationController::IsPreviewStateEvent(const AnimationEvent& event)
{
    return event.name == "TrailOpen" || event.name == "TrailClose" ||
        event.name == "TrackStart" || event.name == "TrackEnd" ||
        event.name == "TrackRecover";
}

bool CharacterAnimationController::IsPreviewGameplayEvent(const AnimationEvent& event)
{
    return event.name == "AttackStart" || event.name == "AttackEnd" ||
        event.name == "HitStart" || event.name == "HitEnd" ||
        event.name == "DamegeOpen" || event.name == "DamegeClose" ||
        event.name == "CounterOpen" || event.name == "CounterClose" ||
        event.name == "ComboOpen" || event.name == "ComboClose" ||
        event.name == "DodgeCancelOpen" || event.name == "DodgeCancelClose" ||
        event.name == "Death";
}

std::vector<AnimationEvent> CharacterAnimationController::PreviewStateEvents() const
{
    std::vector<AnimationEvent> result;
    if (sequenceData.Active) return result;
    const AnimationAction* action = Definition(m_base.action);
    if (!action) return result;
    const float t = NormalizedTime();
    if (t < action->AnimationInTime || t >= action->AnimationOutTime) return result;
    for (const auto& event : action->events)
    {
        if (event.normalizedTime <= t && IsPreviewStateEvent(event))
            result.push_back(event);
    }
    std::stable_sort(result.begin(), result.end(),
        [](const AnimationEvent& a, const AnimationEvent& b)
        { return a.normalizedTime < b.normalizedTime; });
    return result;
}



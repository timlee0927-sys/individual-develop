#pragma once
#include "Character/AttackDatabase.h"
#include "System/Model.h"

#include <DirectXMath.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <filesystem>
#include <fstream>
#include <algorithm>

enum class AnimationLayer 
{ 
    Base, 
    UpperBody,
    Additive 
};

struct AnimationEvent
{
    std::string name;          
    float normalizedTime = 0;  // 0 = 最初の frame、1 = 最後の frame
};

struct ActionLock
{
    bool lockMove = false;
    bool lockTurn = false;
    bool lockAttack = false;
    bool lockDodge = false;
    bool lockJump = false;
    bool lockCounter = false;
};

struct AdditiveAction
{
    std::string actionName;

    float blendInPercent = 0.15f;   // 衝撃時のフェードイン時間の割合
    float blendOutPercent = 0.60f;  // 滑らかに戻るためのフェードアウト時間の割合
    float posScale = 0.4f;          // 骨が大きく振られないようにする変位の影響割合
};

struct AnimationAction
{
    std::string name;          
    std::string clipName;   

    AttackID attackID = AttackID::None;

    bool loop = false;
    bool rootMotion = false;
    float rootMotionScale = 0.5f;
    bool footIK = false;
    float speed = 1.0f;
    float blendInSeconds = 0.1f; // 前の動作とのブレンド時間。0.0f = 即時切り替え
   
    std::string nextAction;
    float AnimationInTime = 0.0f; // アニメーションの再生時間
    float AnimationOutTime = 1.0f; // アニメーションの再生時間
    std::vector<AnimationEvent> events;
    ActionLock actionLock;

    AdditiveAction additive;
    std::string sequenceName;
};

enum class SequenceExitType 
{ 
    AnimationFinished, 
    GameplayFloat 
};

struct AnimationSequenceSegment
{
    std::string name;
    std::string clipName;
    float AnimationInTime = 0.0f;
    float AnimationOutTime = 1.0f;
    bool loop = false;
    float speed = 1.0f;
    float blendInSeconds = 0.1f;
    SequenceExitType exitType = SequenceExitType::AnimationFinished;
    std::string exitParameter;
    float exitThreshold = 0.9f;
    std::string exitFallbackParameter; // Optional OR condition, e.g. KnockbackFinished.
    float exitFallbackThreshold = 1.0f;
};

struct AnimationSequence
{
    std::string name;
    bool loop = false;
    std::vector<AnimationSequenceSegment> segments;
};

struct AnimationSequenceSpan
{
    int clipIndex = -1;
    float startSeconds = 0.0f;
    float endSeconds = 0.0f;
    float clipInSeconds = 0.0f;
    float clipOutSeconds = 0.0f;
    float blendInSeconds = 0.0f; // Effective overlap, limited to avoid triple blends.
};

struct RootMotion
{
    DirectX::XMFLOAT3 translation{ 0.0f, 0.0f, 0.0f };
    float rootMotionScale = 0.5f;
};

class CharacterAnimationController
{
public:
    //Json
    bool SaveAnimationProfile(const std::filesystem::path& filePath) const;

    bool LoadAnimationProfile(const std::filesystem::path& filePath,
        const std::string& defaultAction = "Idle");

    //Action Data
    bool Initialize(Model* model);
    //name、glb clipName、attackID、loop = false、root= false,footIK= false,speed= 1.0f、blend= 0.1f、nextAction,InTime= 0.0f,OutTime= 1.0f,event,actionLock,additive,sequence
    void AddAction(AnimationAction action);
    const AnimationAction* Definition(const std::string& actionName) const;
    AnimationAction* FindAction(const std::string& actionName);
    std::vector<std::string> GetClipNames() const;
    float ClipLength(const std::string& name) const;
    void ClearActions();

    //Animation Control
    bool Play(const std::string& actionName, AnimationLayer layer = AnimationLayer::Base,
        bool forceRestart = false);
    void Stop(AnimationLayer layer);
    void Update(float elapsedTime, const DirectX::XMFLOAT4X4& characterWorld);
    // アニメーションの再生進行度（0～1）を取得し、イベント発生、blend、次の action への遷移を判定する。
    float NormalizedTime(AnimationLayer layer = AnimationLayer::Base) const;
    void SetNormalizedTime(AnimationLayer layerId, float normalizedTime);
    const std::vector<AnimationEvent>& EventsThisFrame() const { return m_eventsThisFrame; }
    const std::string& CurrentAction(AnimationLayer layer = AnimationLayer::Base) const
        {return Layer(layer).action;}
    bool IsPlaying(const std::string& actionName, AnimationLayer layer = AnimationLayer::Base) const
        {return Layer(layer).action == actionName && !Layer(layer).finished;}
    bool IsFinished(AnimationLayer layer = AnimationLayer::Base) const
        {return Layer(layer).finished;}
    void SetPlaybackRate(float rate, AnimationLayer layerId = AnimationLayer::Base)
        {Layer(layerId).playbackRate = rate;}
    float GetPlayBackRate(AnimationLayer layer = AnimationLayer::Base)
        {return Layer(layer).playbackRate;}
    const std::unordered_map<std::string, AnimationAction>& GetActions() const { return m_actions; }
    AttackID GetCurrentAttackID() const;

    //LocomotionBlend
    bool ConfigureLocomotionBlend(const std::string& actionName,
        const std::string& otherClipName);
    void SetLocomotionBlendTarget(float target, bool snap = false);
    float GetLocomotionBlendWeight() const { return locomotionBlend.BlendWeight; }
    float GetLocomotionBlendTarget() const { return locomotionBlend.BlendTarget; }
    void SetLocomotionPhaseOffset(float phase)
        {locomotionBlend.OtherPhaseOffset = std::clamp(phase, 0.0f, 1.0f);}
    float GetLocomotionPhaseOffset() const { return locomotionBlend.OtherPhaseOffset; }
    void SetLocomotionRunCycleCount(int count) 
        { locomotionBlend.RunCycleCount = std::clamp(count, 1, 6); }
    int GetLocomotionRunCycleCount() const { return locomotionBlend.RunCycleCount; }

    //Sequence
    bool AddSequence(AnimationSequence sequence);
    bool RemoveSequence(const std::string& name);
    AnimationSequence* FindSequence(const std::string& name);
    const std::unordered_map<std::string, AnimationSequence>& GetSequences() const { return m_Sequences; }
    bool BuildSequenceTimeline(const AnimationSequence& sequence,
        std::vector<AnimationSequenceSpan>& spans, std::string* error = nullptr) const;
    bool PlaySequence(const std::string& name, bool allowLoop = true, bool evaluateConditions = true);
    void SetGameplayFloat(const std::string& name, float value);
    bool TryGetGameplayFloat(const std::string& name, float& value) const;
    bool SequenceUsesConditions() const { return sequenceData.UsesConditions; }
    bool SequenceWaitingForCondition() const;
    bool IsSequenceActive() const { return sequenceData.Active; }
    const std::string& CurrentSequence() const { return m_activeSequence.name; }
    float SequenceTime() const { return sequenceData.Time; }
    float SequenceDuration() const;
    int SequenceSegmentIndex() const { return sequenceData.Segment; }
    void SeekSequence(float seconds);

    //Additive
    void PlayAdditive(const std::string& actionName, float force);
    void SetAdditiveMask(const std::vector<const char*>& nodeNames, float weight = 1.0f); // この bone 自体がどれだけ動くか

    //Root motion
    bool SetRootMotionSourceNode(const char* nodeName);
    bool SetRootMotionRootNode(const char* nodeName);
    RootMotion ConsumeRootMotion(AnimationLayer layer = AnimationLayer::Base);  // このフレームに蓄積した local-space の移動量を取得してクリアする

    //Editor Preview
    void UpdatePreview(float elapsedTime, const DirectX::XMFLOAT4X4& characterWorld);
    size_t PreviewRevision() const { return m_previewRevision; }
    static bool IsPreviewStateEvent(const AnimationEvent& event);
    static bool IsPreviewGameplayEvent(const AnimationEvent& event);
    std::vector<AnimationEvent> PreviewStateEvents() const;
    bool GetfootIK(AnimationLayer layer = AnimationLayer::Base) const;
    void ScrubTo(AnimationLayer layerId, float normalizedTime);
    const std::vector<AnimationEvent>& ScrubEvents() const { return m_scrubEvents; }
    void ClearScrubEvents() { m_scrubEvents.clear(); }

private:
    struct LayerState
    {
        std::string action;
        int clipIndex = -1;

        float seconds = 0.0f;

        bool finished = false;

        float blendSeconds = 0.0f;
        float blendTime = 0.0f;

        float playbackRate = 1.0f;

        std::vector<bool> firedEvent;
        std::vector<Model::NodePose> fromPose;

        bool fadingOut = false;
        float fadeOutSeconds = 0.0f;
        float fadeOutTime = 0.0f;
        std::vector<Model::NodePose> fadeOutPose;

        DirectX::XMFLOAT3 rootMotionVisualOffset{ 0.0f, 0.0f, 0.0f };
    };
    LayerState m_base;
    LayerState m_upper;
    LayerState m_additive;

    Model* m_model = nullptr;
    std::unordered_map<std::string, int> m_clipIndices;
    std::unordered_map<std::string, AnimationAction> m_actions;
    std::unordered_map<std::string, AnimationSequence> m_Sequences;
    AnimationSequence m_activeSequence;
    AnimationAction m_sequenceAction;
    std::vector<AnimationEvent> m_eventsThisFrame;
    std::vector<AnimationEvent> m_scrubEvents;

    std::unordered_map<int, float> m_upperMask;
    std::unordered_map<int, float> m_additiveMask;

    std::vector<Model::NodePose> m_bindPose, m_basePose, m_upperPose, m_finalPose;
    std::vector<Model::NodePose> m_additivePose;

    struct SequenceData
    {
        bool Active = false;
        float Time = 0.0f;
        int Segment = -1;
        std::vector<Model::NodePose> EntryPose;
        std::vector<AnimationSequenceSpan> Spans;
        std::unordered_map<std::string, float> gameplayFloats;
        bool UsesConditions = false;
        float segmentLocalTime = 0.0f;
        int transitionFromSegment = -1;
        float transitionFromLocalTime = 0.0f;
        float transitionBlendSeconds = 0.0f;
    }sequenceData;
    

    struct LocomotionBlendState
    {
        std::string ActionName;
        int OtherClipIndex = -1;
        float BlendWeight = 0.0f;
        float BlendTarget = 0.0f;
        float OtherPlaybackSpeed = 1.0f;
        float OtherPhaseOffset = 0.0f;
        int RunCycleCount = 3; // DIAGNOSTIC DEFAULT; verify actual strides in Jog_Fwd_66.
        float BlendInResponse = 0.10f;
        float BlendOutResponse = 0.16f;
        std::vector<Model::NodePose> OtherPose;
    }locomotionBlend;

    size_t m_previewRevision = 0;
    bool m_deferPreviewNextAction = false;

    RootMotion m_rootMotion;
    int m_rootMotionSourceNode = -1; // 例: pelvis は移動量の計測だけを担当
    int m_rootMotionRootNode = -1;   // 例: Root は移動量の相殺だけを担当

    float m_additiveWeight = 0.0f;

private:
    LayerState& Layer(AnimationLayer layer) 
    {
        if (layer == AnimationLayer::Base) return m_base;
        if (layer == AnimationLayer::UpperBody) return m_upper;
        return m_additive;
    }

    const LayerState& Layer(AnimationLayer layer) const
    {
        if (layer == AnimationLayer::Base) return m_base;
        if (layer == AnimationLayer::UpperBody) return m_upper;
        return m_additive;
    }

    // アニメーション時間 + event + loop + nextAction を進める
    void Advance(LayerState& layer, AnimationLayer layerId, float elapsedTime,
        bool allowNextAction = true);
    void Sample(const LayerState& layer, std::vector<Model::NodePose>& out) const;
    void Apply(const DirectX::XMFLOAT4X4& characterWorld);
    void ApplyBase();
    void ApplyUpperBody();

    void ApplyAdditive();
    void ApplyAdditiveBone(size_t index,float weight,float posScale);

    void SampleLocomotionBlend(std::vector<Model::NodePose>& out);
    void AdvanceLocomotionBlend(float elapsedTime);

    //Sequence
    void AdvanceSequence(float elapsedTime);
    void UpdateSequenceCursor();
    void SampleSequence(std::vector<Model::NodePose>& out) const;
    bool SequenceConditionMet(const AnimationSequenceSegment& segment) const;
    void AdvanceConditionalSequence(float elapsedTime);
    void UpdateConditionalCursor();
    void EnterConditionalSegment(int index);
    void FinishSequence();
    void SampleConditionalSequence(std::vector<Model::NodePose>& out) const;
    float GetConditionalClipSeconds(int index, float localTime) const;

    //Root Motion
    void ApplyRootMotion();
    bool FindNodeIndex(const char* nodeName, int& outIndex) const;
    bool SampleNodeGlobalPosition(int clipIndex,float seconds,int nodeIndex,
        DirectX::XMFLOAT3& outPosition) const;
    void ExtractRootMotion(const LayerState& previousLayer,LayerState& currentLayer);
    void AddRootMotionDelta(const DirectX::XMFLOAT3& delta);
    
};

inline Model::NodePose Blend(const Model::NodePose& a, const Model::NodePose& b, float t)
{
    Model::NodePose pose;
    auto Lerp3 = [](const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b, float t) {
        return DirectX::XMFLOAT3(
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t);
        };
    pose.position = Lerp3(a.position, b.position, t);
    pose.scale = Lerp3(a.scale, b.scale, t);
    DirectX::XMStoreFloat4(&pose.rotation, DirectX::XMQuaternionSlerp(
        DirectX::XMLoadFloat4(&a.rotation), DirectX::XMLoadFloat4(&b.rotation), t));
    return pose;
}
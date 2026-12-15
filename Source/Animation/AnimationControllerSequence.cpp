#include "AnimationController.h"

bool CharacterAnimationController::AddSequence(AnimationSequence sequence)
{
    if (sequence.name.empty() || m_actions.find(sequence.name) != m_actions.end()) return false;
    const std::string name = sequence.name;
    m_Sequences[name] = std::move(sequence);
    return true;
}

bool CharacterAnimationController::RemoveSequence(const std::string& name)
{
    if (sequenceData.Active && m_activeSequence.name == name) Stop(AnimationLayer::Base);
    return m_Sequences.erase(name) > 0;
}

AnimationSequence* CharacterAnimationController::FindSequence(const std::string& name)
{
    const auto it = m_Sequences.find(name);
    return it == m_Sequences.end() ? nullptr : &it->second;
}

bool CharacterAnimationController::BuildSequenceTimeline(const AnimationSequence& sequence,
    std::vector<AnimationSequenceSpan>& spans, std::string* error) const
{
    spans.clear();
    if (error) error->clear();
    auto fail = [&](const std::string& message)
        {
            spans.clear();
            if (error) *error = message;
            return false;
        };
    if (sequence.segments.empty())
        return fail("Please add a segment.");

    for (size_t i = 0; i < sequence.segments.size(); ++i)
    {
        const auto& segment = sequence.segments[i];
        const auto found = m_clipIndices.find(segment.clipName);
        if (found == m_clipIndices.end())
            return fail("Invalid GLB clip: " + segment.clipName);
        if (segment.speed <= 0.0f)
            return fail("Invalid segment speed: " + segment.name);

        const float length = ClipLength(segment.clipName);
        AnimationSequenceSpan span;
        span.clipIndex = found->second;
        span.clipInSeconds = length * segment.AnimationInTime;
        span.clipOutSeconds = length * segment.AnimationOutTime;
        const float duration = (span.clipOutSeconds - span.clipInSeconds) / segment.speed;

        float available = duration;
        if (i > 0)
        {
            const auto& previous = spans.back();
            available = (std::min)(available, (std::max)(0.0f,
                previous.endSeconds - previous.startSeconds - previous.blendInSeconds));
        }
        span.blendInSeconds = (std::min)(segment.blendInSeconds, available);
        span.startSeconds = i == 0 ? 0.0f : spans.back().endSeconds - span.blendInSeconds;
        span.endSeconds = span.startSeconds + duration;

        spans.push_back(span);
    }
    return true;
}

bool CharacterAnimationController::PlaySequence(const std::string& name, bool allowLoop, bool evaluateConditions)
{
    const auto found = m_Sequences.find(name);
    if (found == m_Sequences.end()) return false;

    std::vector<AnimationSequenceSpan> spans;
    if (!BuildSequenceTimeline(found->second, spans)) return false;

    sequenceData.EntryPose = m_finalPose.empty() ? m_bindPose : m_finalPose;

    ++m_previewRevision;
    m_scrubEvents.clear();
    m_activeSequence = found->second;
    m_activeSequence.loop = m_activeSequence.loop && allowLoop;
    sequenceData.Spans = std::move(spans);
    sequenceData.UsesConditions = evaluateConditions && std::any_of(m_activeSequence.segments.begin(),
        m_activeSequence.segments.end(), [](const AnimationSequenceSegment& segment)
        { return segment.exitType == SequenceExitType::GameplayFloat; });
    sequenceData.segmentLocalTime = 0.0f;
    sequenceData.transitionFromSegment = -1;
    sequenceData.transitionFromLocalTime = 0.0f;
    sequenceData.transitionBlendSeconds = sequenceData.Spans.front().blendInSeconds;
    sequenceData.Time = 0.0f;
    sequenceData.Active = true;
    m_base = LayerState{};
    m_base.action = name;
    m_sequenceAction = AnimationAction{};
    m_sequenceAction.name = name;
    m_sequenceAction.actionLock = { true, true, true, true, true };
    m_rootMotion = {};
    m_eventsThisFrame.clear();
    m_scrubEvents.clear();
    UpdateSequenceCursor();
    return true;
}

float CharacterAnimationController::SequenceDuration() const
{
    return sequenceData.Spans.empty() ? 0.0f : sequenceData.Spans.back().endSeconds;
}

void CharacterAnimationController::UpdateSequenceCursor()
{
    if (!sequenceData.Active || sequenceData.Spans.empty()) return;
    sequenceData.Segment = 0;
    for (size_t i = 1; i < sequenceData.Spans.size(); ++i)
    {
        if (sequenceData.Time < sequenceData.Spans[i].startSeconds) break;
        sequenceData.Segment = static_cast<int>(i);
    }
    const auto& segment = m_activeSequence.segments[sequenceData.Segment];
    const auto& span = sequenceData.Spans[sequenceData.Segment];
    m_base.clipIndex = span.clipIndex;
    m_base.seconds = std::clamp(span.clipInSeconds +
        (sequenceData.Time - span.startSeconds) * segment.speed, span.clipInSeconds, span.clipOutSeconds);
    m_sequenceAction.clipName = segment.clipName;
}

void CharacterAnimationController::AdvanceSequence(float elapsedTime)
{
    if (m_base.playbackRate <= 0.0f || m_base.finished) return;
    if (sequenceData.UsesConditions)
    {
        AdvanceConditionalSequence(elapsedTime);
        return;
    }
    const float duration = SequenceDuration();
    const float next = sequenceData.Time + elapsedTime * m_base.playbackRate;

    if (m_activeSequence.loop && next >= duration)
        sequenceData.Time = std::fmod(next, duration);
    else
    {
        sequenceData.Time = (std::min)(next, duration);
        m_base.finished = next >= duration;
    }
    UpdateSequenceCursor();
    if (m_base.finished) FinishSequence();
}

void CharacterAnimationController::SeekSequence(float seconds)
{
    if (!sequenceData.Active) return;

    ++m_previewRevision;
    sequenceData.Time = std::clamp(seconds, 0.0f, SequenceDuration());
    m_base.finished = sequenceData.Time >= SequenceDuration();
    m_rootMotion = {};
    m_eventsThisFrame.clear();
    m_scrubEvents.clear();
    UpdateSequenceCursor();
    if (sequenceData.UsesConditions)
    {
        sequenceData.segmentLocalTime = sequenceData.Time - sequenceData.Spans[sequenceData.Segment].startSeconds;
        sequenceData.transitionBlendSeconds = sequenceData.Spans[sequenceData.Segment].blendInSeconds;
        sequenceData.transitionFromSegment = sequenceData.Segment - 1;
        sequenceData.transitionFromLocalTime = sequenceData.Segment > 0
            ? sequenceData.Spans[sequenceData.Segment].startSeconds - sequenceData.Spans[sequenceData.Segment - 1].startSeconds : 0.0f;
        UpdateConditionalCursor();
    }
}

void CharacterAnimationController::SampleSequence(std::vector<Model::NodePose>& out) const
{
    if (sequenceData.Segment < 0)
    {
        out = m_bindPose;
        return;
    }
    if (sequenceData.UsesConditions) { SampleConditionalSequence(out); return; }
    auto sample = [&](int index, std::vector<Model::NodePose>& pose)
        {
            const auto& segment = m_activeSequence.segments[index];
            const auto& span = sequenceData.Spans[index];
            const float seconds = std::clamp(span.clipInSeconds +
                (sequenceData.Time - span.startSeconds) * segment.speed, span.clipInSeconds, span.clipOutSeconds);
            pose = m_bindPose;
            m_model->ComputeAnimation(span.clipIndex, seconds, pose);
        };
    sample(sequenceData.Segment, out);
    const auto& span = sequenceData.Spans[sequenceData.Segment];
    if (span.blendInSeconds <= 0.0f || sequenceData.Time >= span.startSeconds + span.blendInSeconds)
        return;
    std::vector<Model::NodePose> previous;
    if (sequenceData.Segment > 0) sample(sequenceData.Segment - 1, previous);
    else previous = sequenceData.EntryPose;
    float weight = std::clamp((sequenceData.Time - span.startSeconds) / span.blendInSeconds, 0.0f, 1.0f);
    weight = weight * weight * (3.0f - 2.0f * weight);
    if (previous.size() == out.size())
        for (size_t node = 0; node < out.size(); ++node)
            out[node] = Blend(previous[node], out[node], weight);
}


void CharacterAnimationController::SetGameplayFloat(const std::string& name, float value)
{
    if (!name.empty()) sequenceData.gameplayFloats[name] = value;
}

bool CharacterAnimationController::TryGetGameplayFloat(const std::string& name, float& value) const
{
    const auto it = sequenceData.gameplayFloats.find(name);
    if (it == sequenceData.gameplayFloats.end()) return false;
    value = it->second;
    return true;
}

bool CharacterAnimationController::SequenceConditionMet(const AnimationSequenceSegment& segment) const
{
    auto atLeast = [&](const std::string& parameter, float threshold)
        {
            float value = 0.0f;
            return !parameter.empty() && TryGetGameplayFloat(parameter, value) && value + 0.000001f >= threshold;
        };
    return atLeast(segment.exitParameter, segment.exitThreshold) ||
        atLeast(segment.exitFallbackParameter, segment.exitFallbackThreshold);
}

bool CharacterAnimationController::SequenceWaitingForCondition() const
{
    return sequenceData.Active && sequenceData.UsesConditions && sequenceData.Segment >= 0 &&
        !m_base.finished &&
        m_activeSequence.segments[sequenceData.Segment].exitType == SequenceExitType::GameplayFloat &&
        !SequenceConditionMet(m_activeSequence.segments[sequenceData.Segment]);
}

void CharacterAnimationController::UpdateConditionalCursor()
{
    const auto& segment = m_activeSequence.segments[sequenceData.Segment];
    const auto& span = sequenceData.Spans[sequenceData.Segment];
    m_base.clipIndex = span.clipIndex;
    m_base.seconds = GetConditionalClipSeconds(sequenceData.Segment, sequenceData.segmentLocalTime);
    sequenceData.Time = span.startSeconds + (std::min)(sequenceData.segmentLocalTime,
        span.endSeconds - span.startSeconds);
    m_sequenceAction.clipName = segment.clipName;
}

void CharacterAnimationController::EnterConditionalSegment(int index)
{
    sequenceData.transitionFromSegment = sequenceData.Segment;
    sequenceData.transitionFromLocalTime = sequenceData.segmentLocalTime;
    sequenceData.Segment = index;
    sequenceData.segmentLocalTime = 0.0f;
    sequenceData.transitionBlendSeconds = sequenceData.Spans[index].blendInSeconds;
    UpdateConditionalCursor();
}

void CharacterAnimationController::FinishSequence()
{
    if (!m_deferPreviewNextAction && !m_sequenceAction.nextAction.empty())
    {
        const std::string nextAction = m_sequenceAction.nextAction;
        Play(nextAction, AnimationLayer::Base, true);
    }
}

void CharacterAnimationController::AdvanceConditionalSequence(float elapsedTime)
{
    float remaining = elapsedTime * m_base.playbackRate;
    const size_t maxTransitions = m_activeSequence.segments.size() + 1;
    for (size_t transitions = 0; transitions < maxTransitions; ++transitions)
    {
        const auto& segment = m_activeSequence.segments[sequenceData.Segment];
        const auto& span = sequenceData.Spans[sequenceData.Segment];
        const float duration = span.endSeconds - span.startSeconds;
        const bool last = sequenceData.Segment + 1 == static_cast<int>(sequenceData.Spans.size());
        if (segment.exitType == SequenceExitType::GameplayFloat && !SequenceConditionMet(segment))
        {
            if (segment.loop)
            {
                // duration で制限せず、時間を加算し続ける
                sequenceData.segmentLocalTime += remaining;
            }
            else
            {
                // 再生終了後は最後の位置で停止
                sequenceData.segmentLocalTime = (std::min)(duration, sequenceData.segmentLocalTime + remaining);
            }
            UpdateConditionalCursor();
            return;
        }
        float exitAt = sequenceData.transitionBlendSeconds;
        if (segment.exitType == SequenceExitType::AnimationFinished)
        {
            const float nextBlend = last ? 0.0f : sequenceData.Spans[sequenceData.Segment + 1].blendInSeconds;
            exitAt = (std::max)(sequenceData.transitionBlendSeconds, duration - nextBlend);
        }
        const float needed = (std::max)(0.0f, exitAt - sequenceData.segmentLocalTime);
        const float step = (std::min)(remaining, needed);
        sequenceData.segmentLocalTime += step;
        remaining -= step;
        UpdateConditionalCursor();
        if (sequenceData.segmentLocalTime + 0.000001f < exitAt) return;
        if (last)
        {
            if (m_activeSequence.loop)
            {
                EnterConditionalSegment(0);
                return;
            }
            m_base.finished = true;
            FinishSequence();
            return;
        }
        EnterConditionalSegment(sequenceData.Segment + 1);
        if (remaining <= 0.0f) return;
    }
}

void CharacterAnimationController::SampleConditionalSequence(std::vector<Model::NodePose>& out) const
{
    auto sample = [&](int index, float localTime, std::vector<Model::NodePose>& pose)
        {
            const auto& span = sequenceData.Spans[index];
            const float seconds = GetConditionalClipSeconds(index, localTime);
            pose = m_bindPose;
            m_model->ComputeAnimation(span.clipIndex, seconds, pose);
        };
    sample(sequenceData.Segment, sequenceData.segmentLocalTime, out);
    if (sequenceData.transitionBlendSeconds <= 0.0f || sequenceData.segmentLocalTime >= sequenceData.transitionBlendSeconds) return;

    std::vector<Model::NodePose> from;
    if (sequenceData.transitionFromSegment >= 0)
    {
        const auto& previous =
            m_activeSequence.segments[sequenceData.transitionFromSegment];

        const float fromTime = previous.loop
            ? sequenceData.transitionFromLocalTime
            : sequenceData.transitionFromLocalTime + sequenceData.segmentLocalTime;

        sample(sequenceData.transitionFromSegment, fromTime, from);
    }
    else
        from = sequenceData.EntryPose;

    float weight = std::clamp(sequenceData.segmentLocalTime / sequenceData.transitionBlendSeconds, 0.0f, 1.0f);
    weight = weight * weight * (3.0f - 2.0f * weight);
    if (from.size() == out.size())
    {
        for (size_t i = 0; i < out.size(); ++i)
        {
            out[i] = Blend(from[i], out[i], weight);
        }
    }
}

float CharacterAnimationController::GetConditionalClipSeconds(int index, float localTime) const
{
    const auto& segment = m_activeSequence.segments[index];
    const auto& span = sequenceData.Spans[index];

    const float clipDuration =
        span.clipOutSeconds - span.clipInSeconds;

    float clipTime = localTime * segment.speed;

    if (segment.loop && segment.exitType == SequenceExitType::GameplayFloat && clipDuration > 0.0f)
    {
        clipTime = std::fmod(clipTime, clipDuration);
    }

    return std::clamp(span.clipInSeconds + clipTime, span.clipInSeconds, span.clipOutSeconds);
}
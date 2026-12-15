#include "AnimationEditor.h"
#include "AnimationController.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <imgui.h>
#include <vector>
#include <magic_enum.hpp>

namespace
{
    constexpr size_t TextCapacity = 128;

    void CopyToBuffer(char(&buffer)[TextCapacity], const std::string& value)
    {
        std::snprintf(buffer, sizeof(buffer), "%s", value.c_str());
    }

    bool EditString(const char* label, std::string& value)
    {
        char buffer[TextCapacity];
        CopyToBuffer(buffer, value);
        if (!ImGui::InputText(label, buffer, sizeof(buffer))) return false;
        value = buffer;
        return true;
    }

    std::vector<std::string> SortedActionNames(const CharacterAnimationController& animation)
    {
        std::vector<std::string> names;
        for (const auto& [name, action] : animation.GetActions()) names.push_back(name);
        std::sort(names.begin(), names.end());
        return names;
    }
}

void AnimationEditor::Draw(CharacterAnimationController& animation,
    const std::filesystem::path& profilePath, bool* open)
{
    if (open && !*open)
    {
        StopPreview();
        return;
    }
    ImGui::SetNextWindowBgAlpha(0.2f);
    const char* title = m_target == Target::Player ? "Player Editor" : "Boss Editor";
    if (!ImGui::Begin(title, open))
    {
        ImGui::End();
        return;
    }
    ImGui::TextDisabled("%s", m_target == Target::Player ? "Player animation" : "Boss animation");

    // ---------------- Toolbar ----------------
    std::string& Result = m_result;
    if (ImGui::Button("Save"))
    {
        Result = animation.SaveAnimationProfile(profilePath) ? "Saved" : "Save failed";
    }

    ImGui::SameLine();
    if (ImGui::Button("Reload"))
    {
        const bool loaded = animation.LoadAnimationProfile(profilePath);
        m_selectedAction.clear();
        m_previewMode = false;
        m_previewAnimation = nullptr;
        Result = loaded ? "Loaded" : "Load failed";
        m_selectedSequence.clear();
        m_previewStopTime = -1.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button("Default"))
    {
        m_target == Target::Player ?
            m_playerAnim.Configure(animation) : m_bossAnim.Configure(animation);
        Result = "Reset";
    }

    ImGui::SameLine();
    ImGui::Checkbox("Auto preview", &m_autoPreview);
    ImGui::TextUnformatted(Result.c_str());
    ImGui::TextDisabled("%s", profilePath.string().c_str());
    ImGui::Separator();

    if (ImGui::RadioButton("Actions", !m_editSequences)) m_editSequences = false;
    ImGui::SameLine();
    if (ImGui::RadioButton("Sequences", m_editSequences)) m_editSequences = true;
    ImGui::Separator();
    if (m_editSequences)
    {
        DrawSequenceEditor(animation);
        ImGui::End();
        return;
    }

    if (m_previewAnimation == &animation && animation.IsSequenceActive())
    {
        ImGui::Text("Sequence preview: %s", animation.CurrentSequence().c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Stop sequence"))
        {
            animation.Stop(AnimationLayer::Base);
            m_previewMode = false;
            m_previewAnimation = nullptr;
        }
    }

    // ---------------- Left: action list ----------------
    ImGui::BeginChild("ActionList", ImVec2(220, 0), true);
    ImGui::TextUnformatted("Actions");
    ImGui::Separator();
    bool changed = false;
    const std::vector<std::string> names = SortedActionNames(animation);
    for (const std::string& name : names)
    {
        const bool selected = m_selectedAction == name;
        if (ImGui::Selectable(name.c_str(), selected))
        {
            m_selectedAction = name;
            changed = true;
        }
    }

    ImGui::Separator();
    ImGui::InputText("New action", m_newActionName, sizeof(m_newActionName));
    if (ImGui::Button("Add action") && m_newActionName[0] != '\0' && !animation.FindAction(m_newActionName) && !animation.FindSequence(m_newActionName))
    {
        AnimationAction action;
        action.name = m_newActionName;
        action.clipName = "Idle50"; // choose the correct clip in the inspector
        action.loop = false;
        action.rootMotion = false;
        animation.AddAction(std::move(action));
        m_selectedAction = m_newActionName;
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // ---------------- Right: selected action inspector ----------------
    ImGui::BeginChild("ActionInspector", ImVec2(0, 0), true);
    AnimationAction* action = animation.FindAction(m_selectedAction);
    if (!action)
    {
        ImGui::TextDisabled("Select an action on the left.");
        ImGui::EndChild();
        ImGui::End();
        return;
    }


    ImGui::Text("Action: %s", action->name.c_str());
    if (ImGui::BeginCombo("Sequence override",
        action->sequenceName.empty() ? "<Use GLB clip>" : action->sequenceName.c_str()))
    {
        if (ImGui::Selectable("<Use GLB clip>", action->sequenceName.empty()))
        {
            action->sequenceName.clear(); changed = true;
        }
        std::vector<std::string> sequenceNames;
        for (const auto& [name, sequence] : animation.GetSequences()) sequenceNames.push_back(name);
        std::sort(sequenceNames.begin(), sequenceNames.end());
        for (const auto& name : sequenceNames)
            if (ImGui::Selectable(name.c_str(), action->sequenceName == name))
            {
                action->sequenceName = name; changed = true;
            }
        ImGui::EndCombo();
    }
    if (!action->sequenceName.empty())
    {
        ImGui::TextWrapped("Gameplay Play(%s) uses sequence %s. Next action runs when the sequence finishes.",
            action->name.c_str(), action->sequenceName.c_str());
        if (!animation.FindSequence(action->sequenceName))
            ImGui::TextWrapped("Missing sequence. Select an existing sequence or Use GLB clip.");
        ImGui::TextDisabled("Edit segment timing in Sequences; the clip settings below are kept for single-clip playback.");
    }
    changed |= EditString("GLB clip name", action->clipName);
    changed |= ImGui::Checkbox("Loop", &action->loop);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("FootIK", &action->footIK);

    ImGui::SameLine();
    changed |= ImGui::Checkbox("Root Motion", &action->rootMotion);
    if (action->rootMotion)
    {
        changed |= ImGui::DragFloat("rootMotionScale", &action->rootMotionScale, 0.01f, 0.01f, 1.0f, "%.2f");
    }
    changed |= ImGui::DragFloat("Speed", &action->speed, 0.01f, 0.01f, 5.0f, "%.2f");
    changed |= ImGui::DragFloat("Blend in (seconds)", &action->blendInSeconds, 0.01f, 0.0f, 2.0f, "%.2f");
    changed |= ImGui::DragFloat("Animation In", &action->AnimationInTime, 0.01f, 0.0f, 1.0f, "%.2f");
    changed |= ImGui::DragFloat("Animation Out", &action->AnimationOutTime, 0.01f, 0.0f, 1.0f, "%.2f");

    if (ImGui::BeginCombo("Next action",
        action->nextAction.empty() ? "<None>" : action->nextAction.c_str()))
    {
        // 次のアニメーションを設定しない
        bool selected = action->nextAction.empty();
        if (ImGui::Selectable("<None>", selected))
        {
            action->nextAction.clear();
            changed = true;
        }

        if (selected)
            ImGui::SetItemDefaultFocus();

        // すべての Action
        for (const auto& name : names)
        {
            bool isSelected = (action->nextAction == name);

            if (ImGui::Selectable(name.c_str(), isSelected))
            {
                action->nextAction = name;
                changed = true;
            }

            if (isSelected)
                ImGui::SetItemDefaultFocus();
        }

        ImGui::EndCombo();
    }

    AttackID currentID = action->attackID;
    std::string previewName = std::string(magic_enum::enum_name(currentID));

    if (ImGui::BeginCombo("Attack ID", previewName.c_str()))
    {
        for (AttackID id : magic_enum::enum_values<AttackID>())
        {
            bool isSelected = (currentID == id);
            std::string idName = std::string(magic_enum::enum_name(id));

            if (ImGui::Selectable(idName.c_str(), isSelected))
            {
                action->attackID = id;
                changed = true;
            }

            if (isSelected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    //additive
    if (ImGui::CollapsingHeader("Additive"))
    {
        if (ImGui::BeginCombo("Additive Action", action->additive.actionName.empty() ? "<None>"
            : action->additive.actionName.c_str()))
        {
            // None
            bool selectedNone = action->additive.actionName.empty();

            if (ImGui::Selectable("<None>", selectedNone))
            {
                action->additive.actionName.clear();
                changed = true;
            }

            if (selectedNone) ImGui::SetItemDefaultFocus();

            for (const auto& name : names)
            {
                if (name == action->name)
                    continue;

                bool selected = action->additive.actionName == name;

                if (ImGui::Selectable(name.c_str(), selected))
                {
                    action->additive.actionName = name;
                    changed = true;
                }

                if (selected)  ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        // Additive Parameters
        float& additiveWeight = m_additiveWeight;
        ImGui::DragFloat("Additive Weight",&additiveWeight,0.01f,0.0f,1.0f,"%.2f");

        changed |= ImGui::DragFloat("Blend In", &action->additive.blendInPercent, 0.01f, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::DragFloat("Blend Out", &action->additive.blendOutPercent, 0.01f, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::DragFloat("Position Scale", &action->additive.posScale, 0.01f, 0.0f, 2.0f, "%.2f");

        if (ImGui::Button("Play"))
        {
            if (!action->additive.actionName.empty())
            {
                animation.PlayAdditive(action->additive.actionName, additiveWeight);
            }
        }
    }

    ImGui::Separator();

    if (ImGui::CollapsingHeader("Action Lock"))
    {
        changed |= ImGui::Checkbox("Lock Move", &action->actionLock.lockMove);
        changed |= ImGui::Checkbox("Lock Turn", &action->actionLock.lockTurn);
        changed |= ImGui::Checkbox("Lock Attack", &action->actionLock.lockAttack);
        changed |= ImGui::Checkbox("Lock Dodge", &action->actionLock.lockDodge);
        changed |= ImGui::Checkbox("Lock Jump", &action->actionLock.lockJump);
        changed |= ImGui::Checkbox("Lock Counter", &action->actionLock.lockCounter);
    }

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Events (normalized time: 0.0 - 1.0)"))
        //Event list
    {
        int removeEvent = -1;
        needSort = false;
        for (int i = 0; i < static_cast<int>(action->events.size()); ++i)
        {
            AnimationEvent& event = action->events[i];
            ImGui::PushID(i);
            ImGui::SetNextItemWidth(100);
            if (EditString("##EventName", event.name))
                changed = true;
            ImGui::SameLine();
            ImGui::SetNextItemWidth(70);
            if (ImGui::DragFloat("Time", &event.normalizedTime, 0.005f, 0.0f, 1.0f, "%.3f"))
            {
                changed = true;
                needSort = true;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove"))
                removeEvent = i;
            ImGui::PopID();
        }
        if (removeEvent >= 0)
        {
            action->events.erase(action->events.begin() + removeEvent);
            changed = true;
            needSort = true;
        }
        if (ImGui::Button("Add event"))
        {
            AnimationEvent event;
            event.name = "NewEvent";
            event.normalizedTime = 0.5f;

            action->events.push_back(event);

            changed = true;
            needSort = true;
        }
    }
    if (changed)
    {
        if (m_autoPreview)
        {
            PreviewAction(animation, action->name);
        }
    }

    //preview
    ImGui::Separator();
    ImGui::Separator();
    ImGui::TextUnformatted("Preview");

    const bool isPlayingThisAction =
        (animation.CurrentAction() == action->name);

    if (ImGui::Button("Preview"))
    {
        PreviewAction(animation, action->name);
    }
    ImGui::SameLine();

    const bool paused = animation.GetPlayBackRate() <= 0.0f;
    if (ImGui::Button(paused ? "Resume" : "Pause"))
    {
        if (m_previewAnimation == &animation || animation.CurrentAction() == action->name)
        {
            animation.SetPlaybackRate(paused ? 1.0f : 0.0f);

            m_previewMode = true;
            m_previewAnimation = &animation;
        }
    }
    ImGui::SameLine();

    if (ImGui::Button("Stop"))
    {
        animation.Stop(AnimationLayer::Base);
        if (m_previewAnimation == &animation)
        {
            m_previewMode = false;
            m_previewAnimation = nullptr;
        }
    }

    const AnimationAction* playingAction = animation.Definition(animation.CurrentAction());
    if (m_previewAnimation == &animation)
        ImGui::Text("Playing: %s", animation.CurrentAction().c_str());
    if (!animation.IsSequenceActive() && animation.IsFinished() && playingAction &&
        !playingAction->loop && playingAction->nextAction.empty())
    {
        if (m_previewAnimation == &animation)
            m_previewMode = true;
        animation.SetPlaybackRate(0.0f);
    }

    if (!animation.IsSequenceActive())
    {
        // ---------------- Timeline（自由にドラッグ） ----------------
        if (!m_isScrubbing)
        {
            m_timelinePreviewT = isPlayingThisAction
                ? animation.NormalizedTime(AnimationLayer::Base)
                : 0.0f;
        }

        ImGui::SetNextItemWidth(-1);
        bool dragging = ImGui::DragFloat("##Timeline", &m_timelinePreviewT, 0.001, 0.0f, 1.0f, "%.3f");

        if (ImGui::IsItemActive())
        {
            if (!isPlayingThisAction)
                animation.Play(action->name, AnimationLayer::Base, true);

            animation.SetPlaybackRate(0.0f);
            animation.ScrubTo(AnimationLayer::Base, m_timelinePreviewT);
            m_isScrubbing = true;
            m_previewMode = true;
            m_previewAnimation = &animation;
        }
        else if (m_isScrubbing && ImGui::IsItemDeactivated())
        {
            animation.ScrubTo(AnimationLayer::Base, m_timelinePreviewT);
            animation.SetPlaybackRate(0.0f);
            m_isScrubbing = false;
            m_previewMode = true;
            m_previewAnimation = &animation;
        }

    }
    else
    {
        ImGui::Text("Sequence: %s | segment %d | %.3fs / %.3fs",
            animation.CurrentSequence().c_str(), animation.SequenceSegmentIndex() + 1,
            animation.SequenceTime(), animation.SequenceDuration());
        ImGui::TextWrapped("Open Sequences for the full timeline and join preview.");
    }

    if (needSort && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        std::sort(
            action->events.begin(),
            action->events.end(),
            [](const AnimationEvent& a, const AnimationEvent& b)
            {
                return a.normalizedTime < b.normalizedTime;
            });
        needSort = false;
    }

    ImGui::EndChild();
    ImGui::End();
}

bool AnimationEditor::StartSequencePreview(CharacterAnimationController& animation,
    float startSeconds, float stopSeconds, bool paused)
{
    if (!animation.PlaySequence(m_selectedSequence, stopSeconds < 0.0f, m_testGameplayConditions))
    {
        m_sequenceStatus = "Cannot preview: check the segment ranges and clip names.";
        return false;
    }
    animation.Stop(AnimationLayer::UpperBody);
    animation.Stop(AnimationLayer::Additive);
    animation.SeekSequence(startSeconds);
    if (m_testGameplayConditions)
        for (const auto& [name, value] : m_previewGameplayFloats) animation.SetGameplayFloat(name, value);
    animation.SetPlaybackRate(paused ? 0.0f : m_sequenceRate);
    m_previewMode = true;
    m_previewAnimation = &animation;
    m_previewStopTime = stopSeconds;
    m_sequenceStatus.clear();
    return true;
}

void AnimationEditor::DrawSequenceEditor(CharacterAnimationController& animation)
{
    ImGui::BeginChild("SequenceList", ImVec2(210, 0), true);
    ImGui::TextUnformatted("Sequences");
    std::vector<std::string> sequenceNames;
    for (const auto& [name, sequence] : animation.GetSequences()) sequenceNames.push_back(name);
    std::sort(sequenceNames.begin(), sequenceNames.end());
    for (const auto& name : sequenceNames)
        if (ImGui::Selectable(name.c_str(), m_selectedSequence == name))
        {
            if (m_previewAnimation == &animation)
            {
                animation.Stop(AnimationLayer::Base);
                m_previewMode = false;
                m_previewAnimation = nullptr;
            }
            m_selectedSequence = name;
            m_selectedSegment = 0;
            m_previewStopTime = -1.0f;
            m_sequenceStatus.clear();
        }
    ImGui::Separator();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##NewSequence", m_newSequenceName, sizeof(m_newSequenceName));
    if (ImGui::Button("New sequence"))
    {
        const std::string name = m_newSequenceName;
        if (name.empty() || animation.FindSequence(name) || animation.FindAction(name))
            m_sequenceStatus = "Enter a new, unique sequence name.";
        else
        {
            AnimationSequence sequence;
            sequence.name = name;
            animation.AddSequence(std::move(sequence));
            m_selectedSequence = name;
            m_selectedSegment = 0;
            m_sequenceStatus.clear();
        }
    }
    if (ImGui::Button("Duplicate sequence") && animation.FindSequence(m_selectedSequence))
    {
        auto copy = *animation.FindSequence(m_selectedSequence);
        const std::string base = copy.name + "_Copy";
        copy.name = base;
        int suffix = 2;
        while (animation.FindSequence(copy.name) || animation.FindAction(copy.name))
            copy.name = base + std::to_string(suffix++);
        m_selectedSequence = copy.name;
        animation.AddSequence(std::move(copy));
    }
    if (ImGui::Button("Delete sequence") && animation.FindSequence(m_selectedSequence))
    {
        const bool deletingPreview = m_previewAnimation == &animation &&
            animation.IsSequenceActive() && animation.CurrentSequence() == m_selectedSequence;
        animation.RemoveSequence(m_selectedSequence);
        if (deletingPreview)
        {
            m_previewMode = false;
            m_previewAnimation = nullptr;
        }
        m_selectedSequence.clear();
    }
    ImGui::Separator();
    if (ImGui::Button("Knockback example"))
    {
        AnimationSequence example;
        example.name = "KnockbackRecovery";
        int suffix = 2;
        while (animation.FindSequence(example.name) || animation.FindAction(example.name))
            example.name = "KnockbackRecovery" + std::to_string(suffix++);
        example.segments = {
            { "Knockback", "Knockback_Bwd_102", 0.0f, 1.0f, false,1.0f, 0.04f },
            { "Knockdown", "DeathGround_0", 0.0f, 1.0f, false,1.0f, 0.10f },
            { "Stand up", "Standing_Up_back_Anim_0", 0.0f, 1.0f, false,1.0f, 0.15f }
        };
        const float length = animation.ClipLength("DeathGround_0");
        if (length > 26.0f / 30.0f)
            example.segments[1].AnimationInTime = (26.0f / 30.0f) / length;
        m_selectedSequence = example.name;
        animation.AddSequence(std::move(example));
        m_selectedSegment = 1;
        m_sequenceFPS = 30.0f;
        m_sequenceStatus = "Example uses a 30 FPS frame grid. Check the lying/get-up poses.";
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("SequenceInspector", ImVec2(0, 0), true);
    auto* sequence = animation.FindSequence(m_selectedSequence);
    if (!sequence)
    {
        ImGui::TextWrapped("Create a sequence, then add existing Actions or GLB clips.");
        if (!m_sequenceStatus.empty()) ImGui::TextWrapped("%s", m_sequenceStatus.c_str());
        ImGui::EndChild();
        return;
    }
    bool changed = false;
    ImGui::Text("Sequence: %s", sequence->name.c_str());
    for (const auto& [name, action] : animation.GetActions())
        if (action.sequenceName == sequence->name)
            ImGui::Text("Used by Action: %s", name.c_str());
    changed |= ImGui::Checkbox("Loop sequence", &sequence->loop);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(85);
    ImGui::DragFloat("Frame grid FPS", &m_sequenceFPS, 1.0f, 1.0f, 240.0f, "%.0f");
    m_sequenceFPS = std::clamp(m_sequenceFPS, 1.0f, 240.0f);

    const bool simulationChanged = ImGui::Checkbox("Test gameplay conditions", &m_testGameplayConditions);
    if (m_testGameplayConditions)
    {
        ImGui::TextWrapped("Supply test values below. A segment holds at Animation Out until its condition passes.");
        std::vector<std::string> parameters;
        for (const auto& segment : sequence->segments)
            if (segment.exitType == SequenceExitType::GameplayFloat)
            {
                if (!segment.exitParameter.empty()) parameters.push_back(segment.exitParameter);
                if (!segment.exitFallbackParameter.empty()) parameters.push_back(segment.exitFallbackParameter);
            }
        std::sort(parameters.begin(), parameters.end());
        parameters.erase(std::unique(parameters.begin(), parameters.end()), parameters.end());
        for (const auto& name : parameters)
        {
            float& value = m_previewGameplayFloats[name];
            ImGui::DragFloat(name.c_str(), &value, 0.01f, 0.0f, 0.0f, "%.3f");
            if (m_previewAnimation == &animation && animation.IsSequenceActive() && animation.SequenceUsesConditions())
                animation.SetGameplayFloat(name, value);
        }
    }
    else
        ImGui::TextWrapped("Timeline preview uses authored timing. Enable Test gameplay conditions to test waiting and early exits.");

    const auto actionNames = SortedActionNames(animation);
    const auto clipNames = animation.GetClipNames();
    if (m_segmentSource.empty() && !actionNames.empty()) m_segmentSource = actionNames.front();
    if (ImGui::BeginCombo("Copy from Action", m_segmentSource.c_str()))
    {
        for (const auto& name : actionNames)
            if (ImGui::Selectable(name.c_str(), name == m_segmentSource)) m_segmentSource = name;
        ImGui::EndCombo();
    }
    if (ImGui::Button("Add Action segment"))
    {
        if (const auto* source = animation.FindAction(m_segmentSource))
        {
            sequence->segments.push_back({ source->name, source->clipName,
                source->AnimationInTime, source->AnimationOutTime, source->loop, source->speed, source->blendInSeconds });
            m_selectedSegment = static_cast<int>(sequence->segments.size()) - 1;
            changed = true;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Add GLB clip") && !clipNames.empty())
    {
        sequence->segments.push_back({ clipNames.front(), clipNames.front() });
        m_selectedSegment = static_cast<int>(sequence->segments.size()) - 1;
        changed = true;
    }

    int moveFrom = -1, moveTo = -1;
    ImGui::Columns(4, "SequenceSegments", true);
    ImGui::TextUnformatted("Segment"); ImGui::NextColumn();
    ImGui::TextUnformatted("GLB clip"); ImGui::NextColumn();
    ImGui::TextUnformatted("In / Out"); ImGui::NextColumn();
    ImGui::TextUnformatted("Speed / Blend"); ImGui::NextColumn();
    ImGui::Separator();
    {
        for (int i = 0; i < static_cast<int>(sequence->segments.size()); ++i)
        {
            const auto& segment = sequence->segments[i];
            ImGui::PushID(i);
            const std::string label = std::to_string(i + 1) + ". " + segment.name;
            if (ImGui::Selectable(label.c_str(), i == m_selectedSegment)) m_selectedSegment = i;
            if (ImGui::BeginDragDropSource())
            {
                ImGui::SetDragDropPayload("ANIMATION_SEQUENCE_SEGMENT", &i, sizeof(i));
                ImGui::TextUnformatted(label.c_str());
                ImGui::EndDragDropSource();
            }
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ANIMATION_SEQUENCE_SEGMENT"))
                {
                    moveFrom = *static_cast<const int*>(payload->Data);
                    moveTo = i;
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::NextColumn(); ImGui::TextUnformatted(segment.clipName.c_str());
            ImGui::NextColumn(); ImGui::Text("%.3f / %.3f", segment.AnimationInTime, segment.AnimationOutTime);
            ImGui::NextColumn(); ImGui::Text("%.2fx / %.3fs", segment.speed, segment.blendInSeconds);
            ImGui::NextColumn();
            ImGui::PopID();
        }
        ImGui::Columns(1);
    }
    if (moveFrom >= 0 && moveFrom < static_cast<int>(sequence->segments.size()) && moveFrom != moveTo)
    {
        auto segment = sequence->segments[moveFrom];
        sequence->segments.erase(sequence->segments.begin() + moveFrom);
        sequence->segments.insert(sequence->segments.begin() + moveTo, std::move(segment));
        m_selectedSegment = moveTo;
        changed = true;
    }
    m_selectedSegment = std::clamp(m_selectedSegment, 0,
        (std::max)(0, static_cast<int>(sequence->segments.size()) - 1));
    if (!sequence->segments.empty())
    {
        if (ImGui::Button("Up") && m_selectedSegment > 0)
        {
            std::swap(sequence->segments[m_selectedSegment], sequence->segments[m_selectedSegment - 1]);
            --m_selectedSegment; changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Down") && m_selectedSegment + 1 < static_cast<int>(sequence->segments.size()))
        {
            std::swap(sequence->segments[m_selectedSegment], sequence->segments[m_selectedSegment + 1]);
            ++m_selectedSegment; changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Duplicate segment"))
        {
            const auto copy = sequence->segments[m_selectedSegment];
            sequence->segments.insert(sequence->segments.begin() + m_selectedSegment + 1, copy);
            ++m_selectedSegment; changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Remove segment"))
        {
            sequence->segments.erase(sequence->segments.begin() + m_selectedSegment);
            m_selectedSegment = (std::max)(0, m_selectedSegment - 1); changed = true;
        }
    }
    if (!sequence->segments.empty())
    {
        auto& segment = sequence->segments[m_selectedSegment];
        ImGui::Separator();
        ImGui::Text("Selected segment: %d", m_selectedSegment + 1);
        changed |= EditString("Label", segment.name);
        if (ImGui::BeginCombo("GLB clip", segment.clipName.c_str()))
        {
            for (const auto& name : clipNames)
                if (ImGui::Selectable(name.c_str(), name == segment.clipName))
                {
                    segment.clipName = name; changed = true;
                }
            ImGui::EndCombo();
        }
        const float length = animation.ClipLength(segment.clipName);
        ImGui::Text("Source length: %.3f seconds", length);
        changed |= ImGui::DragFloat("Animation In", &segment.AnimationInTime, 0.001f, 0.0f, 1.0f, "%.4f");
        changed |= ImGui::DragFloat("Animation Out", &segment.AnimationOutTime, 0.001f, 0.0f, 1.0f, "%.4f");
        if (length > 0.0f)
        {
            int firstFrame = static_cast<int>(std::lround(segment.AnimationInTime * length * m_sequenceFPS));
            int lastFrame = static_cast<int>(std::lround(segment.AnimationOutTime * length * m_sequenceFPS));
            if (ImGui::InputInt("In frame (0 based)", &firstFrame))
            {
                segment.AnimationInTime = std::clamp(firstFrame / (length * m_sequenceFPS), 0.0f, 1.0f);
                changed = true;
            }
            if (ImGui::InputInt("Out frame (0 based)", &lastFrame))
            {
                segment.AnimationOutTime = std::clamp(lastFrame / (length * m_sequenceFPS), 0.0f, 1.0f);
                changed = true;
            }
            ImGui::Text("Source range: %.3fs -> %.3fs", length * segment.AnimationInTime, length * segment.AnimationOutTime);
        }
        changed |= ImGui::Checkbox("Loop", &segment.loop);
        changed |= ImGui::DragFloat("Speed", &segment.speed, 0.01f, 0.01f, 10.0f, "%.2f");
        changed |= ImGui::DragFloat("Blend in (seconds)", &segment.blendInSeconds, 0.005f, 0.0f, 5.0f, "%.3f");
        int exitType = static_cast<int>(segment.exitType);
        const char* exitTypes[] = { "Animation finished", "Gameplay value >= threshold" };
        if (ImGui::Combo("Exit condition", &exitType, exitTypes, IM_ARRAYSIZE(exitTypes)))
        {
            segment.exitType = static_cast<SequenceExitType>(exitType);
            if (segment.exitType == SequenceExitType::GameplayFloat && segment.exitParameter.empty())
                segment.exitParameter = "KnockbackDistanceProgress";
            changed = true;
        }
        if (segment.exitType == SequenceExitType::GameplayFloat)
        {
            changed |= EditString("Gameplay parameter", segment.exitParameter);
            changed |= ImGui::DragFloat("Exit threshold", &segment.exitThreshold, 0.01f, 0.0f, 0.0f, "%.3f");
            changed |= EditString("OR parameter (optional)", segment.exitFallbackParameter);
            if (!segment.exitFallbackParameter.empty())
                changed |= ImGui::DragFloat("OR threshold", &segment.exitFallbackThreshold, 0.01f, 0.0f, 0.0f, "%.3f");
            ImGui::TextWrapped("The value comes from gameplay. Reaching Animation Out alone does not leave this segment.");
        }
    }

    std::vector<AnimationSequenceSpan> spans;
    std::string validation;
    const bool valid = animation.BuildSequenceTimeline(*sequence, spans, &validation);
    bool active = m_previewAnimation == &animation && animation.IsSequenceActive() &&
        animation.CurrentSequence() == m_selectedSequence;
    if (simulationChanged && valid && active)
        active = StartSequencePreview(animation);
    if (changed)
    {
        if (!valid && active)
        {
            animation.Stop(AnimationLayer::Base);
            m_previewMode = false;
            m_previewAnimation = nullptr;
            active = false;
        }
        else if (valid && active)
        {
            const float time = animation.SequenceTime();
            const bool paused = animation.GetPlayBackRate() <= 0.0f;
            StartSequencePreview(animation, time, -1.0f, paused);
        }
        else if (valid && m_autoPreview)
        {
            StartSequencePreview(animation, 
                (std::max)(0.0f, spans[m_selectedSegment].startSeconds - 0.35f));
            active = true;
        }
    }
    if (!valid) ImGui::TextWrapped("%s", validation.c_str());
    if (!m_sequenceStatus.empty()) ImGui::TextWrapped("%s", m_sequenceStatus.c_str());
    if (valid)
    {
        const float duration = spans.back().endSeconds;
        ImGui::Separator();
        ImGui::Text("Nominal total: %.3fs  |  shaded areas = blends", duration);
        if (active && animation.SequenceWaitingForCondition())
        {
            const auto& waiting = sequence->segments[animation.SequenceSegmentIndex()];
            ImGui::Text("Waiting for: %s >= %.3f", waiting.exitParameter.c_str(), waiting.exitThreshold);
            if (!waiting.exitFallbackParameter.empty())
                ImGui::Text("or %s >= %.3f", waiting.exitFallbackParameter.c_str(), waiting.exitFallbackThreshold);
        }
        const auto& selectedSpan = spans[m_selectedSegment];
        ImGui::Text("Selected: %.3fs -> %.3fs; effective blend %.3fs",
            selectedSpan.startSeconds, selectedSpan.endSeconds, selectedSpan.blendInSeconds);
        if (selectedSpan.blendInSeconds + 0.0001f < sequence->segments[m_selectedSegment].blendInSeconds)
            ImGui::TextWrapped("Blend shortened to fit the selected ranges without three clips overlapping.");

        if (active && m_previewStopTime >= 0.0f && animation.SequenceTime() >= m_previewStopTime)
        {
            animation.SeekSequence(m_previewStopTime);
            animation.SetPlaybackRate(0.0f);
            m_previewStopTime = -1.0f;
        }
        auto seek = [&](float seconds)
            {
                if (!active)
                {
                    if (!StartSequencePreview(animation, 0.0f, -1.0f, true)) return;
                    active = true;
                }
                animation.SetPlaybackRate(0.0f);
                animation.SeekSequence(seconds);
                m_previewStopTime = -1.0f;
            };

        if (!m_testGameplayConditions)
        {
            const float width = (std::max)(100.0f, ImGui::GetContentRegionAvail().x);
            const float lane = 26.0f;
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const float height = lane * static_cast<float>(spans.size()) + 20.0f;
            ImGui::InvisibleButton("SequenceTimeline", ImVec2(width, height));
            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), IM_COL32(25, 28, 35, 255));
            for (int i = 0; i < static_cast<int>(spans.size()); ++i)
            {
                const auto& span = spans[i];
                const float x0 = origin.x + width * span.startSeconds / duration;
                const float x1 = origin.x + width * span.endSeconds / duration;
                const float y = origin.y + lane * i;
                const ImU32 color = i == m_selectedSegment ? IM_COL32(65, 145, 195, 255) : IM_COL32(65, 88, 115, 255);
                draw->AddRectFilled(ImVec2(x0, y + 2), ImVec2(x1, y + lane - 2), color, 3.0f);
                if (span.blendInSeconds > 0.0f)
                    draw->AddRectFilled(ImVec2(x0, y + 2),
                        ImVec2(x0 + width * span.blendInSeconds / duration, y + lane - 2), IM_COL32(220, 175, 65, 180));
                draw->PushClipRect(ImVec2(x0, y), ImVec2(x1, y + lane), true);
                draw->AddText(ImVec2(x0 + 4, y + 5), IM_COL32_WHITE, sequence->segments[i].name.c_str());
                draw->PopClipRect();
            }
            const float cursor = active ? animation.SequenceTime() : 0.0f;
            const float cursorX = origin.x + width * std::clamp(cursor / duration, 0.0f, 1.0f);
            draw->AddLine(ImVec2(cursorX, origin.y), ImVec2(cursorX, origin.y + height), IM_COL32(255, 95, 80, 255), 2.0f);
            if (ImGui::IsItemActive())
            {
                const ImVec2 mouse = ImGui::GetIO().MousePos;
                seek(std::clamp((mouse.x - origin.x) / width, 0.0f, 1.0f) * duration);
                const int row = static_cast<int>((mouse.y - origin.y) / lane);
                if (row >= 0 && row < static_cast<int>(spans.size())) m_selectedSegment = row;
            }
            float seconds = active ? animation.SequenceTime() : 0.0f;
            ImGui::SetNextItemWidth(-1);
            if (ImGui::SliderFloat("##SequenceTime", &seconds, 0.0f, duration, "%.3fs")) seek(seconds);
        }
        if (ImGui::Button("Preview sequence"))
        {
            StartSequencePreview(animation); active = true;
        }
        ImGui::SameLine();
        if (!m_testGameplayConditions && ImGui::Button("Preview selected join"))
        {
            const auto& span = spans[m_selectedSegment];
            StartSequencePreview(animation, (std::max)(0.0f, span.startSeconds - 0.35f),
                (std::min)(duration, span.startSeconds + span.blendInSeconds + 0.5f));
            active = true;
        }
        ImGui::SameLine();
        const bool paused = !active || animation.GetPlayBackRate() <= 0.0f || animation.IsFinished();
        if (ImGui::Button(paused ? "Resume" : "Pause") && active)
        {
            if (paused && animation.IsFinished()) animation.SeekSequence(0.0f);
            animation.SetPlaybackRate(paused ? m_sequenceRate : 0.0f);
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop preview"))
        {
            animation.Stop(AnimationLayer::Base);
            m_previewMode = false;
            m_previewAnimation = nullptr;
            m_previewStopTime = -1.0f;
            active = false;
        }
        if (!m_testGameplayConditions && ImGui::Button("< Frame")) seek((active ? animation.SequenceTime() : 0.0f) - 1.0f / m_sequenceFPS);
        ImGui::SameLine();
        if (!m_testGameplayConditions && ImGui::Button("Frame >")) seek((active ? animation.SequenceTime() : 0.0f) + 1.0f / m_sequenceFPS);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160);
        if (ImGui::SliderFloat("Preview rate", &m_sequenceRate, 0.1f, 2.0f, "%.2fx") &&
            active && animation.GetPlayBackRate() > 0.0f)
            animation.SetPlaybackRate(m_sequenceRate);
        if (active)
            ImGui::Text("Playing segment %d / %d%s", animation.SequenceSegmentIndex() + 1,
                static_cast<int>(spans.size()), animation.IsFinished() ? " (finished; pose held)" : "");
    }
    ImGui::EndChild();
}

void AnimationEditor::StopPreview()
{
    if (m_previewAnimation)
        m_previewAnimation->SetPlaybackRate(0.0f);
    m_previewAnimation = nullptr;
    m_previewMode = false;
    m_isScrubbing = false;
    m_previewStopTime = -1.0f;
}

bool AnimationEditor::PreviewAction(CharacterAnimationController& animation,
    const std::string& actionName)
{
    if (!animation.Play(actionName, AnimationLayer::Base, true)) return false;
    m_selectedAction = actionName;
    animation.SetPlaybackRate(1.0f);
    m_previewMode = true;
    m_previewAnimation = &animation;
    m_previewStopTime = -1.0f;
    m_isScrubbing = false;
    return true;
}

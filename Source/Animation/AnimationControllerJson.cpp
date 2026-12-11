#include "AnimationController.h"
#include "json.hpp"

using json = nlohmann::json;

namespace
{
    //ToJson
    json ToJson(const AnimationEvent& event)
    {
        return {
            { "name", event.name },
            { "time", event.normalizedTime },
        };
    }


    json ToJson(const ActionLock& lock)
    {
        return
        {
            { "move",   lock.lockMove },
            { "turn",   lock.lockTurn },
            { "attack", lock.lockAttack },
            { "dodge",  lock.lockDodge },
            { "jump",   lock.lockJump },
            { "counter",   lock.lockCounter }
        };
    }
    json ToJson(const AdditiveAction& additiveAction)
    {
        return
        {
            { "blendInPercent",   additiveAction.blendInPercent },
            { "blendOutPercent",   additiveAction.blendOutPercent },
            { "posScale",           additiveAction.posScale }
        };
    }
    json ToJson(const AnimationAction& action)
    {
        json events = json::array();

        for (const auto& event : action.events)
            events.push_back(ToJson(event));

        return {
            { "name", action.name },
            { "clip", action.clipName },
            { "loop", action.loop },
            { "rootMotion", action.rootMotion },
            { "rootMotionScale", action.rootMotionScale },
            { "footIK", action.footIK },
            { "speed", action.speed },
            { "blendIn", action.blendInSeconds },
            { "nextAction", action.nextAction },
            { "sequence", action.sequenceName },
            { "animationInTime", action.AnimationInTime },
            { "animationOutTime", action.AnimationOutTime },
            { "attackID", static_cast<int>(action.attackID) },
            { "events", events },
            { "actionLock", ToJson(action.actionLock) },
            { "additiveAction", ToJson(action.additive) },
        };
    }

    //From Json
    AnimationEvent EventFromJson(const json& data)
    {
        return {
            data.at("name").get<std::string>(),
            data.at("time").get<float>(),
        };
    }

    ActionLock ActionLockFromJson(const json& data)
    {
        ActionLock lock;

        lock.lockMove = data.value("move", false);
        lock.lockTurn = data.value("turn", false);
        lock.lockAttack = data.value("attack", false);
        lock.lockDodge = data.value("dodge", false);
        lock.lockJump = data.value("jump", false);
        lock.lockCounter = data.value("counter", false);

        return lock;
    }
    AdditiveAction AdditiveActionFromJson(const json& data)
    {
        AdditiveAction additiveAction;
        additiveAction.blendInPercent = data.value("blendInPercent", 0.15f);
        additiveAction.blendOutPercent = data.value("blendOutPercent", 0.60f);
        additiveAction.posScale = data.value("posScale", 0.4f);
        return additiveAction;
    }

    AnimationAction ActionFromJson(const json& data)
    {
        AnimationAction action;
        action.name = data.at("name").get<std::string>();
        action.clipName = data.at("clip").get<std::string>();
        action.loop = data.value("loop", false);
        action.rootMotion = data.value("rootMotion", false);
        action.rootMotionScale = data.value("rootMotionScale", 1.0f);
        action.footIK = data.value("footIK", false);
        action.speed = data.value("speed", 1.0f);
        action.blendInSeconds = data.value("blendIn", 0.1f);
        action.nextAction = data.value("nextAction", "");
        action.sequenceName = data.value("sequence", "");
        action.AnimationInTime = data.value("animationInTime", 0.0f);
        action.AnimationOutTime = data.value("animationOutTime", 1.0f);
        action.attackID = static_cast<AttackID>(data.value("attackID", static_cast<int>(AttackID::None)));
        for (const auto& event : data.value("events", json::array()))
            action.events.push_back(EventFromJson(event));

        action.actionLock = ActionLockFromJson(data.value("actionLock", json::object()));

        action.additive = AdditiveActionFromJson(data.value("additiveAction", json::object()));
        return action;
    }

}

bool CharacterAnimationController::SaveAnimationProfile(const std::filesystem::path& filePath) const
{
    json root;
    root["actions"] = json::array();
    root["sequences"] = json::array();

    for (const auto& [name, action] : GetActions())
        root["actions"].push_back(ToJson(action));

    for (const auto& [name, sequence] : GetSequences())
    {
        json segments = json::array();
        for (const auto& segment : sequence.segments)
            segments.push_back({ { "name", segment.name }, { "clip", segment.clipName },
                { "animationInTime", segment.AnimationInTime },
                { "animationOutTime", segment.AnimationOutTime },
                { "loop", segment.loop },
                { "speed", segment.speed }, { "blendIn", segment.blendInSeconds },
                { "exitType", segment.exitType == SequenceExitType::GameplayFloat ? "GameplayFloat" : "AnimationFinished" },
                { "exitParameter", segment.exitParameter }, { "exitThreshold", segment.exitThreshold },
                { "exitFallbackParameter", segment.exitFallbackParameter },
                { "exitFallbackThreshold", segment.exitFallbackThreshold } });
        root["sequences"].push_back({ { "name", sequence.name },
            { "loop", sequence.loop }, { "segments", std::move(segments) } });
    }

    if (!filePath.parent_path().empty())
    {
        std::error_code error;
        std::filesystem::create_directories(filePath.parent_path(), error);
        if (error) return false;
    }

    std::ofstream file(filePath);
    if (!file) return false;

    file << root.dump(4);
    file.flush();
    return file.good();
}

bool CharacterAnimationController::LoadAnimationProfile(const std::filesystem::path& filePath,
    const std::string& defaultAction)
{
    std::ifstream file(filePath);
    if (!file) return false;

    try
    {
        const json root = json::parse(file);

        std::vector<AnimationAction> actions;
        for (const auto& data : root.at("actions"))
            actions.push_back(ActionFromJson(data));

        std::vector<AnimationSequence> sequences;
        for (const auto& data : root.value("sequences", json::array()))
        {
            AnimationSequence sequence;
            sequence.name = data.at("name").get<std::string>();
            sequence.loop = data.value("loop", false);
            for (const auto& item : data.at("segments"))
            {
                AnimationSequenceSegment segment;
                segment.name = item.value("name", "");
                segment.clipName = item.at("clip").get<std::string>();
                segment.AnimationInTime = item.value("animationInTime", 0.0f);
                segment.AnimationOutTime = item.value("animationOutTime", 1.0f);
                segment.loop = item.value("loop", false);
                segment.speed = item.value("speed", 1.0f);
                segment.blendInSeconds = item.value("blendIn", 0.1f);
                const std::string exitType = item.value("exitType", "AnimationFinished");
                if (exitType != "AnimationFinished" && exitType != "GameplayFloat") return false;
                segment.exitType = exitType == "GameplayFloat"
                    ? SequenceExitType::GameplayFloat : SequenceExitType::AnimationFinished;
                segment.exitParameter = item.value("exitParameter", "");
                segment.exitThreshold = item.value("exitThreshold", 0.9f);
                segment.exitFallbackParameter = item.value("exitFallbackParameter", "");
                segment.exitFallbackThreshold = item.value("exitFallbackThreshold", 1.0f);
                sequence.segments.push_back(std::move(segment));
            }
            if (sequence.name.empty()) return false;
            for (const auto& action : actions)
                if (action.name == sequence.name) return false;
            for (const auto& other : sequences)
                if (other.name == sequence.name) return false;
            sequences.push_back(std::move(sequence));
        }

        ClearActions();

        for (auto& action : actions)
            AddAction(std::move(action));

        for (auto& sequence : sequences)
            AddSequence(std::move(sequence));

        return Play(defaultAction);
    }
    catch (const json::exception&)
    {
        return false;
    }
}
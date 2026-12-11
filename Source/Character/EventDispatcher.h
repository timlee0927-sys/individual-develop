#pragma once
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include "Animation/AnimationController.h"

class EventDispatcher
{
public:
    using Callback = std::function<void(const AnimationEvent&)>;

    void Register(const std::string& eventName,Callback callback);

    void Dispatch(const AnimationEvent& event);

private:
    std::unordered_map<std::string, Callback> m_callbacks;
};
#include "EventDispatcher.h"

void EventDispatcher::Register(const std::string& eventName, Callback callback)
{
    m_callbacks[eventName] = std::move(callback);
}

void EventDispatcher::Dispatch(const AnimationEvent& event)
{
    auto it = m_callbacks.find(event.name);
    if (it == m_callbacks.end()) return;
    it->second(event);
}
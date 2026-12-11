#pragma once
#include <algorithm>
#include "AnimationController.h"

class PlaybackController
{
public:
    void SetRate(float rate)
    {
        m_rate = rate;
        m_timer = 0.0f;
        m_active = false;
    }

    void SetRateForDuration(float rate, float duration)
    {
        m_previousRate = m_rate;
        m_rate = rate;
        m_timer = duration;
        m_active = true;
    }

    void Update(float elapsedTime)
    {
        if (!m_active)
            return;

        m_timer -= elapsedTime;

        if (m_timer <= 0.0f)
        {
            m_timer = 0.0f;
            m_rate = m_previousRate;
            m_active = false;
        }
    }

    float GetRate() const
    {
        return m_rate;
    }

    void Reset()
    {
        m_rate = m_previousRate;
        m_active = false;
    }

    bool IsActive() const
    {
        return m_active;
    }

private:
    float m_rate = 1.0f;
    float m_previousRate = 1.0f;
    float m_timer = 0.0f;
    bool m_active = false;
};
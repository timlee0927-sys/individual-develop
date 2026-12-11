#pragma once
#include <cmath>
#include <utility>
#include <vector>

template<class Payload>
class BossAreaEchoQueue
{
public:
    void Push(float delay, Payload payload)
    {
        items.push_back({ delay, true, std::move(payload) });
    }

    std::vector<Payload> Update(float elapsedTime)
    {
        std::vector<Payload> ready;
        for (auto it = items.begin(); it != items.end(); )
        {
            if (it->justQueued) 
            { 
                it->justQueued = false; 
                ++it; 
                continue; 
            }

            it->remaining -= elapsedTime;

            if (it->remaining <= 0.000001f)
            {
                ready.push_back(std::move(it->payload));
                it = items.erase(it);
            }
            else 
                ++it;
        }
        return ready;
    }

    template<class Predicate>
    void CancelIf(Predicate predicate)
    {
        for (auto it = items.begin(); it != items.end(); )
        {
            if (predicate(it->payload))
                it = items.erase(it);
            else
                ++it;
        }
    }

    void Clear() { items.clear(); }
    std::size_t Size() const { return items.size(); }

private:
    struct Item 
    { 
        float remaining; 
        bool justQueued; 
        Payload payload; 
    };
    std::vector<Item> items;
};

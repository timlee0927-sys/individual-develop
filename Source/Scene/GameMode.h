#pragma once
enum class GameMode
{
    Easy,
    Hard
};

struct GameModeConfig
{
    bool weakAttackData;

    float bossHealthRate;
    float bossAttackIntervalRate;

    float playerParryWindowRate;
    float playerStaminaRecoveryRate;
};

inline GameModeConfig GetGameModeConfig(GameMode mode)
{
    switch (mode)
    {
    case GameMode::Easy:
        return
        {
            true,       // weakAttackData
            0.5f,       // bossHealthRate
            1.3f,       // bossAttackIntervalRate
            2.0f,       // playerParryWindowRate
            1.2f        // playerStaminaRecoveryRate
        };

    case GameMode::Hard:
        return
        {
            false,
            1.0f,
            1.0f,
            1.0f,
            1.0f,

        };

    default:
        return
        {
            false,
            1.0f,
            1.0f,
            1.0f,
            1.0f,

        };
    }
}
#include "UI.h"
#include "Player/player.h"
#include "Boss/Boss.h"
#include <iomanip>
#include <string>
#include <sstream>
#include "SceneGame.h"
#include<imgui.h>
#include "System/Graphics.h"

void UI::Initialize()
{
    ui = std::make_unique<Sprite>("Data/UI/UI.png");
	HP = std::make_unique<Sprite>("Data/UI/HP.png");
	Control2 = std::make_unique<Sprite>("Data/UI/control2.png");
	Control1 = std::make_unique<Sprite>("Data/UI/control1.png");
	BossDead = std::make_unique<Sprite>("Data/UI/BossDead.png");
	PlayerDead = std::make_unique<Sprite>("Data/UI/PlayerDeath.png");
	Entrance = std::make_unique<Sprite>("Data/UI/black.png");
	
    
	drawString.initialize();
	drawString.LoadFont("Data/Font/font.json");

	cleartimer = 0;
	filmBar = filmBarSetting{};
	

    playerHPBar.delayedHP = static_cast<float>(Player::Instance().GetMaxHP());
    bossHPBar.delayedHP = static_cast<float>(Boss::Instance().GetMaxHP());
	playerSPBar.delayedHP = static_cast<float>(Player::Instance().GetStamina().maxStamina);
	
};

void UI::Finalize()
{
	drawString.finalize();
};

void UI::Update(float elapsedTime)
{
	if (filmBar.TimerUpdate)
	{
		filmBar.Timer += elapsedTime;
	}
	
	
	UpdateBar(elapsedTime);
};


void UI::UpdateBar(float elapsedTime)
{
	int playerMaxHP = Player::Instance().GetMaxHP();
	int playerCurrentHP = std::clamp(Player::Instance().GetHP(), 0, playerMaxHP);
	int bossMaxHP = Boss::Instance().GetMaxHP();
	int bossCurrentHP = std::clamp(Boss::Instance().GetHP(), 0, bossMaxHP);

	int playerMaxSP = Player::Instance().GetStamina().maxStamina;
	int playerCurrentSP = std::clamp(static_cast<int>(Player::Instance().GetStamina().stamina), 0, playerMaxSP);

	auto updateBar = [&](int currentPoint, DelayBar& bar, int maxPoint, float delay, float decreaseSpeed, float increaseSpeed, bool instantRecovery,bool runningRecovery)
		{
			if (!bar.hpInitialized)
			{
				bar.delayedHP = static_cast<float>(currentPoint);
				bar.lastHP = currentPoint;
				bar.hpInitialized = true;
				return;
			}

			const float target = static_cast<float>(currentPoint);

			// HP / SP の減少
			if (currentPoint < bar.lastHP)
			{
				// 新しい消費が始まったときだけ Delay を発生
				if (!bar.isDecreaseSequence)
				{
					bar.hpDelayTimer = delay;
					if (runningRecovery)
					{
						bar.hpDelayTimer = 0;
					}
					bar.isDecreaseSequence = true;
				}

				// 最後に消費した時刻を記録
				bar.decreaseGapTimer = 0.0f;
			}
			else
			{
				// SP が自動回復中の場合も含む
				if (bar.isDecreaseSequence)
				{
					bar.decreaseGapTimer += elapsedTime;

					if (bar.decreaseGapTimer >= m_DecreaseGapSpeed)
					{
						bar.isDecreaseSequence = false;
					}
				}

				// HP 回復時はすぐに同期
				if (currentPoint > bar.lastHP && instantRecovery)
				{
					bar.delayedHP = target;
					bar.hpDelayTimer = 0.0f;
					bar.isDecreaseSequence = false;
					bar.decreaseGapTimer = 0.0f;
				}
			}

			bar.lastHP = currentPoint;

			// 遅延は最初に消費したときだけ開始
			if (bar.hpDelayTimer > 0.0f)
			{
				bar.hpDelayTimer = (std::max)(0.0f,bar.hpDelayTimer - elapsedTime);
				return;
			}

			// 黄色い Bar が現在値より上にある
			if (bar.delayedHP > target)
			{
				bar.delayedHP = 
					(std::max)(target,bar.delayedHP - maxPoint * decreaseSpeed * elapsedTime);
			}
			// 黄色い Bar が現在値より下にある
			else if (bar.delayedHP < target)
			{
				bar.delayedHP = (std::min)
					(target,bar.delayedHP + maxPoint * increaseSpeed * elapsedTime);
			}
		};
	updateBar(playerCurrentHP, playerHPBar, playerMaxHP, m_Delay, m_FollowSpeed, m_FollowSpeed,true,false);
	updateBar(bossCurrentHP, bossHPBar, bossMaxHP, m_Delay, m_FollowSpeed, m_FollowSpeed, true,false);
	updateBar(playerCurrentSP, playerSPBar, playerMaxSP, m_Delay, m_FollowSpeed, m_FollowSpeed, false,Player::Instance().GetStamina().isRunning);
}



void UI::GameClear(const RenderContext& rc, float elapsedTime, bool player)
{
	
	cleartimer += elapsedTime;
	//background
	float duration = 2.0f;
	float alpha = (std::min)(0.7f, 0.7f/ duration * cleartimer);
	if (player)
	{
		PlayerDead->Render(rc,
			-100, 150, 0, 2172, 724,
			1, 1,
			0, 0, 2172, 724,
			0, 1, 1, 1, alpha);
	}
	else
	{
		BossDead->Render(rc,
			-100, 150, 0, 2172, 724,
			1, 1,
			0, 0, 2172, 724,
			0, 1, 1, 1, alpha);
	}



	
};


void UI::Render(const RenderContext& rc)
{
	RenderHP(rc);
	RenderSP(rc);
	RenderController(rc);
};


void UI::RenderHP(const RenderContext& rc)
{
	//player background
	HP->Render(rc,
		10.0, -13.0, 0, 953, 363,
		0.7, 0.6,
		0, 0, 953, 363,
		0, 1, 1, 1, 1);

	float currentHP = std::clamp(static_cast<float>(Player::Instance().GetHP()),0.0f, static_cast<float>(Player::Instance().GetMaxHP()));
	const int maxWidth = 696;
	int redWidth = static_cast<int>(maxWidth * currentHP / Player::Instance().GetMaxHP());
	int yellowWidth = static_cast<int>(maxWidth * playerHPBar.delayedHP / Player::Instance().GetMaxHP());
	//player HP base(yellow part)
	HP->Render(rc,
		163, 80.6, 0, yellowWidth, 33,
		0.7, 0.55,
		736, 363, yellowWidth, 33,
		0, 1, 1, 1, 1);

    //player HP (red part)
	HP->Render(rc,
		163, 80.6, 0, redWidth, 33,
		0.7, 0.55,
		0, 363, redWidth, 33,
		0, 1, 1, 1, 1);

	//boss background
	HP->Render(rc,
		480, 800, 0, 1425, 169,
		0.7, 0.5,
		0, 534, 1425, 169,
		0, 1, 1, 1, 0.7);

	float BossCurrentHP = std::clamp(static_cast<float>(Boss::Instance().GetHP()), 0.0f, static_cast<float>(Boss::Instance().GetMaxHP()));
	const int BossMaxWidth = 1161;
	int BossRedWidth = static_cast<int>(BossMaxWidth * BossCurrentHP / Boss::Instance().GetMaxHP());
	int BossYellowWidth = static_cast<int>(BossMaxWidth * bossHPBar.delayedHP / Boss::Instance().GetMaxHP());

	//boss HP base(yellow part)
	HP->Render(rc,
		586.2, 851.8, 0, BossYellowWidth, 30,
		0.69, 0.5,
		0, 850, BossYellowWidth, 30,
		0, 1, 1, 1, 1);
	//boss HP (red part)
	HP->Render(rc,
		586.2, 851.8, 0, BossRedWidth	, 30,
		0.69, 0.5,
		0, 745, BossRedWidth, 30,
		0, 1, 1, 1,1);
	
};

void UI::RenderSP(const RenderContext& rc)
{

	float currentSP = std::clamp(static_cast<float>(Player::Instance().GetStamina().stamina), 0.0f, static_cast<float>(Player::Instance().GetStamina().maxStamina));
	const int maxWidth = 464;
	int greenWidth = static_cast<int>(maxWidth * currentSP / Player::Instance().GetStamina().maxStamina);
	int yellowWidth = static_cast<int>(maxWidth * playerSPBar.delayedHP / Player::Instance().GetStamina().maxStamina);
	//player SP base(yellow part)
	HP->Render(rc,
		179, 106.8, 0, yellowWidth, 21,
		0.7,0.6,
		585, 438, yellowWidth, 21,
		0, 1, 1, 1, 1);

	//player SP (green part)
	HP->Render(rc,
		179, 106.8, 0, greenWidth, 21,
		0.7, 0.6,
		1, 438, greenWidth, 21,
		0, 1, 1, 1, 1);

};

void UI::RenderController(const RenderContext& rc)
{
	//attack
	Control2->Render(rc,
		1478,500, 0, 1683, 874,
		0.25, 0.25,
		1, 86, 1683, 874,
		0, 1, 1, 1, 0.65);

	Control1->Render(rc,
		1520, 630, 0, 1373, 1565,
		0.25, 0.25,
		136, 355, 1373, 1565,
		0, 1, 1, 1, 0.65);
};

void UI::RenderEntrance(const RenderContext& rc)
{
	//-540 -> -950
	float duration = 1.0f;
	float speed = filmBar.Timer / duration;

	Entrance->Render(rc,
		0, -filmBar.Pos - 410* speed, 0, 1920, 1080,
		1.0, 1.0,
		0, 0, 1920, 1080,
		0, 1, 1, 1, 1.0);

	Entrance->Render(rc,
		0, filmBar.Pos + 410 * speed, 0, 1920, 1080,
		1.0, 1.0,
		0, 0, 1920, 1080,
		0, 1, 1, 1, 1.0);

	/*Entrance->Render(rc,
		debug.pos.x, debug.pos.y, 0, 1920, 1080,
		debug.scale.x, debug.scale.y,
		0, 0, 1920, 1080,
		0, 1, 1, 1, debug.alpha);*/
};



void UI::DrawDebugGUI()
{
	{
		ImGui::DragFloat("posx", &debug.pos.x, 0.1f);
		ImGui::DragFloat("posy", &debug.pos.y, 0.1f);
		ImGui::DragFloat("scaleX", &debug.scale.x, 0.1f);
		ImGui::DragFloat("scaleY", &debug.scale.y, 0.1f);
		ImGui::DragFloat("alpha", &debug.alpha, 0.1f);
		ImGui::DragFloat("hpDelay", &m_Delay, 0.1f);
		ImGui::DragFloat("hpFollowSpeed", &m_FollowSpeed, 0.1f);
		ImGui::DragFloat("DecreaseGapSpeed", &m_DecreaseGapSpeed, 0.1f);

	}

}


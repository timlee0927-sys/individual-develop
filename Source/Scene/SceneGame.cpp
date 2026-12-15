#include "System/Graphics.h"
#include "SceneGame.h"
#include "SceneManager.h"
#include "SceneLoading.h"
#include "SceneTitle.h"

#include <imgui.h>

#include "Camera/cameracontroller.h"
#include "Player/player.h"
#include "Boss/Boss.h"
#include "Effect/EffectSystem.h"
#include "System/Input.h"
#include "System/ResourceManager.h"
#include "Shader/LightManager.h"
#include "stage.h"
#include "UI.h"
#include <SDL3/SDL.h>
#include <chrono>

// 初期化
void SceneGame::Initialize()
{
	LightSetting();
	shadowmapRenderer = std::make_unique< ShadowmapRenderer>();

	// 新しい描画ターゲットの生成
	{
		renderTarget = std::make_shared<RenderTarget>(static_cast<UINT>(Graphics::Instance().GetScreenWidth()), static_cast<UINT>(Graphics::Instance().GetScreenHeight()));
		depthStencil = std::make_shared<DepthStencil>(static_cast<UINT>(Graphics::Instance().GetScreenWidth()), static_cast<UINT>(Graphics::Instance().GetScreenHeight()));
	}
	{
		postprocessingRenderer = Graphics::Instance().GetPostprocessingRenderer();
		if (postprocessingRenderer)
		{
			postprocessingRenderer->Reset();
			SceneViewData sceneData{};
			sceneData.rt = renderTarget;
			sceneData.ds = depthStencil;
			postprocessingRenderer->SetSceneData(sceneData);
		}
	}
	m_attackDatabase.Initialize(m_modeConfig.weakAttackData);
    EffectSystem::Instance().Initialize();
	Stage::Instance().Initialize();
	Player::Instance().Initialize(&m_attackDatabase, m_modeConfig);
	Boss::Instance().Initialize(&m_attackDatabase, m_modeConfig);
	CameraController::Instance().Initialize();
	// Free カメラ設定
	Camera::Instance().SetLookAt(
		{ -82.444,22.78, -14.728 },		// 視点
		{ -82.406, 22.40, -15.686 },		// 注視点
		{ 0, 1, 0 }			// 上ベクトル
	);
	Camera::Instance().SetPerspectiveFov(
		DirectX::XMConvertToRadians(45),	// 画角
		static_cast<float>(Graphics::Instance().GetScreenWidth()) /
		static_cast<float>(Graphics::Instance().GetScreenHeight()), 		// 画面アスペクト比
		0.1f,								// ニアクリップ
		1000.0f								// ファークリップ
	);
	UI::Instance().Initialize();

	//Intro Setting
	m_introActive = true;
	Player::Instance().SetCutsceneMode(true);
	Boss::Instance().SetCutsceneMode(true);
	CameraController::Instance().SetExternalControl(true);
	m_cutscene.Start(CreateEntranceCutscene());

	AudioManager::Instance().PlayBGM(SoundID::GameBGM);

	
}

// 終了化
void SceneGame::Finalize()
{
	CameraController::Instance().ClearLockTarget();
	Player::Instance().Finalize();
    EffectSystem::Instance().Finalize();
	UI::Instance().Finalize();
}

// 更新処理
void SceneGame::Update(float elapsedTime)
{
	GamePad& gamePad = Input::Instance().GetGamePad();

	if (gamePad.GetButtonDown() & GamePad::Get26(BTN::p) || UI::Instance().GetClearTimer() > 3.0f)
	{
		SceneManager::Instance().ChangeScene(new SceneLoading(new SceneTitle));
	}
	AudioManager::Instance().Update();
	
	if (m_cameraBeforePreview)
	{
		if (!m_previewFreeCam)
		{
			CutsceneDirector::ApplyCamera(m_cameraDraft);
		}
		else if (!ImGui::GetIO().WantCaptureMouse && !ImGui::GetIO().WantCaptureKeyboard)
		{
			freecameraController.Update(elapsedTime);
		}
		return;
	}

	

	if (m_introActive)
	{
		if (gamePad.GetButtonDown() & GamePad::BTN_START)
		{
			SkipEntranceCutscene();
			return;
		}
		UpdateEntranceCutscene(elapsedTime);
	}
	else
	{
		auto& player = Player::Instance();
		auto& boss = Boss::Instance();
		const bool preview = player.IsAnimationPreview() || boss.IsAnimationPreview();
		Stage::Instance().Update(elapsedTime);
		if (preview)
		{
			boss.UpdateAnimationPreview(boss.IsAnimationPreview() ? elapsedTime : 0.0f);
			player.UpdateAnimationEditor(elapsedTime);
			player.GetCombat().UpdatePreviewOverlaps(boss.GetCombat());
			boss.GetCombat().UpdatePreviewOverlaps(player.GetCombat());
		}
		else
		{
			boss.Update(elapsedTime);
			player.Update(elapsedTime);
		}
		EffectSystem::Instance().Update(elapsedTime);

		DirectX::XMFLOAT3 target = Player::Instance().GetPosition();

		if (gamePad.GetButtonDown() & GamePad::Get26(BTN::b))
		{
			m_FreeCam = !m_FreeCam;
			CameraController::Instance().ClearLockTarget();
			if (!m_FreeCam) CameraController::Instance().SyncFromCamera();
		}

		if (m_FreeCam)
		{
			freecameraController.Update(elapsedTime);
		}
		else
		{
			CameraController::Instance().SetCharacter(target);

			const bool playerAlive = Player::Instance().GetCombat().StatusData.health > 0;
			const bool bossAlive = Boss::Instance().GetCombat().StatusData.health > 0;
			if (playerAlive && bossAlive)
			{
				DirectX::XMFLOAT3 lockPoint = Boss::Instance().GetPosition();

				lockPoint.y += bossLockHeight;
				CameraController::Instance().SetLockTarget(lockPoint, bossFramingRadius);
			}
			else
			{
				CameraController::Instance().ClearLockTarget();
			}
			if (gamePad.GetButtonDown() & GamePad::Get26(BTN::f) || gamePad.GetButtonDown() & GamePad::BTN_RIGHT_TRIGGER)
				CameraController::Instance().SetLockOn(!CameraController::Instance().IsLockOn());

			CameraController::Instance().Update(elapsedTime);
		}

		const bool lockedOn = !m_FreeCam && !preview && CameraController::Instance().IsLockOn() &&
			player.GetCombat().StatusData.health > 0;
		Boss::Instance().UpdateGlowMarker(elapsedTime, lockedOn);


	}
		postprocessingRenderer->Update(elapsedTime);
		UI::Instance().Update(elapsedTime);
}

// 描画処理
void SceneGame::Render(float elapsedTime)
{
	shadowmapRenderer->RenderShadowmap(mainDirectionalLight);
	
	Graphics& graphics = Graphics::Instance();
	ID3D11DeviceContext* dc = graphics.GetDeviceContext();
	ShapeRenderer* shapeRenderer = graphics.GetShapeRenderer();
	ModelRenderer* modelRenderer = graphics.GetModelRenderer();

	RenderContext rc;
	rc.deviceContext = dc;
	rc.renderState = graphics.GetRenderState();


	Camera& camera = Camera::Instance();
	rc.camera = &camera;
	rc.view = camera.GetView();
	rc.projection = camera.GetProjection();

	shadowmapRenderer->PushRenderContext(rc);
	LightManager::Instance().PushRenderContext(rc);

    SetRenderTarget(renderTarget->GetRenderTargetView().Get(), depthStencil->GetDepthStencilView().Get());

	// 3Dモデル描画
	{
		Player::Instance().Render(rc, modelRenderer);
		Stage::Instance().Render(rc, modelRenderer);
        Boss::Instance().Render(rc, modelRenderer);
		modelRenderer->Render(rc);
	}

	EffectSystem::Instance().Render(rc);
	Player::Instance().RenderParticle(rc);
	Boss::Instance().RenderParticle(rc);
	// 3Dデバッグ描画
	{
		RenderDebug(rc, shapeRenderer);
	}

	// ポストプロセス処理を行う
	{
		ID3D11RenderTargetView* rtv = graphics.GetRenderTargetView();
		ID3D11DepthStencilView* dsv = graphics.GetDepthStencilView();
        SetRenderTarget(rtv, dsv);
		postprocessingRenderer->Render(dc);
	}


	//UI
	{
		if (!m_introActive)
		{
			UI::Instance().Render(rc);
		}
		else
		{
			UI::Instance().RenderEntrance(rc);
		}
		if (Boss::Instance().IsDead() || Player::Instance().IsDead())
		{
			bool playerDead = Player::Instance().IsDead() ? true : false;
			UI::Instance().GameClear(rc, elapsedTime, playerDead);
		}
	}
}

SceneGame::CameraPose SceneGame::MakeBehindCamera(const DirectX::XMFLOAT3& pos, float yaw, float distance,float Height)
{
	const float fx = std::sin(yaw);
	const float fz = std::cos(yaw);

	cameraPose.eye = {
		pos.x - fx * distance,
		pos.y + Height,
		pos.z - fz * distance
	};

	cameraPose.focus = {
		pos.x + fx * 0.5f,
		pos.y + Height,
		pos.z + fz * 0.5f
	};

	return cameraPose;
}

DirectX::XMFLOAT3 RotateOrbitEye(const DirectX::XMFLOAT3& eye,const DirectX::XMFLOAT3& center,
	float degrees,float endHeight)
{
	const float rad = DirectX::XMConvertToRadians(degrees);

	const float dx = eye.x - center.x;
	const float dz = eye.z - center.z;

	return {
		center.x + dx * cosf(rad) + dz * sinf(rad),
		endHeight,
		center.z - dx * sinf(rad) + dz * cosf(rad)
	};
}

CutsceneData SceneGame::CreateEntranceCutscene()
{
	CutsceneData data;
	data.duration = 21.0f;

	//Player
	const auto player = Player::Instance().GetPosition();
	const float yaw = Player::Instance().GetFacingYaw();
	const float fx = sinf(yaw);
	const float fz = cosf(yaw);

	// Player が前へ進む
	DirectX::XMFLOAT3 playerEndPos = {
		player.x + fx * 4.0f,
		player.y,
		player.z + fz * 4.0f
	};

	m_entranceEndPos = playerEndPos;
	m_entranceEndYaw = yaw;

	// Player Position Track
	CutsceneActorTrack playerTrack;
	playerTrack.keys = {
		{ 0.0f, player, yaw },
		{ 3.0f, player, yaw },
		{ 7.0f, playerEndPos, yaw },
	};

	playerTrack.apply =
		[](const DirectX::XMFLOAT3& position, float angle)
		{
			Player::Instance().SetCinematicTransform(position, angle);
		};

	data.actorTracks.push_back(std::move(playerTrack));

	//boss
	const auto boss = Boss::Instance().GetPosition();
	DirectX::XMFLOAT3 bossEye = {
		boss.x - fx * 3.0f,
		player.y + 0.5f,
		boss.z - fz * 3.0f
	};

	DirectX::XMFLOAT3 bossFocus = { boss.x, player.y + 1.5f, boss.z };
	DirectX::XMFLOAT3 orbitCenter = { boss.x,boss.y + 1.0f,boss.z };

	// Boss の正面から側面へ（90°、同時に上昇）
	const auto orbit90Eye = RotateOrbitEye(bossEye, orbitCenter, 90.0f, bossEye.y + 1.5f);

	// Boss の背後（180° の位置）
	const auto bossBackEye = RotateOrbitEye(bossEye, orbitCenter, 180.0f, 3.0f);

	// 背後から反対方向へ 180° 回転し、正面に戻る
	const auto bossReturnEye = RotateOrbitEye(bossBackEye, orbitCenter, -180.0f, bossEye.y);

	// Camera Track
	const auto startCam = MakeBehindCamera(player, yaw);
	const auto endCam = MakeBehindCamera(playerEndPos, yaw);

	const auto BossCam = MakeBehindCamera(boss, yaw);

	data.cameraKeys = {
		{ 0.0f, startCam.eye, startCam.focus, 60.0f },
		{ 3.0f, startCam.eye, startCam.focus, 60.0f },
		{ 7.0f, endCam.eye, endCam.focus, 60.0f },
		{ 8.0f, bossEye, bossFocus, 70.0f },
		{ 11.0f, bossEye, bossFocus, 70.0f },
		{ 14.0f, orbit90Eye, bossFocus, 70.0f,CameraKeyMode::Orbit,orbitCenter,90.0f },
		{ 14.1f, bossBackEye, bossFocus, 70.0f,CameraKeyMode::Cut },
		{ 14.5f, bossBackEye, bossFocus, 70.0f },
		{ 17.5f, bossReturnEye, bossFocus, 70.0f, CameraKeyMode::Orbit,orbitCenter,180.0f },
		{ 19.5f, bossEye, bossFocus, 70.0f },
		{ 21.0f, endCam.eye, endCam.focus, 60.0f },
	};

	// Event Track timeline
	data.events = {
		{ 0.0f, []()
			{
				UI::Instance().SetfilmBarUpdate(true);
			}
		},
		{ 1.0f, []()
			{
				Stage::Instance().BeginOpenDoor();
				UI::Instance().SetfilmBarUpdate(false);
			}
		},

		{ 3.0f, []()
			{
				Player::Instance().PlayCutsceneAnimation("Walk");
			}
		},

		{ 5.0f, []()
			{
				Stage::Instance().BeginCloseDoor();
			}
		},

		{ 7.0f, []()
			{
				Player::Instance().PlayCutsceneAnimation("Idle");
			}
		},

		{ 7.5f, []()
			{
				Boss::Instance().StartEntrance();
			}
		},

		{ 17.7f, []()
			{
				Boss::Instance().PlayCutsceneAnimation("Roar");
			}
		},

		{ 20.5f, []()
			{
				UI::Instance().SetfilmBarUpdate(true);
			}
		}	
	};

	return data;
}

void SceneGame::UpdateEntranceCutscene(float elapsedTime)
{
	if (m_cutscene.IsPlaying())
	{
		m_cutscene.Update(elapsedTime);
	}
	

	Player::Instance().Update(elapsedTime);
	Boss::Instance().Update(elapsedTime);
	Stage::Instance().Update(elapsedTime);

	if (!m_cutscene.IsPlaying())
	{
		FinishEntranceCutscene();
		m_introActive = false;
	}
}

void SceneGame::FinishEntranceCutscene()
{
	Player::Instance().PlayCutsceneAnimation("Idle");
	Player::Instance().SetCutsceneMode(false);
	Boss::Instance().SetCutsceneMode(false);
	Stage::Instance().SetDoorCollision(true);

	CameraController::Instance().SetCharacter(Player::Instance().GetPosition());
	CameraController::Instance().ResumeFromCutscene(Player::Instance().GetFacingYaw());
}

void SceneGame::SkipEntranceCutscene()
{
	if (!m_cutscene.IsPlaying())
		return;

	m_cutscene.Stop();

	Stage::Instance().CloseDoorImmediately();

	Player::Instance().SetCinematicTransform(m_entranceEndPos,m_entranceEndYaw);

	Boss::Instance().CompleteEntranceImmediately();

	const auto cam = MakeBehindCamera(m_entranceEndPos,m_entranceEndYaw);

	Camera::Instance().SetLookAt(cam.eye,cam.focus,{ 0, 1, 0 });
	m_introActive = false;
	FinishEntranceCutscene();
}

void SceneGame::LightSetting()
{
	// 平行光源を追加
	{
		mainDirectionalLight = new Light(LightType::Directional);
		mainDirectionalLight->SetDirection({ -1, -1, -0.5 });
		LightManager::Instance().Register(mainDirectionalLight);
	}

#if 0

	Light* pointlight[32];
	// 点光源を追加
	{
		for (int i = 0; i < 1; i++)
		{
			pointlight[i] = new Light(LightType::Point);
			pointlight[i]->SetPosition(DirectX::XMFLOAT3(-173, 82, 174));
			//pointlight[i]->SetPosition(DirectX::XMFLOAT3(0, 10, 0));
			pointlight[i]->SetColor(DirectX::XMFLOAT4(1, 0, 0, 1));
			pointlight[i]->SetRange(180.0f);
			LightManager::Instance().Register(pointlight[i]);
		}
	}

	Light* spotlight[32];
	// スポットライトの追加
	{
		for (int i = 0; i < 1; i++)
		{
			spotlight[i] = new Light(LightType::Spot);
			spotlight[i]->SetPosition(DirectX::XMFLOAT3(20 + i * 30.0f, 10, 0));
			spotlight[i]->SetColor(DirectX::XMFLOAT4(1, 1, 0, 1));
			spotlight[i]->SetDirection(DirectX::XMFLOAT3(+1, -1, 0));
			spotlight[i]->SetRange(40.0f);
			LightManager::Instance().Register(spotlight[i]);
		}
	}
#endif // 0

}

void SceneGame::SetRenderTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv)
{
	ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();

	FLOAT color[] = { 0.0f, 0.0f, 0.5f, 1.0f };	// RGBA(0.0～1.0)
	dc->ClearRenderTargetView(rtv, color);
	dc->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	dc->OMSetRenderTargets(1, &rtv, dsv);
}

void SceneGame::RenderDebug(const RenderContext& rc, ShapeRenderer* shapeRenderer)
{
	Player::Instance().RenderDebugPrimitive(rc, shapeRenderer);
	Boss::Instance().RenderDebugPrimitive(rc, shapeRenderer);
	Stage::Instance().RenderDebugPrimitive(rc, shapeRenderer);
}

// GUI描画
void SceneGame::DrawGUI()
{
	static float ImGuiAlpha = 0.5f;
	ImGui::SetNextWindowBgAlpha(ImGuiAlpha);
	ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_None);
	ImGui::DragFloat("ImGui_Alpha", &ImGuiAlpha, 0.01, 0.0f, 1.0f);
	DrawEntranceCameraEditor();
	if (ImGui::CollapsingHeader("Camera"))
	{
		DirectX::XMFLOAT3 eye = Camera::Instance().GetEye();
		DirectX::XMFLOAT3 focus = Camera::Instance().GetFocus();

		ImGui::DragFloat3("eye", &eye.x);
		ImGui::DragFloat3("focus", &focus.x);
		ImGui::DragFloat("bossLockHeight", &bossLockHeight);
		ImGui::DragFloat("bossFramingRadius", &bossFramingRadius);
		CameraController::Instance().DrawDebugGUI();
	}
	if (ImGui::CollapsingHeader("Free Camera"))
	{
		freecameraController.DrawDebugGUI();
		ImGui::Checkbox("FreeCam", &m_FreeCam);
	}

	if (ImGui::CollapsingHeader("Player"))
		Player::Instance().DrawDebugGUI();

	if (ImGui::CollapsingHeader("Boss"))
		Boss::Instance().DrawDebugGUI();

	if (ImGui::CollapsingHeader("Stage/SkyBox"))
		Stage::Instance().DrawDebugGUI();

	if (ImGui::CollapsingHeader("Effect"))
		EffectSystem::Instance().DrawDebugGUI();

	
	if (ImGui::CollapsingHeader("Light"))
		LightManager::Instance().DrawDebugGUI();

	if (ImGui::CollapsingHeader("ShadowMap"))
		shadowmapRenderer->DrawDebugGUI();

	if (ImGui::CollapsingHeader("PostProcess"))
		postprocessingRenderer->DrawDebugGUI();

	if (ImGui::CollapsingHeader("Sound"))
		AudioManager::Instance().DrawDebugGUI();

	if (ImGui::CollapsingHeader("Editor"))
	{
		if (ImGui::Button("Animation Editor"))
			editorParms.m_showAnimationEditors = !editorParms.m_showAnimationEditors;
		if (editorParms.m_showAnimationEditors)
		{
			if (ImGui::Button("Player Editor")) editorParms.m_playerEditorOpen = !editorParms.m_playerEditorOpen;
			ImGui::SameLine();
			if (ImGui::Button("Boss Editor")) editorParms.m_bossEditorOpen = !editorParms.m_bossEditorOpen;
		}
	}

	if (ImGui::CollapsingHeader(reinterpret_cast<const char*>(u8"リソース管理")))
	{
		static char modelPath[256] = "Data/Model/Stage/terrain1.glb";
		static double loadTime = -1.0;
		static std::string loadResult = "";

		ImGui::InputText("Path", modelPath, sizeof(modelPath));

		if (ImGui::Button("Load"))
		{
			auto start = std::chrono::high_resolution_clock::now();

			ID3D11Device* device = Graphics::Instance().GetDevice();

			static std::shared_ptr<Model> cachedModel; // ← static で保持
			cachedModel = ResourceManager::Instance().LoadModel(device, modelPath);

			auto end = std::chrono::high_resolution_clock::now();
			loadTime = std::chrono::duration<double, std::milli>(end - start).count();

			loadResult = (loadTime < 1.0) ? "Cache Hit" : "Newly Loaded";
		}

		if (loadTime >= 0)
		{
			ImGui::Text("Loading Time: %.2f ms", loadTime);
			ImGui::Text("Result: %s", loadResult.c_str());
		}
	}
	if (ImGui::CollapsingHeader("UI"))
		UI::Instance().DrawDebugGUI();
	ImGui::End();

	UpdateEditorMode();
}

void SceneGame::UpdateEditorMode()
{
	const bool wasPlayerPreview = Player::Instance().IsAnimationPreview();
	const bool wasBossPreview = Boss::Instance().IsAnimationPreview();
	auto& player = Player::Instance();
	auto& boss = Boss::Instance();
	
	if (editorParms.m_playerEditorOpen)
		playerAnimationEditor.Draw(player.GetAnimationController(),
			"Data/Json/PlayerAnim.json", &editorParms.m_playerEditorOpen);
	if (editorParms.m_bossEditorOpen)
		bossAnimationEditor.Draw(boss.GetAnimationController(),
			"Data/Json/BossAnim.json", &editorParms.m_bossEditorOpen);
	if (!editorParms.m_playerEditorOpen) playerAnimationEditor.StopPreview();
	if (!editorParms.m_bossEditorOpen) bossAnimationEditor.StopPreview();

	bool playerPreview = player.IsAnimationPreview();
	bool bossPreview = boss.IsAnimationPreview();
	if (editorParms.m_playerEditorOpen || editorParms.m_playerEditorWasOpen)
		playerPreview = editorParms.m_playerEditorOpen &&
		playerAnimationEditor.IsPreviewing(player.GetAnimationController());
	if (editorParms.m_bossEditorOpen || editorParms.m_bossEditorWasOpen)
		bossPreview = editorParms.m_bossEditorOpen &&
		bossAnimationEditor.IsPreviewing(boss.GetAnimationController());
	editorParms.m_playerEditorWasOpen = editorParms.m_playerEditorOpen;
	editorParms.m_bossEditorWasOpen = editorParms.m_bossEditorOpen;

	const bool wasPreview = wasPlayerPreview || wasBossPreview;
	const bool nowPreview = playerPreview || bossPreview;
	if (wasPreview != nowPreview)
	{
		if (nowPreview)
		{
			player.PrepareAnimationPreview();
			boss.PrepareAnimationPreview();
			if (!playerPreview) player.FinishAnimationPreview();
		}
		else
		{
			player.FinishAnimationPreview();
			boss.FinishAnimationPreview();
		}
	}
	else if (nowPreview)
	{
		if (!wasPlayerPreview && playerPreview) player.PrepareAnimationPreview();
		else if (wasPlayerPreview && !playerPreview) player.FinishAnimationPreview();
		if (!wasBossPreview && bossPreview) boss.PrepareAnimationPreview();
		else if (wasBossPreview && !bossPreview) boss.FinishAnimationPreview();
	}
	player.SetAnimationPreview(playerPreview);
	boss.SetAnimationPreview(bossPreview);
}

void SceneGame::DrawEntranceCameraEditor()
{
	if (!ImGui::CollapsingHeader("Entrance Cutscene") || m_cutscene.GetCameraKeys().empty())
		return;

	const auto& keys = m_cutscene.GetCameraKeys();
	const float duration = m_cutscene.GetDuration();
	const int lastFrame = static_cast<int>(std::lround(duration * TimelineFps));
	ImGui::Text("Playback: %.2f / %.2f s", m_cutscene.GetTime(), duration);

	if (!m_cameraBeforePreview)
	{
		if (ImGui::Button("Edit Camera"))
		{
			m_cameraBeforePreview = Camera::Instance();
			m_previewFrame = m_introActive
				? static_cast<int>(std::lround(m_cutscene.GetTime() * TimelineFps))
				: 0;
			LoadEntranceCameraDraft();
		}
		return;
	}

	if (ImGui::Button(m_introActive ? "Resume Cutscene" : "Back to Game"))
	{
		Camera::Instance() = *m_cameraBeforePreview;
		m_cameraBeforePreview.reset();
		m_previewFreeCam = false;
		return;
	}

	if (ImGui::SliderInt("Frame", &m_previewFrame, 0, lastFrame, "%d", ImGuiSliderFlags_AlwaysClamp))
		LoadEntranceCameraDraft();

	ImGui::Text("%.3f s  |  60 fps timeline", m_cameraDraft.time);
	ImGui::TextDisabled("Camera preview. Actors and events stay paused.");

	if (ImGui::BeginCombo("Jump to Key", "Select time"))
	{
		for (size_t i = 0; i < keys.size(); ++i)
		{
			ImGui::PushID(static_cast<int>(i));
			char label[48];
			std::snprintf(label, sizeof(label), "Frame %ld  (%.3f s)",
				std::lround(keys[i].time * TimelineFps), keys[i].time);
			if (ImGui::Selectable(label, keys[i].time == m_cameraDraft.time))
			{
				m_previewFrame = static_cast<int>(std::lround(keys[i].time * TimelineFps));
				m_cameraDraft = keys[i];
				m_previewFreeCam = false;
			}
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}

	if (ImGui::Checkbox("Free Camera", &m_previewFreeCam) && m_previewFreeCam)
		CutsceneDirector::ApplyCamera(m_cameraDraft);

	if (m_previewFreeCam)
	{
		ImGui::TextUnformatted("Right mouse: look  |  I/J/K/L: move  |  U/O: up/down");
	}
	else
	{
		float eye[] = { m_cameraDraft.eye.x, m_cameraDraft.eye.y, m_cameraDraft.eye.z };
		float focus[] = { m_cameraDraft.focus.x, m_cameraDraft.focus.y, m_cameraDraft.focus.z };
		if (ImGui::DragFloat3("Eye", eye, 0.05f))
			m_cameraDraft.eye = { eye[0], eye[1], eye[2] };
		if (ImGui::DragFloat3("Focus", focus, 0.05f))
			m_cameraDraft.focus = { focus[0], focus[1], focus[2] };
		ImGui::DragFloat("FOV", &m_cameraDraft.fov, 0.25f, 20.0f, 100.0f,
			"%.1f deg", ImGuiSliderFlags_AlwaysClamp);
	}

	int transition = static_cast<int>(m_cameraDraft.mode);
	if (ImGui::Combo("Into This Key", &transition, "Blend\0Cut\0Orbit\0"))
	{
		m_cameraDraft.mode = static_cast<CameraKeyMode>(transition);
		if (m_cameraDraft.mode == CameraKeyMode::Orbit)
			m_cameraDraft.orbitCenter = m_cameraDraft.focus;
	}

	if (m_cameraDraft.mode == CameraKeyMode::Orbit && !m_previewFreeCam)
	{
		float center[] = { m_cameraDraft.orbitCenter.x, m_cameraDraft.orbitCenter.z };
		const bool centerChanged = ImGui::DragFloat2("Orbit Center X/Z", center, 0.05f);
		const bool angleChanged = ImGui::DragFloat("Orbit Angle", &m_cameraDraft.orbitDegrees,
			1.0f, 0.0f, 0.0f, "%.1f deg");
		if (centerChanged || angleChanged)
		{
			m_cameraDraft.orbitCenter.x = center[0];
			m_cameraDraft.orbitCenter.z = center[1];
			m_cameraDraft.eye = m_cutscene.GetOrbitEndEye(m_cameraDraft);
		}
	}

	if (ImGui::Button(m_previewFreeCam ? "Capture & Set Key" : "Set Key"))
	{
		if (m_previewFreeCam)
		{
			auto& camera = Camera::Instance();
			m_cameraDraft.eye = camera.GetEye();
			m_cameraDraft.focus = camera.GetFocus();
			m_cameraDraft.fov = DirectX::XMConvertToDegrees(camera.GetFovY());
			m_previewFreeCam = false;
		}
		m_cameraDraft = m_cutscene.SetCameraKey(m_cameraDraft);
	}

	ImGui::SameLine();
	if (ImGui::Button("Copy Camera Keys"))
	{
		std::ostringstream code;
		code.imbue(std::locale::classic());
		code << std::showpoint << std::setprecision(std::numeric_limits<float>::max_digits10);
		code << "data.cameraKeys = {\n";
		for (const auto& key : keys)
		{
			code << "    { " << key.time << "f, { "
				<< key.eye.x << "f, " << key.eye.y << "f, " << key.eye.z << "f }, { "
				<< key.focus.x << "f, " << key.focus.y << "f, " << key.focus.z << "f }, "
				<< key.fov << "f, CameraKeyMode::";
			switch (key.mode)
			{
			case CameraKeyMode::Blend:
				code << "Blend";
				break;
			case CameraKeyMode::Cut:
				code << "Cut";
				break;
			case CameraKeyMode::Orbit:
				code << "Orbit, { " << key.orbitCenter.x << "f, "
					<< key.orbitCenter.y << "f, " << key.orbitCenter.z << "f }, "
					<< key.orbitDegrees << "f";
				break;
			}
			code << " },\n";
		}
		code << "};";
		ImGui::SetClipboardText(code.str().c_str());
	}
}

void SceneGame::LoadEntranceCameraDraft()
{
	const float time = (std::min)(m_previewFrame / TimelineFps, m_cutscene.GetDuration());
	if (const auto pose = m_cutscene.SampleCamera(time))
	{
		m_cameraDraft = *pose;
		if (m_cameraDraft.time != time)
			m_cameraDraft.mode = CameraKeyMode::Blend;
		m_cameraDraft.time = time;
	}
	m_previewFreeCam = false;
}
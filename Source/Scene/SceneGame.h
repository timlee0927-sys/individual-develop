#pragma once

#include "Animation/AnimationEditor.h"
#include "Camera/camera.h"
#include "Camera/cameracontroller.h"
#include "Camera/Cutscene.h"
#include "Camera/FreeCameraController.h"

#include "Character/AttackDatabase.h"
#include "Effect/PostprocessingRenderer.h"
#include "Scene/Scene.h"
#include "Shader/Light.h"
#include "Shader/ShadowmapRender.h"
#include "System/RenderTarget.h"
#include <SDL3/SDL.h>
#include "GameMode.h"

// ゲームシーン
class SceneGame : public Scene
{
public:
	explicit SceneGame(GameMode mode = GameMode::Hard) : 
		m_mode(mode), m_modeConfig(GetGameModeConfig(mode)){}
	~SceneGame() override {};

	// 初期化
	void Initialize()override;

	// 終了化
	void Finalize() override;

	// 更新処理
	void Update(float elapsedTime)override;

	// 描画処理
	void Render(float elapsedTime)override;

	//Light
	void LightSetting();


    void SetRenderTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv);
	//Debug
	void RenderDebug(const RenderContext& rc, ShapeRenderer* shapeRenderer);
	void DrawGUI()override;
	void UpdateEditorMode();

private:
    AnimationEditor playerAnimationEditor{ AnimationEditor::Target::Player };
    AnimationEditor bossAnimationEditor{ AnimationEditor::Target::Enemy };
	AttackDatabase m_attackDatabase;
	//std::unique_ptr<CameraController> cameracontroller;
	FreeCameraController freecameraController;
	Light* mainDirectionalLight = nullptr;
	std::unique_ptr<ShadowmapRenderer>shadowmapRenderer;
	PostprocessingRenderer* postprocessingRenderer = nullptr;
	// オフスクリーンレンダリング用描画ターゲット
	std::shared_ptr<RenderTarget> renderTarget;
	std::shared_ptr<DepthStencil> depthStencil;

	//Camera
	bool m_FreeCam = false;

	//lock on
	float bossLockHeight = 1.0f;
	float bossFramingRadius = 0.5f;

	//CutScene
	CutsceneDirector m_cutscene;
	bool m_introActive = false;

	struct CameraPose
	{
		DirectX::XMFLOAT3 eye;
		DirectX::XMFLOAT3 focus;
	}cameraPose;

	//Editor
	struct AnimationEditorParms
	{
		bool m_showAnimationEditors = false;
		bool m_playerEditorOpen = false;
		bool m_bossEditorOpen = false;
		bool m_playerEditorWasOpen = false;
		bool m_bossEditorWasOpen = false;
	}editorParms;

	//CutScene Camera Editor
	std::optional<Camera> m_cameraBeforePreview;
	CutsceneCameraKey m_cameraDraft;
	int m_previewFrame = 0;
	bool m_previewFreeCam = false;
	static constexpr float TimelineFps = 60.0f;

	DirectX::XMFLOAT3 m_entranceEndPos{};
	float m_entranceEndYaw = 0.0f;

	
private:
	CutsceneData CreateEntranceCutscene();
	void UpdateEntranceCutscene(float elapsedTime);
	void FinishEntranceCutscene();
	void SkipEntranceCutscene();
	CameraPose MakeBehindCamera(const DirectX::XMFLOAT3& pos, float yaw, float distance = 2.5f,float Height = 1.0f);

	void DrawEntranceCameraEditor();
	void LoadEntranceCameraDraft();

	const GameMode m_mode;
	const GameModeConfig m_modeConfig;
};


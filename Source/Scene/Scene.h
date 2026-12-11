#pragma once
#include "System/ShapeRenderer.h"
#include "System/RenderContext.h"
#include "System/AudioManager.h"

// シーン基底
class Scene
{
public:
	Scene() = default;
	virtual ~Scene() = default;

	virtual void Initialize() {}
	virtual void Finalize() {}

	// 更新処理
	virtual void Update(float elapsedTime) {}

	// 描画処理
	virtual void Render() {}
	virtual void Render(float elapsedTime) {}

	virtual void RenderDebug(const RenderContext& rc, ShapeRenderer* shapeRenderer) {}

	// GUI描画処理
	virtual void DrawGUI() {}

	bool IsReady() const { return m_ready; }
	void SetReady() { m_ready = true; }

	enum class level
	{
		weak,
		hard
    };
    int gamelevel = static_cast<int>(level::weak);

private:
	bool m_ready = false;
};

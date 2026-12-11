#pragma once
#include "System/Sprite.h"
#include "System/RenderContext.h"
#include "System/Model.h"
#include <memory>

class ModelShader
{
public:
	ModelShader() {}
	virtual ~ModelShader() {}

	// 開始処理
	virtual void Begin(const RenderContext& rc) = 0;

	// 更新処理
	virtual void Update(const RenderContext& rc, const Model::Mesh& mesh) = 0;

	// 終了処理
	virtual void End(const RenderContext& rc) = 0;
};

class SpriteShader
{
public:
	SpriteShader() {}
	virtual ~SpriteShader() {}

	// 開始処理
	virtual void Begin(const RenderContext& rc) = 0;

	// 更新処理
	virtual void Draw(const RenderContext& rc, const Sprite* sprite) = 0;

	// 終了処理
	virtual void End(const RenderContext& rc) = 0;
};

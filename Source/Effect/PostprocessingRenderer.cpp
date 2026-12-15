#include "PostprocessingRenderer.h"
#include "System/Graphics.h"
#include <imgui.h>
#include "Player/player.h"
#include "Boss/Boss.h"
#include "Shader/ColorGradingShader.h"
#include "Shader/GaussianBlurShader.h"
#include "Shader/LuminanceExtractionShader.h"
#include "Shader/BloomAdaptionShader.h"
#include "Shader/FinalpassShader.h"

#include "System/Input.h"
#include <algorithm>
PostprocessingRenderer::PostprocessingRenderer(ID3D11Device* device)
{

	renderSprite = std::make_unique<Sprite>();

	shaders[static_cast<int>(SpriteShaderId::ColorGrading)] = std::make_unique<ColorGradingShader>(device);
    shaders[static_cast<int>(SpriteShaderId::GaussianBlur)] = std::make_unique<GaussianBlurShader>(device);
	shaders[static_cast<int>(SpriteShaderId::LuminanceExtraction)] = std::make_unique<LuminanceExtractionShader>(device);
	shaders[static_cast<int>(SpriteShaderId::BloomAdaption)] = std::make_unique<BloomAdaptionShader>(device);
	shaders[static_cast<int>(SpriteShaderId::Finalpass)] = std::make_unique<FinalpassShader>(device);

	Graphics& graphics = Graphics::Instance();
	{
		UINT width = static_cast<UINT>(graphics.GetScreenWidth()) / 2;
		UINT height = static_cast<UINT>(graphics.GetScreenHeight()) / 2;

		// 高輝度抽出用描画ターゲットを生成
		workRenderTargets[0] = std::make_unique<RenderTarget>(width, height, DXGI_FORMAT_R8G8B8A8_UNORM);
		workRenderTargets[1] = std::make_unique<RenderTarget>(width, height, DXGI_FORMAT_R8G8B8A8_UNORM);
	}
	
}

void PostprocessingRenderer::Reset()
{
	sceneData = {};
	colorGradingData = ColorGradingData{};
	bloomData = BloomData{};
	radialBlurData = RadialBlurData{};
	vignetteData = VignetteData{};
	glitchNoiseData = GlitchNoiseData{};
	defaultColorGradingData = colorGradingData;
	defaultBloomData = bloomData;
	defaultRadialBlurData = radialBlurData;
	defaultVignetteData = vignetteData;
	defaultGlitchData = glitchNoiseData;
	currentImpulse = PostProcessImpulse{};
	isDefaultSaved = false;
}

void PostprocessingRenderer::TriggerImpulse(const PostProcessImpulse& impulse)
{
	currentImpulse = impulse;
	currentImpulse.timer = (std::max)(0.0f, impulse.duration);
	isDefaultSaved = false;
}

void PostprocessingRenderer::Update(float elapsedTime)
{
	// Glitch の時間を加算
	const float dt = (std::max)(0.0f, elapsedTime);
	const float glitchTime = glitchNoiseData.time + dt;

	colorGradingData = defaultColorGradingData;
	bloomData = defaultBloomData;
	radialBlurData = defaultRadialBlurData;
	vignetteData = defaultVignetteData;
	glitchNoiseData = defaultGlitchData;
	glitchNoiseData.time = glitchTime;
	isDefaultSaved = false;

	/*if (currentImpulse.timer <= 0.0f || currentImpulse.duration <= 0.0f)
		return;*/

	currentImpulse.timer = (std::max)(0.0f, currentImpulse.timer - dt);
	
	if (currentImpulse.colorHueShift.has_value())
	{
		defaultColorGradingData.hueShift = currentImpulse.colorHueShift.value();;
	}
	
	// Impulse の衝撃処理を実行
	if (currentImpulse.timer > 0.0f)
	{
		currentImpulse.timer -= elapsedTime;
		float progress = (std::max)(0.0f, currentImpulse.timer / currentImpulse.duration);
		float weight = progress * progress; 

		if (currentImpulse.colorSaturation.has_value())
		{
			float target = currentImpulse.colorSaturation.value();
			colorGradingData.saturation = std::lerp(defaultColorGradingData.saturation, target, weight);
		}
		if (currentImpulse.colorBrightness.has_value())
		{
			colorGradingData.brightness = currentImpulse.colorBrightness.value();
		}
		// Bloom 
		if (currentImpulse.bloomIntensity.has_value())
		{
			float targetbloom = currentImpulse.bloomIntensity.value();
			bloomData.luminanceExtractionData.intensity = std::lerp(defaultBloomData.luminanceExtractionData.intensity, targetbloom, weight);
		}
		if (currentImpulse.bloomThreshold.has_value())
		{
			float targetbloom = currentImpulse.bloomThreshold.value();
			bloomData.luminanceExtractionData.threshold = std::lerp(defaultBloomData.luminanceExtractionData.threshold, targetbloom, weight);
		}
		// Radial Blur
		if (currentImpulse.radialBlurPosition.has_value())
		{
			radialBlurData.Position = currentImpulse.radialBlurPosition.value();;
		}
		if (currentImpulse.radialBlurStrength.has_value())
		{
			float targetBlur = currentImpulse.radialBlurStrength.value();
			radialBlurData.strength = std::lerp(defaultRadialBlurData.strength, targetBlur, weight);;
		}
		if (currentImpulse.radialBlurRadius.has_value())
		{
			float targetBlur = currentImpulse.radialBlurRadius.value();
			radialBlurData.radius = std::lerp(defaultRadialBlurData.radius, targetBlur, weight);
		}

		// Vignette
		if (currentImpulse.vignetteColor.has_value())
		{
			vignetteData.color = currentImpulse.vignetteColor.value();
		}
		if (currentImpulse.vignetteStrength.has_value())
		{
			float targetVignette = currentImpulse.vignetteStrength.value();
			vignetteData.intensity = std::lerp(defaultVignetteData.intensity, targetVignette, weight);
		}

		// Glitch Noise
		if (currentImpulse.glitchIntensity.has_value())
		{
			float targetGlitch = currentImpulse.glitchIntensity.value();
			glitchNoiseData.intensity = std::lerp(defaultGlitchData.intensity, targetGlitch, weight);
		}
	}
	else if (isDefaultSaved)
	{
		// 衝撃終了後、元の初期値に戻す
		colorGradingData = defaultColorGradingData;
		bloomData.luminanceExtractionData = defaultBloomData.luminanceExtractionData;
		radialBlurData = defaultRadialBlurData;
		vignetteData = defaultVignetteData;
		glitchNoiseData = defaultGlitchData;
		isDefaultSaved = false;
	}
}

void PostprocessingRenderer::Render(ID3D11DeviceContext* deviceContext)
{

	Graphics& graphics = Graphics::Instance();

	// 現在設定されているバッファを退避して初期化しておく
	UINT cachedViewportCount{ D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE };
	D3D11_VIEWPORT	cachedViewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView>	cachedRenderTargetView;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView>	cachedDepthStencilView;
	{
		deviceContext->RSGetViewports(&cachedViewportCount, cachedViewports);
		deviceContext->OMGetRenderTargets(1
			, cachedRenderTargetView.ReleaseAndGetAddressOf()
			, cachedDepthStencilView.ReleaseAndGetAddressOf());
	}

	RenderContext	rc;
	rc.deviceContext = deviceContext;
    rc.renderState = Graphics::Instance().GetRenderState();
	//	ブルーム適応
	{
		static	constexpr	int	LuminanceExtractIndex = 0;
		static	constexpr	int	GaussianFilterIndex = 1;

		//	描画コンテキスト設定
		rc.luminanceExtractionData = bloomData.luminanceExtractionData;
		rc.gaussianFilterData = bloomData.gaussianFilterData;
		rc.gaussianFilterData.textureSize.x = static_cast<float>(workRenderTargets[0]->GetWidth());
		rc.gaussianFilterData.textureSize.y = static_cast<float>(workRenderTargets[0]->GetHeight());
		//	高輝度抽出用バッファに描画先を変更して高輝度抽出
		{
			//	描画先を変更
			ID3D11RenderTargetView* rtv = workRenderTargets[LuminanceExtractIndex]->GetRenderTargetView().Get();
			FLOAT color[] = { 0.0f, 0.0f, 0.0f, 0.0f };
			rc.deviceContext->ClearRenderTargetView(rtv, color);
			rc.deviceContext->OMSetRenderTargets(1, &rtv, nullptr);
			D3D11_VIEWPORT	viewport{};
			viewport.Width = static_cast<float>(workRenderTargets[LuminanceExtractIndex]->GetWidth());
			viewport.Height = static_cast<float>(workRenderTargets[LuminanceExtractIndex]->GetHeight());
			viewport.MinDepth = 0.0f;
			viewport.MaxDepth = 1.0f;
			rc.deviceContext->RSSetViewports(1, &viewport);;

			//	高輝度抽出処理
			SpriteShader* shader = shaders[static_cast<int>(SpriteShaderId::LuminanceExtraction)].get();

			shader->Begin(rc);

			//	描画対象を変更
			renderSprite->SetShaderResourceView(sceneData.rt->GetShaderResourceView(),
				sceneData.rt->GetWidth(),sceneData.rt->GetHeight());

			renderSprite->Update(0, 0, viewport.Width, viewport.Height,
				0, 0, static_cast<float>(sceneData.rt->GetWidth()), static_cast<float>(sceneData.rt->GetHeight()),
				0,
				1, 1, 1, 1);

			shader->Draw(rc, renderSprite.get());
			shader->End(rc);
		}

		// 抽出した高輝度描画対称をぼかして書き込む
		{
			//	描画先を変更
			ID3D11RenderTargetView* rtv = workRenderTargets[GaussianFilterIndex]->GetRenderTargetView().Get();
			FLOAT color[] = { 0.0f, 0.0f, 0.0f, 0.0f };
			rc.deviceContext->ClearRenderTargetView(rtv, color);
			rc.deviceContext->OMSetRenderTargets(1, &rtv, nullptr);
			D3D11_VIEWPORT	viewport{};
			viewport.Width = static_cast<float>(workRenderTargets[GaussianFilterIndex]->GetWidth());
			viewport.Height = static_cast<float>(workRenderTargets[GaussianFilterIndex]->GetHeight());
			viewport.MinDepth = 0.0f;
			viewport.MaxDepth = 1.0f;
			rc.deviceContext->RSSetViewports(1, &viewport);

			//	高輝度抽出処理
			SpriteShader* shader = shaders[static_cast<int>(SpriteShaderId::GaussianBlur)].get();
			shader->Begin(rc);

			//	描画対象を変更
			renderSprite->SetShaderResourceView(workRenderTargets[LuminanceExtractIndex]->GetShaderResourceView(),
				workRenderTargets[LuminanceExtractIndex]->GetWidth(),
				workRenderTargets[LuminanceExtractIndex]->GetHeight());
			renderSprite->Update(0, 0, viewport.Width, viewport.Height,
				0, 0, static_cast<float>(workRenderTargets[LuminanceExtractIndex]->GetWidth()), static_cast<float>(workRenderTargets[LuminanceExtractIndex]->GetHeight()),
				0,1, 1, 1, 1);

			shader->Draw(rc, renderSprite.get());
			shader->End(rc);
		}

		//	シーンバッファに対して書き込む
		{
			D3D11_VIEWPORT	vp = {};
			vp.Width = sceneData.rt->GetWidth();
			vp.Height = sceneData.rt->GetHeight();
			vp.MinDepth = 0.0f;
			vp.MaxDepth = 1.0f;
			deviceContext->RSSetViewports(1, &vp);
			deviceContext->OMSetRenderTargets(1, sceneData.rt->GetRenderTargetView().GetAddressOf(), nullptr);
		}

		// シーンに対して合成パス
		{
			//	高輝度抽出処理
			SpriteShader* shader = shaders[static_cast<int>(SpriteShaderId::BloomAdaption)].get();
			shader->Begin(rc);

			renderSprite->SetShaderResourceView(
				workRenderTargets[GaussianFilterIndex]->GetShaderResourceView(),
				workRenderTargets[GaussianFilterIndex]->GetWidth(),
				workRenderTargets[GaussianFilterIndex]->GetHeight());

			renderSprite->Update(
				0, 0,
				graphics.GetScreenWidth(),
				graphics.GetScreenHeight(),
				0, 0,
				static_cast<float>(workRenderTargets[GaussianFilterIndex]->GetWidth()),
				static_cast<float>(workRenderTargets[GaussianFilterIndex]->GetHeight()),
				0,
				1, 1, 1, 1);

			shader->Draw(rc, renderSprite.get());

			shader->End(rc);
		}
	}

	//	元のバッファに戻す
	{
		deviceContext->RSSetViewports(cachedViewportCount, cachedViewports);
		deviceContext->OMSetRenderTargets(1, cachedRenderTargetView.GetAddressOf(), cachedDepthStencilView.Get());
	}

	// 最終パス
	{
		//	高輝度抽出処理
		SpriteShader* shader = shaders[static_cast<int>(SpriteShaderId::Finalpass)].get();
		shader->Begin(rc);

		//	描画対象を変更
		renderSprite->SetShaderResourceView(sceneData.rt->GetShaderResourceView().Get(), sceneData.rt->GetWidth(), sceneData.rt->GetHeight());

		renderSprite->Update(0, 0, graphics.GetScreenWidth(), graphics.GetScreenHeight(),
			0, 0, static_cast<float>(sceneData.rt->GetWidth()), static_cast<float>(sceneData.rt->GetHeight()),
			0,
			1, 1, 1, 1);
		if (sceneData.ds)
		{
			rc.depthStencilSRV = sceneData.ds->GetShaderResourceView();
		}
		//	色調補正情報設定
		ColorGradingData grading = colorGradingData;

		rc.colorGradingData = grading;
		//	ラジアルブラー情報設定
		
		float screenWidth = Graphics::Instance().GetScreenWidth();
		float screenHeight = Graphics::Instance().GetScreenHeight();
		DirectX::XMFLOAT3 screenpos;
		Camera::Instance().WorldToScreen(&screenpos, radialBlurData.Position);

		RadialBlurData radialBlur = radialBlurData;

		bool isOnScreen =
			screenpos.z >= 0.0f && screenpos.z <= 1.0f &&
			screenpos.x >= 0.0f && screenpos.x <= screenWidth &&
			screenpos.y >= 0.0f && screenpos.y <= screenHeight;

		if (isOnScreen)
		{
			radialBlur.center = { screenpos.x / screenWidth, screenpos.y / screenHeight };
		}
		else
		{
			radialBlur.strength = 0.0f;
			radialBlur.radius = 0.0f;
		}

		rc.radialBlurData = radialBlur;

		//	ビネット情報設定
		rc.vignetteData = vignetteData;

		//	時間経過はテキトー
		glitchNoiseData.time += 1.0f / 60.0f;

		rc.glitchNoiseData = glitchNoiseData;


		shader->Draw(rc, renderSprite.get());

		shader->End(rc);
	}
}

//	シーン情報の設定
void PostprocessingRenderer::SetSceneData(SceneViewData sceneViewData)
{
	sceneData = sceneViewData;
}

//	デバッグ情報の表示
void PostprocessingRenderer::DrawDebugGUI()
{
	//if (ImGui::TreeNode("PostProcess"))
	{
		if (ImGui::TreeNode("Bloom"))
		{
			ImGui::DragFloat("threshold", &defaultBloomData.luminanceExtractionData.threshold, 0.01,0.0f, 1.0f);
			ImGui::DragFloat("intensity", &defaultBloomData.luminanceExtractionData.intensity, 0.1f,0.0f, 10.0f);
			ImGui::DragInt("kernelSize", &defaultBloomData.gaussianFilterData.kernelSize, 1,1, MaxKernelSize - 1);
			ImGui::DragFloat("deviation", &defaultBloomData.gaussianFilterData.deviation, 0.1f, 1.0f, 10.0f);
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("ColorGrading"))
		{
			ImGui::SliderFloat("hueShift", &defaultColorGradingData.hueShift, 0.0f, 360.0f);
			ImGui::SliderFloat("saturation", &defaultColorGradingData.saturation, 0.0f, 2.0f);
			ImGui::SliderFloat("brightness", &defaultColorGradingData.brightness, 0.0f, 2.0f);
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("RadialBlur"))
		{
			ImGui::DragFloat3("Position", &defaultRadialBlurData.Position.x, 0.1,0.0f);
			ImGui::DragFloat("strength", &defaultRadialBlurData.strength, 0.1f, 0.0f, 500.0f);
			ImGui::DragInt("samplingCount", &defaultRadialBlurData.samplingCount, 1.0f,0, 20);
			ImGui::DragFloat2("Screen UVpos", &defaultRadialBlurData.center.x, 0.1,0.0f, 1.0f);

			ImGui::DragFloat("radius", &defaultRadialBlurData.radius, 0.1f, 0.0f, 1000.0f);
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Blindness"))
		{
			ImGui::ColorEdit3("color", &defaultVignetteData.color.x,ImGuiColorEditFlags_Float);
			ImGui::SliderFloat2("center", &defaultVignetteData.center.x, 0, 1);
			ImGui::SliderFloat("intensity", &defaultVignetteData.intensity, 0.0f, +1.0f);
			ImGui::SliderFloat("smoothness", &defaultVignetteData.smoothness, 0.0f, +1.0f);

			ImGui::Checkbox("rounded", &defaultVignetteData.rounded);
			ImGui::SliderFloat("roundness", &defaultVignetteData.roundness, 0.0f, +1.0f);

			ImGui::Checkbox("iris", &defaultVignetteData.iris);

			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Glitch Noise"))
		{
			ImGui::SliderFloat("intensity", &defaultGlitchData.intensity, 0.0f, +1.0f);

			ImGui::SliderFloat("base intensity", &defaultGlitchData.baseIntensity, 0.0f, +1.0f);
			ImGui::SliderFloat("base fps", &defaultGlitchData.baseFps, 1, 120);
			ImGui::SliderFloat2("base amount", &defaultGlitchData.baseAmount.x, 0, 1280);
			ImGui::SliderFloat("ca intensity", &defaultGlitchData.caIntensity, 0.0f, +1.0f);
			ImGui::SliderFloat("ca fps", &defaultGlitchData.caFps, 1, 120);
			ImGui::SliderFloat3("ca color factor", &defaultGlitchData.caColorFactor.x, -1, 1);

			ImGui::SliderFloat("cs intensity", &defaultGlitchData.csIntensity, 0, 1);
			ImGui::SliderFloat2("cs color size", &defaultGlitchData.csSize.x, 0, 100);
			ImGui::TreePop();
		}

		
	}
}
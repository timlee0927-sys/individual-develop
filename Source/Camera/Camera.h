#pragma once

#include <DirectXMath.h>

// カメラ
class Camera
{
public:
	Camera();

	// 指定方向を向く
	void SetLookAt(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& focus, const DirectX::XMFLOAT3& up);

	// パースペクティブ設定
	void SetPerspectiveFov(float fovY, float aspect, float nearZ, float farZ);
	void SetRevPerspectiveFov(float fovY, float aspect, float nearZ, float farZ);
	void ScreenToWorld(DirectX::XMFLOAT3* worldPosition, const DirectX::XMFLOAT3& screenPosition);
	void WorldToScreen(DirectX::XMFLOAT3* screenPosition, const DirectX::XMFLOAT3& worldPosition);

	void MouseScreenToWorld(DirectX::XMFLOAT3& rayStart, DirectX::XMFLOAT3& rayEnd);
	// ビュー行列取得
	const DirectX::XMFLOAT4X4& GetView() const { return view; }

	// プロジェクション行列取得
	const DirectX::XMFLOAT4X4& GetProjection() const { return projection; }

	// 視点取得
	const DirectX::XMFLOAT3& GetEye() const { return eye; }

	// 注視点取得
	const DirectX::XMFLOAT3& GetFocus() const { return focus; }

	// 上方向取得
	const DirectX::XMFLOAT3& GetUp() const { return up; }

	// 前方向取得
	const DirectX::XMFLOAT3& GetFront() const { return front; }

	// 右方向取得
	const DirectX::XMFLOAT3& GetRight() const { return right; }

	// 視野角取得
	const	float& GetFovY() { return	fovY; }

	// アスペクト比取得
	const	float& GetAspect() { return	aspect; }

	// 近クリップ面までの距離を取得
	const	float& GetNearZ() { return	nearZ; }

	// 遠クリップ面までの距離をっ取得
	const	float& GetFarZ() { return	farZ; }

private:
	DirectX::XMFLOAT4X4		view;
	DirectX::XMFLOAT4X4		projection;

	DirectX::XMFLOAT3		eye;
	DirectX::XMFLOAT3		focus;

	DirectX::XMFLOAT3		up;
	DirectX::XMFLOAT3		front;
	DirectX::XMFLOAT3		right;

	float					fovY;
	float					aspect;
	float					nearZ;
	float					farZ;
public:
	static Camera& Instance()
	{
		static Camera camera;
		return camera;
	}
};

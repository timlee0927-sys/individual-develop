#include "Camera.h"
#include "System/Graphics.h"
// コンストラクタ
Camera::Camera()
{
	// カメラ設定
	SetPerspectiveFov(
		DirectX::XMConvertToRadians(45),	// 画角
		1280.0f / 720.0f,					// 画面アスペクト比
		1000.0f,								// ニアクリップ
		10.0f								// ファークリップ
	);
	SetLookAt(
		{ 0, 0, -5 },		// 視点
		{ 0, 0, 0 },		// 注視点
		{ 0, 1, 0 }			// 上ベクトル
	);
}

// 指定方向を向く
void Camera::SetLookAt(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& focus, const DirectX::XMFLOAT3& up)
{
	// 視点、注視点、上方向からビュー行列を作成
	DirectX::XMVECTOR Eye = DirectX::XMLoadFloat3(&eye);
	DirectX::XMVECTOR Focus = DirectX::XMLoadFloat3(&focus);
	DirectX::XMVECTOR Up = DirectX::XMLoadFloat3(&up);
	DirectX::XMMATRIX View = DirectX::XMMatrixLookAtLH(Eye, Focus, Up);
	DirectX::XMStoreFloat4x4(&view, View);

	// ビューを逆行列化し、ワールド行列に戻す
	DirectX::XMMATRIX World = DirectX::XMMatrixInverse(nullptr, View);
	DirectX::XMFLOAT4X4 world;
	DirectX::XMStoreFloat4x4(&world, World);

	// カメラの方向を取り出す
	this->right.x = world._11;
	this->right.y = world._12;
	this->right.z = world._13;

	this->up.x = world._21;
	this->up.y = world._22;
	this->up.z = world._23;

	this->front.x = world._31;
	this->front.y = world._32;
	this->front.z = world._33;

	// 視点、注視点を保存
	this->eye = eye;
	this->focus = focus;
}

// パースペクティブ設定
void Camera::SetPerspectiveFov(float fovY, float aspect, float nearZ, float farZ)
{
	// 画角、画面比率、クリップ距離からプロジェクション行列を作成
	DirectX::XMMATRIX Projection = DirectX::XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ);
	DirectX::XMStoreFloat4x4(&projection, Projection);

	//	パラメーターだけ保存
	this->fovY = fovY;
	this->aspect = aspect;
	this->nearZ = nearZ;
	this->farZ = farZ;
}

void Camera::SetRevPerspectiveFov(float fovY, float aspect, float nearZ, float farZ)
{
	// 画角、画面比率、クリップ距離からプロジェクション行列を作成
	DirectX::XMMATRIX reverseProj = DirectX::XMMatrixPerspectiveFovLH(fovY, aspect, farZ, nearZ);
	DirectX::XMStoreFloat4x4(&projection, reverseProj);

	//	パラメーターだけ保存
	this->fovY = fovY;
	this->aspect = aspect;
	this->nearZ = nearZ;
	this->farZ = farZ;
}

void Camera::ScreenToWorld(DirectX::XMFLOAT3* worldPosition, const DirectX::XMFLOAT3& screenPosition)
{
    float screenWidth = Graphics::Instance().GetScreenWidth();
    float screenHeight = Graphics::Instance().GetScreenHeight();

    float viewportX = 0.0f;
    float viewportY = 0.0f;
    float viewportW = screenWidth;
    float viewportH = screenHeight;
    float viewportMinZ = 0.0f;
    float viewportMaxZ = 1.0f;
    // ビュー行列
    DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&view);
    // プロジェクション行列
    DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&projection);
    // ワールド行列
    DirectX::XMMATRIX W = DirectX::XMMatrixIdentity();

    // スクリーン座標からNDC座標へ変換
    DirectX::XMVECTOR NDCPosition = DirectX::XMVectorSet(
        2.0f * (screenPosition.x - viewportX) / viewportW - 1.0f,
        1.0f - 2.0f * (screenPosition.y - viewportY) / viewportH,
        (screenPosition.z - viewportMinZ) / (viewportMaxZ - viewportMinZ),
        1.0f);
    // NDC座標からワールド座標へ変換
    DirectX::XMMATRIX WVP = W * V * P;
    DirectX::XMMATRIX IWVP = DirectX::XMMatrixInverse(nullptr, WVP);
    DirectX::XMVECTOR WPos = DirectX::XMVector3TransformCoord(NDCPosition, IWVP);
    DirectX::XMStoreFloat3(worldPosition, WPos);

}

void Camera::WorldToScreen(DirectX::XMFLOAT3* screenPosition, const DirectX::XMFLOAT3& worldPosition)
{
    float screenWidth = Graphics::Instance().GetScreenWidth();
    float screenHeight = Graphics::Instance().GetScreenHeight();

    // ビューポート
    float viewportX = 0.0f;
    float viewportW = screenWidth;
    float viewportH = screenHeight;
    float viewportY = 0.0f;
    float viewportMinZ = 0.0f;
    float viewportMaxZ = 1.0f;
    // ビュー行列
    DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&view);
    // プロジェクション行列
    DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&projection);
    // ワールド行列
    DirectX::XMMATRIX W = DirectX::XMMatrixIdentity();

    // ワールド座標からNDC座標へ変換
    DirectX::XMMATRIX WVP = W * V * P;
    DirectX::XMVECTOR NDCPosition = DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&worldPosition), WVP);
    DirectX::XMFLOAT3 ndcPosition;
    DirectX::XMStoreFloat3(&ndcPosition, NDCPosition);
    // NDC座標からスクリーン座標へ変換
    screenPosition->x = viewportX + (1.0f + ndcPosition.x) * viewportW * 0.5f;
    screenPosition->y = viewportY + (1.0f - ndcPosition.y) * viewportH * 0.5f;
    screenPosition->z = viewportMinZ + ndcPosition.z * (viewportMaxZ - viewportMinZ);

}

void Camera::MouseScreenToWorld(DirectX::XMFLOAT3& rayStart, DirectX::XMFLOAT3& rayEnd)
{
    float screenWidth = Graphics::Instance().GetScreenWidth();
    float screenHeight = Graphics::Instance().GetScreenHeight();

    // マウスカーソル位置の取得
    POINT cursor;
    ::GetCursorPos(&cursor);
    ::ScreenToClient(Graphics::Instance().GetWindowHandle(), &cursor);

    DirectX::XMMATRIX View = DirectX::XMLoadFloat4x4(&view);
    DirectX::XMMATRIX Projection = DirectX::XMLoadFloat4x4(&projection);
    DirectX::XMMATRIX World = DirectX::XMMatrixIdentity();

    //スクリーン座標の設定
    DirectX::XMVECTOR ScreenPositon, WorldPosition;
    DirectX::XMFLOAT3 screenPosition;
    screenPosition.x = static_cast<float>(cursor.x);
    screenPosition.y = static_cast<float>(cursor.y);

    // スクリーン座標をワールド座標に変換、レイの始点を計算
    screenPosition.z = 0.0f;
    ScreenPositon = DirectX::XMLoadFloat3(&screenPosition);
    WorldPosition = DirectX::XMVector3Unproject(ScreenPositon, 0, 0, screenWidth, screenHeight, 0.0f, 1.0f, Projection, View, World);

    DirectX::XMStoreFloat3(&rayStart, WorldPosition);

    // レイの終点を計算
    screenPosition.z = 1.0f;
    ScreenPositon = DirectX::XMLoadFloat3(&screenPosition);
    WorldPosition = DirectX::XMVector3Unproject(ScreenPositon, 0, 0, screenWidth, screenHeight, 0.0f, 1.0f, Projection, View, World);
    DirectX::XMStoreFloat3(&rayEnd, WorldPosition);
}
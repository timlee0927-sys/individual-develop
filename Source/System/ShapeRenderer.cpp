#include "Misc.h"
#include "GpuResourceUtils.h"
#include "ShapeRenderer.h"
#include "Graphics.h"

// コンストラクタ
ShapeRenderer::ShapeRenderer(ID3D11Device* device)
{
	// 入力レイアウト
	D3D11_INPUT_ELEMENT_DESC inputElementDesc[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};

	// 頂点シェーダー
	GpuResourceUtils::LoadVertexShader(
		device,
		"Data/Shader/ShapeRendererVS.cso",
		inputElementDesc,
		_countof(inputElementDesc),
		inputLayout.GetAddressOf(),
		vertexShader.GetAddressOf());

	// ピクセルシェーダー
	GpuResourceUtils::LoadPixelShader(
		device,
		"Data/Shader/ShapeRendererPS.cso",
		pixelShader.GetAddressOf());

	// 定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CbMesh),
		constantBuffer.GetAddressOf());

	// 箱メッシュ生成
	CreateBoxMesh(device, 1.0f, 1.0f, 1.0f);

	// 球メッシュ生成
	CreateSphereMesh(device, 1.0f, 32);

	// 半球メッシュ生成
	CreateHalfSphereMesh(device, 1.0f, 32);

	// 円柱メッシュ生成
	CreateCylinderMesh(device, 1.0f, 1.0f, -0.5f, 1.0f, 32);

	// 骨メッシュ生成
	CreateBoneMesh(device, 1.0f);

}

// 箱描画
void ShapeRenderer::DrawBox(
	const DirectX::XMFLOAT3& position,
	const DirectX::XMFLOAT3& angle,
	const DirectX::XMFLOAT3& size,
	const DirectX::XMFLOAT4& color)
{
	Instance& instance = instances.emplace_back();
	instance.mesh = &boxMesh;
	instance.color = color;

	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(size.x, size.y, size.z);
	DirectX::XMMATRIX R = DirectX::XMMatrixRotationRollPitchYaw(angle.x, angle.y, angle.z);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y, position.z);
	DirectX::XMStoreFloat4x4(&instance.worldTransform, S * R * T);
}

// 球描画
void ShapeRenderer::DrawSphere(
	const DirectX::XMFLOAT3& position,
	float radius,
	const DirectX::XMFLOAT4& color)
{
	Instance& instance = instances.emplace_back();
	instance.mesh = &sphereMesh;
	instance.color = color;

	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(radius, radius, radius);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y, position.z);
	DirectX::XMStoreFloat4x4(&instance.worldTransform, S * T);
}

void ShapeRenderer::DrawCylinder(
	const DirectX::XMFLOAT3& position,
	float radius,
	float height,
	const DirectX::XMFLOAT4& color)
{
	Instance& instance = instances.emplace_back();
	instance.mesh = &cylinderMesh;
	instance.color = color;

	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(radius, height, radius);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y + height * 0.5f, position.z);
	DirectX::XMStoreFloat4x4(&instance.worldTransform, S * T);

}

void ShapeRenderer::DrawSolidCylinder(
	const DirectX::XMFLOAT3& position,
	float radius,
	float height,
	const DirectX::XMFLOAT4& color)
{
	Instance& instance = instances.emplace_back();
	instance.mesh = &solidCylinderMesh;
	instance.color = color;

	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(radius, height, radius);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y, position.z);
	DirectX::XMStoreFloat4x4(&instance.worldTransform, S * T);

}


// カプセル描画
void ShapeRenderer::DrawCapsule(
	const DirectX::XMFLOAT4X4& transform,
	float radius,
	float height,
	const DirectX::XMFLOAT4& color)
{
	DirectX::XMMATRIX Transform = DirectX::XMLoadFloat4x4(&transform);

	// 上半球
	{
		Instance& instance = instances.emplace_back();
		instance.mesh = &halfSphereMesh;
		DirectX::XMVECTOR Position = DirectX::XMVector3Transform(DirectX::XMVectorSet(0, height * 0.5f, 0, 0), Transform);
		DirectX::XMMATRIX World = DirectX::XMMatrixScaling(radius, radius, radius);
		World.r[3] = DirectX::XMVectorSetW(Position, 1.0f);
		DirectX::XMStoreFloat4x4(&instance.worldTransform, World);
		instance.color = color;
	}
	// 円柱
	{
		Instance& instance = instances.emplace_back();
		instance.mesh = &cylinderMesh;
		DirectX::XMMATRIX World;
		World.r[0] = DirectX::XMVectorScale(Transform.r[0], radius);
		World.r[1] = DirectX::XMVectorScale(Transform.r[1], height);
		World.r[2] = DirectX::XMVectorScale(Transform.r[2], radius);
		World.r[3] = Transform.r[3];
		DirectX::XMStoreFloat4x4(&instance.worldTransform, World);
		instance.color = color;
	}
	// 下半球
	{
		Instance& instance = instances.emplace_back();
		instance.mesh = &halfSphereMesh;
		DirectX::XMMATRIX World = DirectX::XMMatrixRotationX(DirectX::XM_PI);
		DirectX::XMVECTOR Position = DirectX::XMVector3Transform(DirectX::XMVectorSet(0, -height * 0.5f, 0, 0), Transform);
		Transform.r[3] = DirectX::XMVectorSet(0, 0, 0, 1);
		World = DirectX::XMMatrixMultiply(World, Transform);
		World.r[0] = DirectX::XMVectorScale(World.r[0], radius);
		World.r[1] = DirectX::XMVectorScale(World.r[1], radius);
		World.r[2] = DirectX::XMVectorScale(World.r[2], radius);
		World.r[3] = DirectX::XMVectorSetW(Position, 1.0f);
		DirectX::XMStoreFloat4x4(&instance.worldTransform, World);
		instance.color = color;
	}
}


// 骨描画
void ShapeRenderer::DrawBone(
	const DirectX::XMFLOAT4X4& transform,
	float length,
	const DirectX::XMFLOAT4& color)
{
	Instance& instance = instances.emplace_back();
	instance.mesh = &boneMesh;
	instance.color = color;

	DirectX::XMMATRIX W = DirectX::XMLoadFloat4x4(&transform);
	W.r[0] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(W.r[0]), length);
	W.r[1] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(W.r[1]), length);
	W.r[2] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(W.r[2]), length);
	DirectX::XMStoreFloat4x4(&instance.worldTransform, W);
}

// メッシュ生成
void ShapeRenderer::CreateMesh(ID3D11Device* device, const std::vector<DirectX::XMFLOAT3>& vertices, Mesh& mesh)
{
	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = static_cast<UINT>(sizeof(DirectX::XMFLOAT3) * vertices.size());
	desc.Usage = D3D11_USAGE_IMMUTABLE;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;
	D3D11_SUBRESOURCE_DATA subresourceData = {};
	subresourceData.pSysMem = vertices.data();
	subresourceData.SysMemPitch = 0;
	subresourceData.SysMemSlicePitch = 0;

	HRESULT hr = device->CreateBuffer(&desc, &subresourceData, mesh.vertexBuffer.GetAddressOf());
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	mesh.vertexCount = static_cast<UINT>(vertices.size());
}

// 箱メッシュ作成
void ShapeRenderer::CreateBoxMesh(ID3D11Device* device, float width, float height, float depth)
{
	DirectX::XMFLOAT3 positions[8] =
	{
		// top
		{ -width,  height, -depth},
		{  width,  height, -depth},
		{  width,  height,  depth},
		{ -width,  height,  depth},
		// bottom
		{ -width, -height, -depth},
		{  width, -height, -depth},
		{  width, -height,  depth},
		{ -width, -height,  depth},
	};

	std::vector<DirectX::XMFLOAT3> vertices;
	vertices.resize(32);

	// top
	vertices.emplace_back(positions[0]);
	vertices.emplace_back(positions[1]);
	vertices.emplace_back(positions[1]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[0]);
	// bottom
	vertices.emplace_back(positions[4]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[6]);
	vertices.emplace_back(positions[6]);
	vertices.emplace_back(positions[7]);
	vertices.emplace_back(positions[7]);
	vertices.emplace_back(positions[4]);
	// side
	vertices.emplace_back(positions[0]);
	vertices.emplace_back(positions[4]);
	vertices.emplace_back(positions[1]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[6]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[7]);

	// メッシュ生成
	CreateMesh(device, vertices, boxMesh);
}

// 球メッシュ作成
void ShapeRenderer::CreateSphereMesh(ID3D11Device* device, float radius, int subdivisions)
{
	float step = DirectX::XM_2PI / subdivisions;

	std::vector<DirectX::XMFLOAT3> vertices;

	// XZ平面
	for (int i = 0; i < subdivisions; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& p = vertices.emplace_back();
			p.x = sinf(theta) * radius;
			p.y = 0.0f;
			p.z = cosf(theta) * radius;
		}
	}
	// XY平面
	for (int i = 0; i < subdivisions; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& p = vertices.emplace_back();
			p.x = sinf(theta) * radius;
			p.y = cosf(theta) * radius;
			p.z = 0.0f;
		}
	}
	// YZ平面
	for (int i = 0; i < subdivisions; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& p = vertices.emplace_back();
			p.x = 0.0f;
			p.y = sinf(theta) * radius;
			p.z = cosf(theta) * radius;
		}
	}

	// メッシュ生成
	CreateMesh(device, vertices, sphereMesh);
}

// 半球メッシュ作成
void ShapeRenderer::CreateHalfSphereMesh(ID3D11Device* device, float radius, int subdivisions)
{
	std::vector<DirectX::XMFLOAT3> vertices;

	float theta_step = DirectX::XM_2PI / subdivisions;

	// XZ平面
	for (int i = 0; i < subdivisions; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = theta_step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& v = vertices.emplace_back();

			v.x = sinf(theta) * radius;
			v.y = 0.0f;
			v.z = cosf(theta) * radius;
		}
	}
	// XY平面
	for (int i = 0; i < subdivisions / 2; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = theta_step * ((i + j) % subdivisions) - DirectX::XM_PIDIV2;

			DirectX::XMFLOAT3& v = vertices.emplace_back();

			v.x = sinf(theta) * radius;
			v.y = cosf(theta) * radius;
			v.z = 0.0f;
		}
	}
	// YZ平面
	for (int i = 0; i < subdivisions / 2; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = theta_step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& v = vertices.emplace_back();

			v.x = 0.0f;
			v.y = sinf(theta) * radius;
			v.z = cosf(theta) * radius;
		}
	}

	// メッシュ生成
	CreateMesh(device, vertices, halfSphereMesh);
}

// 円柱
void ShapeRenderer::CreateCylinderMesh(ID3D11Device* device, float radius1, float radius2, float start, float height, int subdivisions)
{
	std::vector<DirectX::XMFLOAT3> vertices;

	float theta_step = DirectX::XM_2PI / subdivisions;

	// XZ平面
	for (int i = 0; i < subdivisions; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = theta_step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& v = vertices.emplace_back();

			v.x = sinf(theta) * radius1;
			v.y = start;
			v.z = cosf(theta) * radius1;
		}
	}
	for (int i = 0; i < subdivisions; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			float theta = theta_step * ((i + j) % subdivisions);

			DirectX::XMFLOAT3& v = vertices.emplace_back();

			v.x = sinf(theta) * radius2;
			v.y = start + height;
			v.z = cosf(theta) * radius2;
		}
	}
	// XY平面
	{
		vertices.emplace_back(DirectX::XMFLOAT3(0.0f, start, radius1));
		vertices.emplace_back(DirectX::XMFLOAT3(0.0f, start + height, radius2));
		vertices.emplace_back(DirectX::XMFLOAT3(0.0f, start, -radius1));
		vertices.emplace_back(DirectX::XMFLOAT3(0.0f, start + height, -radius2));
	}
	// YZ平面
	{
		vertices.emplace_back(DirectX::XMFLOAT3(radius1, start, 0.0f));
		vertices.emplace_back(DirectX::XMFLOAT3(radius2, start + height, 0.0f));
		vertices.emplace_back(DirectX::XMFLOAT3(-radius1, start, 0.0f));
		vertices.emplace_back(DirectX::XMFLOAT3(-radius2, start + height, 0.0f));
	}

	// メッシュ生成
	CreateMesh(device, vertices, cylinderMesh);
}

void ShapeRenderer::CreateSolidCylinderMesh(ID3D11Device* device, float radius, float height, int subdivisions)
{
	std::vector<DirectX::XMFLOAT3> vertices;
	float step = DirectX::XM_2PI / subdivisions;

	for (int i = 0; i < subdivisions; i++)
	{
		float t0 = step * i;
		float t1 = step * (i + 1);

		// 底面三角形
		vertices.push_back({ 0, 0, 0 });
		vertices.push_back({ sinf(t0) * radius, 0, cosf(t0) * radius });
		vertices.push_back({ sinf(t1) * radius, 0, cosf(t1) * radius });

		// 上面三角形
		vertices.push_back({ 0, height, 0 });
		vertices.push_back({ sinf(t1) * radius, height, cosf(t1) * radius });
		vertices.push_back({ sinf(t0) * radius, height, cosf(t0) * radius });

		// 側面（2三角形）
		vertices.push_back({ sinf(t0) * radius, 0,      cosf(t0) * radius });
		vertices.push_back({ sinf(t0) * radius, height, cosf(t0) * radius });
		vertices.push_back({ sinf(t1) * radius, height, cosf(t1) * radius });

		vertices.push_back({ sinf(t0) * radius, 0,      cosf(t0) * radius });
		vertices.push_back({ sinf(t1) * radius, height, cosf(t1) * radius });
		vertices.push_back({ sinf(t1) * radius, 0,      cosf(t1) * radius });
	}

	CreateMesh(device, vertices, solidCylinderMesh);
}



void ShapeRenderer::BuildSolidSectorVertices(
	std::vector<DirectX::XMFLOAT3>& vertices,
	float innerRadius,
	float outerRadius,
	float startAngle,
	float endAngle,
	float height,
	int subdivisions)
{
	vertices.clear();

	const float step = (endAngle - startAngle) / static_cast<float>(subdivisions);
	const float halfHeight = height * 0.5f;

	for (int i = 0; i < subdivisions; ++i)
	{
		const float angle0 = startAngle + step * i;
		const float angle1 = startAngle + step * (i + 1);

		const float x0Outer = sinf(angle0) * outerRadius;
		const float z0Outer = cosf(angle0) * outerRadius;
		const float x1Outer = sinf(angle1) * outerRadius;
		const float z1Outer = cosf(angle1) * outerRadius;

		const float x0Inner = sinf(angle0) * innerRadius;
		const float z0Inner = cosf(angle0) * innerRadius;
		const float x1Inner = sinf(angle1) * innerRadius;
		const float z1Inner = cosf(angle1) * innerRadius;

		// =====================================================
		// Top
		// =====================================================
		vertices.push_back({ x0Inner, halfHeight, z0Inner });
		vertices.push_back({ x0Outer, halfHeight, z0Outer });
		vertices.push_back({ x1Outer, halfHeight, z1Outer });

		vertices.push_back({ x0Inner, halfHeight, z0Inner });
		vertices.push_back({ x1Outer, halfHeight, z1Outer });
		vertices.push_back({ x1Inner, halfHeight, z1Inner });

		// =====================================================
		// Bottom
		// =====================================================
		vertices.push_back({ x0Inner, -halfHeight, z0Inner });
		vertices.push_back({ x1Outer, -halfHeight, z1Outer });
		vertices.push_back({ x0Outer, -halfHeight, z0Outer });

		vertices.push_back({ x0Inner, -halfHeight, z0Inner });
		vertices.push_back({ x1Inner, -halfHeight, z1Inner });
		vertices.push_back({ x1Outer, -halfHeight, z1Outer });

		// =====================================================
		// Outer wall
		// =====================================================
		vertices.push_back({ x0Outer, -halfHeight, z0Outer });
		vertices.push_back({ x1Outer, -halfHeight, z1Outer });
		vertices.push_back({ x1Outer, halfHeight, z1Outer });

		vertices.push_back({ x0Outer, -halfHeight, z0Outer });
		vertices.push_back({ x1Outer, halfHeight, z1Outer });
		vertices.push_back({ x0Outer, halfHeight, z0Outer });

		// =====================================================
		// Inner wall
		// =====================================================
		vertices.push_back({ x0Inner, -halfHeight, z0Inner });
		vertices.push_back({ x0Inner, halfHeight, z0Inner });
		vertices.push_back({ x1Inner, halfHeight, z1Inner });

		vertices.push_back({ x0Inner, -halfHeight, z0Inner });
		vertices.push_back({ x1Inner, halfHeight, z1Inner });
		vertices.push_back({ x1Inner, -halfHeight, z1Inner });
	}

	// =========================================================
	// Start wall
	// =========================================================
	{
		const float angle = startAngle;
		const float x = sinf(angle);
		const float z = cosf(angle);

		vertices.push_back({ x * innerRadius, -halfHeight, z * innerRadius });
		vertices.push_back({ x * outerRadius, -halfHeight, z * outerRadius });
		vertices.push_back({ x * outerRadius, halfHeight, z * outerRadius });

		vertices.push_back({ x * innerRadius, -halfHeight, z * innerRadius });
		vertices.push_back({ x * outerRadius, halfHeight, z * outerRadius });
		vertices.push_back({ x * innerRadius, halfHeight, z * innerRadius });
	}

	// =========================================================
	// End wall
	// =========================================================
	{
		const float angle = endAngle;
		const float x = sinf(angle);
		const float z = cosf(angle);

		vertices.push_back({ x * innerRadius, -halfHeight, z * innerRadius });
		vertices.push_back({ x * outerRadius, halfHeight, z * outerRadius });
		vertices.push_back({ x * outerRadius, -halfHeight, z * outerRadius });

		vertices.push_back({ x * innerRadius, -halfHeight, z * innerRadius });
		vertices.push_back({ x * innerRadius, halfHeight, z * innerRadius });
		vertices.push_back({ x * outerRadius, halfHeight, z * outerRadius });
	}
}

void ShapeRenderer::CreateDynamicMesh(
	ID3D11Device* device,
	const std::vector<DirectX::XMFLOAT3>& vertices,
	Mesh& mesh)
{
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = static_cast<UINT>(sizeof(DirectX::XMFLOAT3) * vertices.size());
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	D3D11_SUBRESOURCE_DATA data{};
	data.pSysMem = vertices.data();

	HRESULT hr = device->CreateBuffer(&desc, &data, mesh.vertexBuffer.ReleaseAndGetAddressOf());
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	mesh.vertexCount = static_cast<UINT>(vertices.size());
}

void ShapeRenderer::UpdateDynamicMesh(
	ID3D11DeviceContext* dc,
	const std::vector<DirectX::XMFLOAT3>& vertices,
	Mesh& mesh)
{
	if (!mesh.vertexBuffer) return;

	D3D11_MAPPED_SUBRESOURCE mapped{};
	HRESULT hr = dc->Map(mesh.vertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	if (FAILED(hr)) return;

	memcpy(mapped.pData, vertices.data(), sizeof(DirectX::XMFLOAT3) * vertices.size());
	dc->Unmap(mesh.vertexBuffer.Get(), 0);

	mesh.vertexCount = static_cast<UINT>(vertices.size());
}

int ShapeRenderer::CreateSolidSectorMesh(
	ID3D11Device* device,
	float innerRadius,
	float outerRadius,
	float startAngle,
	float endAngle,
	float height,
	int subdivisions)
{
	std::vector<DirectX::XMFLOAT3> vertices;

	BuildSolidSectorVertices(vertices, innerRadius, outerRadius, startAngle, endAngle, height, subdivisions);

	solidSectorMeshes.emplace_back();
	const int meshId = static_cast<int>(solidSectorMeshes.size()) - 1;

	CreateDynamicMesh(device, vertices, solidSectorMeshes[meshId]);
	return meshId;
}

void ShapeRenderer::UpdateSolidSectorMesh(std::vector<DirectX::XMFLOAT3>& vertices,
	int meshId,
	float innerRadius,
	float outerRadius,
	float startAngle,
	float endAngle,
	float height,
	int subdivisions)
{
	if (meshId < 0) return;
	if (meshId >= static_cast<int>(solidSectorMeshes.size())) return;

	//std::vector<DirectX::XMFLOAT3> vertices;

	
	BuildSolidSectorVertices(vertices, innerRadius, outerRadius, startAngle, endAngle, height, subdivisions);

	UpdateDynamicMesh(Graphics::Instance().GetDeviceContext(), vertices, solidSectorMeshes[meshId]);
}

// 骨メッシュ作成
void ShapeRenderer::CreateBoneMesh(ID3D11Device* device, float length)
{
	float width = length * 0.25f;
	DirectX::XMFLOAT3 positions[8] =
	{
		{ -0.00f,  0.00f,  0.00f},
		{  width,  0.00f,  width},
		{  0.00f,  0.00f,  length},
		{ -width,  0.00f,  width},
		{  0.00f,  width,  width},
		{  0.00f, -width,  width},
	};

	std::vector<DirectX::XMFLOAT3> vertices;
	vertices.reserve(24);

	// xz
	vertices.emplace_back(positions[0]);
	vertices.emplace_back(positions[1]);
	vertices.emplace_back(positions[1]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[0]);
	// yz
	vertices.emplace_back(positions[0]);
	vertices.emplace_back(positions[4]);
	vertices.emplace_back(positions[4]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[2]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[0]);
	// xy
	vertices.emplace_back(positions[1]);
	vertices.emplace_back(positions[4]);
	vertices.emplace_back(positions[4]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[3]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[5]);
	vertices.emplace_back(positions[1]);

	// メッシュ生成
	CreateMesh(device, vertices, boneMesh);
}

// 描画実行
void ShapeRenderer::Render(
	ID3D11DeviceContext* dc,
	const DirectX::XMFLOAT4X4& view,
	const DirectX::XMFLOAT4X4& projection)
{

	// シェーダー設定
	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);
	dc->IASetInputLayout(inputLayout.Get());

	// 定数バッファ設定
	dc->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());

	// ビュープロジェクション行列作成
	DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&view);
	DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&projection);
	DirectX::XMMATRIX VP = V * P;

	// プリミティブ設定
	UINT stride = sizeof(DirectX::XMFLOAT3);
	UINT offset = 0;
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

	for (const Instance& instance : instances)
	{
		// 頂点バッファ設定
		dc->IASetVertexBuffers(0, 1, instance.mesh->vertexBuffer.GetAddressOf(), &stride, &offset);

		// ワールドビュープロジェクション行列作成
		DirectX::XMMATRIX W = DirectX::XMLoadFloat4x4(&instance.worldTransform);
		DirectX::XMMATRIX WVP = W * VP;

		// 定数バッファ更新
		CbMesh cbMesh;
		DirectX::XMStoreFloat4x4(&cbMesh.worldViewProjection, WVP);
		cbMesh.color = instance.color;

		dc->UpdateSubresource(constantBuffer.Get(), 0, 0, &cbMesh, 0, 0);

		// 描画
		dc->Draw(instance.mesh->vertexCount, 0);
	}
	instances.clear();
}

void ShapeRenderer::RenderSolidCylinder(const RenderContext& rc,
	const DirectX::XMFLOAT3& position, float radius, float height,
	const DirectX::XMFLOAT4& color) const
{
	ID3D11DeviceContext* dc = rc.deviceContext;
	// 半透明設定
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Alpha), nullptr, 0xFFFFFFFF);

	//// 両面描画
	dc->RSSetState(
		rc.renderState->GetRasterizerState(RasterizerState::SolidCullNone));

	// シェーダー設定
	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);
	dc->IASetInputLayout(inputLayout.Get());

	// 定数バッファ設定
	dc->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());

	// プリミティブ設定
	UINT stride = sizeof(DirectX::XMFLOAT3);
	UINT offset = 0;
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	// 頂点バッファ設定
	dc->IASetVertexBuffers(0, 1, solidCylinderMesh.vertexBuffer.GetAddressOf(), &stride, &offset);

	// ワールドビュープロジェクション行列作成
	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(radius, height, radius);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y, position.z);
	DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&rc.view);
	DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&rc.projection);
	DirectX::XMMATRIX WVP = S * T * V * P;

	// 定数バッファ更新
	CbMesh cbMesh;
	DirectX::XMStoreFloat4x4(&cbMesh.worldViewProjection, WVP);
	cbMesh.color = color;

	dc->UpdateSubresource(constantBuffer.Get(), 0, 0, &cbMesh, 0, 0);

	dc->Draw(solidCylinderMesh.vertexCount, 0);
}

void ShapeRenderer::RenderSolidSector(
	const RenderContext& rc,
	int meshId,
	const DirectX::XMFLOAT3& position,
	float rotationY,
	float height,
	const DirectX::XMFLOAT4& color)
{
	if (meshId < 0) return;
	if (meshId >= static_cast<int>(solidSectorMeshes.size())) return;

	Mesh& mesh = solidSectorMeshes[meshId];
	if (!mesh.vertexBuffer) return;

	ID3D11DeviceContext* dc = rc.deviceContext;

	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Alpha), nullptr, 0xFFFFFFFF);
	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullNone));

	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);
	dc->IASetInputLayout(inputLayout.Get());

	dc->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());

	UINT stride = sizeof(DirectX::XMFLOAT3);
	UINT offset = 0;

	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	dc->IASetVertexBuffers(0, 1, mesh.vertexBuffer.GetAddressOf(), &stride, &offset);

	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(1.0f, height, 1.0f);
	DirectX::XMMATRIX R = DirectX::XMMatrixRotationY(rotationY);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y, position.z);
	DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&rc.view);
	DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&rc.projection);
	DirectX::XMMATRIX WVP = S * R * T * V * P;

	CbMesh cbMesh{};
	DirectX::XMStoreFloat4x4(&cbMesh.worldViewProjection, WVP);
	cbMesh.color = color;

	dc->UpdateSubresource(constantBuffer.Get(), 0, nullptr, &cbMesh, 0, 0);

	dc->Draw(mesh.vertexCount, 0);
}
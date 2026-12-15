#include "ParticleSystem.h"
#include "System/GpuResourceUtils.h"
#include <algorithm>
#include <bit>
#include <cmath>

particle_system::particle_system(ID3D11Device* device, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shader_resource_view, int komax, int komay, int num)
	: komax(komax), komay(komay), num_particles(num)
{
	HRESULT hr;
	//	パーティクル情報リスト
	data = new particle_data[num];
	ZeroMemory(data, sizeof(particle_data) * num);

	//	頂点情報リスト
	vertices = new vertex[num];
	ZeroMemory(vertices, sizeof(vertex) * num);

	freeSlotMasks.resize((static_cast<size_t>(num_particles) + 63) / 64);
	ClearAll();

	//	パーティクル用画像ロード
	this->shader_resource_view = shader_resource_view;

	//	頂点バッファ作成
	D3D11_BUFFER_DESC bd;
	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;
	//	頂点数分のバッファ
	bd.ByteWidth = sizeof(vertex) * num_particles;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = 0;

	hr = device->CreateBuffer(&bd, NULL, vertex_buffer.GetAddressOf());
	assert(SUCCEEDED(hr));

	//	定数バッファ生成
	D3D11_BUFFER_DESC cbd;
	ZeroMemory(&cbd, sizeof(cbd));
	cbd.Usage = D3D11_USAGE_DEFAULT;
	cbd.ByteWidth = sizeof(constants);
	cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	cbd.CPUAccessFlags = 0;

	hr = device->CreateBuffer(&cbd, nullptr, constant_buffer.GetAddressOf());
	assert(SUCCEEDED(hr));

	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CbScene),
		sceneConstantBuffer.GetAddressOf());

	//	頂点シェーダー
	D3D11_INPUT_ELEMENT_DESC input_element_desc[]
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "PARAMETER", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};

	GpuResourceUtils::LoadVertexShader(
		device,
		"Data/Shader/ParticleVS.cso",
		input_element_desc,
		_countof(input_element_desc),
		input_layout.GetAddressOf(),
		vertex_shader.GetAddressOf());

	// ピクセルシェーダー
	GpuResourceUtils::LoadPixelShader(
		device,
		"Data/Shader/ParticlePS.cso",
		pixel_shader.GetAddressOf());

	GpuResourceUtils::LoadGeometryShader(
		device,
		"Data/Shader/ParticleGS.cso",
		geometry_shader.GetAddressOf());

	GpuResourceUtils::LoadGeometryShader(
		device,
		"Data/Shader/ParticleBeamGS.cso",
		geometry_beam_shader.GetAddressOf());

}

particle_system::~particle_system()
{
	delete[] data;
	delete[] vertices;
}

int particle_system::AcquireFreeSlot()
{
    for (size_t word = 0; word < freeSlotMasks.size(); ++word)
    {
        if (freeSlotMasks[word] == 0) continue;
        const int slot = static_cast<int>(word * 64 + std::countr_zero(freeSlotMasks[word]));
        if (slot >= num_particles) return -1;
        ActivateSlot(slot);
        return slot;
    }
    return -1;
}

void particle_system::ActivateSlot(int slot)
{
    freeSlotMasks[slot / 64] &= ~(std::uint64_t{1} << (slot % 64));
}

void particle_system::ReleaseSlot(int slot)
{
    data[slot].type = -1.0f;
    freeSlotMasks[slot / 64] |= std::uint64_t{1} << (slot % 64);
}

void particle_system::Smokeupdate(float elapsed_time)
{
    if (wispySmoke)
        smokeShaderTime = std::fmod(smokeShaderTime + elapsed_time, 256.0f);
	for (int i = 0; i < num_particles; i++)
	{
		if (data[i].type < 0) continue;

		if (data[i].w_end > data[i].w_start)
		{
			float t = 1.0f - (data[i].timer / data[i].max_timer);

			// 1. 先に空気抵抗を適用（drag を下げる）
			float drag = std::exp(-smokeDrag * (std::max)(elapsed_time, 0.0f));
			data[i].vx *= drag;
			data[i].vy *= drag;
			data[i].vz *= drag;

			// 2. 風力を加える（drag の後に加え、このフレーム中に消されないようにする）
			float windEffect = 1.5f + t * 1.0f;
			data[i].vx += windForce.x * windEffect * elapsed_time;
			data[i].vz += windForce.z * windEffect * elapsed_time;

			// 3. 乱流による揺らぎ
			data[i].vx += ((rand() % 200) - 100) * 0.0008f * elapsed_time;
			data[i].vz += ((rand() % 200) - 100) * 0.0008f * elapsed_time;
		}
		if (data[i].applyForce)
		{
			data[i].vx += data[i].ax * elapsed_time;
			data[i].vy += data[i].ay * elapsed_time;
			data[i].vz += data[i].az * elapsed_time;
		}
		// 位置を更新
		data[i].x += data[i].vx * elapsed_time;
		data[i].y += data[i].vy * elapsed_time;
		data[i].z += data[i].vz * elapsed_time;

		// 回転を更新
		data[i].rot += data[i].rot_speed * elapsed_time;

		// タイマー進行
		data[i].timer -= elapsed_time;
		float t = 1.0f - (data[i].timer / data[i].max_timer); // 0 → 1
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;

		// サイズ補間（小さい→大きい）
		data[i].w = data[i].w_start + (data[i].w_end - data[i].w_start) * t;
		data[i].h = data[i].h_start + (data[i].h_end - data[i].h_start) * t;

		// アルファ減衰（後半に急速に消える方が自然）
		float fade = 1.0f - t;
		data[i].alpha = data[i].alpha_start * (fade * fade);
        if (wispySmoke)
        {
            const float age = data[i].max_timer - data[i].timer;
            const float fadeIn = std::clamp(age / 0.16f, 0.0f, 1.0f);
            data[i].alpha *= fadeIn * fadeIn * (3.0f - 2.0f * fadeIn);
        }

		// アニメ
		if (data[i].anime)
			data[i].type += elapsed_time * data[i].anime_speed;	// speedコマ/秒

		// 終了判定
		if (data[i].timer <= 0 || data[i].type < 0.0f)
			ReleaseSlot(i);
	}
}

void particle_system::ProjectileUpdate(float elapsedTime, const ProjectileCollisionTest& collisionTest)
{
    for (auto& entry : m_projectileGroups)
        entry.second.age += (std::max)(elapsedTime, 0.0f);

	for (auto& pair : m_projectileImpacts)
	{
		pair.second.timer += elapsedTime;
	}

	for (int i = 0; i < num_particles; ++i)
	{
		if (data[i].type < 0) continue;
		if (!data[i].projectile) continue;

		particle_data& p = data[i];

		auto impactIt = m_projectileImpacts.find(p.groupId);

		if (impactIt != m_projectileImpacts.end())
		{
			ProjectileImpactState& impact = impactIt->second;


			float fadeT = impact.timer / impact.duration;


			fadeT = std::clamp(fadeT,0.0f,1.0f);


			// Smooth fade
			float fade = 1.0f - fadeT;


			fade = fade * fade * (3.0f - 2.0f * fade);

			p.alpha = p.alpha_start * fade;

			if (fadeT >= 1.0f)
			{
				ReleaseSlot(i);

				p.projectile =
					false;
			}

			continue;
		}


		// swept segment に使う前フレームの位置を保存
		data[i].prev_x = data[i].x;
		data[i].prev_y = data[i].y;
		data[i].prev_z = data[i].z;

		// Force
		if (data[i].applyForce)
		{
			data[i].vx += data[i].ax * elapsedTime;
			data[i].vy += data[i].ay * elapsedTime;
			data[i].vz += data[i].az * elapsedTime;
		}

		// Move
		const float moveX = data[i].vx * elapsedTime;
		const float moveY = data[i].vy * elapsedTime;
		const float moveZ = data[i].vz * elapsedTime;

		data[i].x += moveX;
		data[i].y += moveY;
		data[i].z += moveZ;

		// collision
		if (collisionTest)
		{
			DirectX::XMFLOAT3 previousPosition =
			{
				data[i].prev_x,
				data[i].prev_y,
				data[i].prev_z
			};


			DirectX::XMFLOAT3 currentPosition =
			{
				data[i].x,
				data[i].y,
				data[i].z
			};

			if (collisionTest(previousPosition,currentPosition))
			{
				ReleaseSlot(i);
				data[i].projectile = false;
				continue;
			}
		}

		// Travelled Distance
		float frameDistance = sqrtf(moveX * moveX + moveY * moveY + moveZ * moveZ);
		data[i].travelledDistance += frameDistance;

        auto group = m_projectileGroups.find(p.groupId);
        if (group != m_projectileGroups.end())
        {
            p.projectileAge = group->second.age;
            p.growDuration = group->second.growDuration;
        }
        else
        {
            p.projectileAge += elapsedTime;
        }

		// Small -> Big（飛行距離に応じて）
		float growT = data[i].projectileAge / data[i].growDuration;
		growT = std::clamp(growT, 0.0f, 1.0f);
		growT = growT * growT * (3.0f - 2.0f * growT); // SmoothStep

		data[i].w = data[i].w_start + (data[i].w_end - data[i].w_start) * growT;
		data[i].h = data[i].h_start + (data[i].h_end - data[i].h_start) * growT;

		// Alpha を維持
		data[i].alpha = data[i].alpha_start;

		// Rotation
		data[i].rot += data[i].rot_speed * elapsedTime;

        p.timer = group != m_projectileGroups.end()
            ? group->second.expireAge - group->second.age : p.timer - elapsedTime;
        if (p.timer <= 0.0f)
        {
            ReleaseSlot(i);
            p.projectile = false;
        }
	}
	for (auto it = m_projectileImpacts.begin();it != m_projectileImpacts.end();)
	{
		if (it->second.timer >= it->second.duration)
		{
			it = m_projectileImpacts.erase(it);
		}
		else
		{
			++it;
		}
	}
    for (auto& entry : m_projectileGroups) entry.second.alive = false;
    for (int i = 0; i < num_particles; ++i)
    {
        if (data[i].type < 0.0f || !data[i].projectile) continue;
        auto group = m_projectileGroups.find(data[i].groupId);
        if (group != m_projectileGroups.end()) group->second.alive = true;
    }
    for (auto it = m_projectileGroups.begin(); it != m_projectileGroups.end();)
        if (!it->second.alive) it = m_projectileGroups.erase(it);
        else ++it;
}

void particle_system::BeginProjectileGroup(uint32_t groupId, float growDuration, float lifetime)
{
    if (groupId == 0 || m_projectileImpacts.count(groupId) != 0) return;
    auto result = m_projectileGroups.try_emplace(groupId);
    auto& group = result.first->second;
    if (result.second)
        group.growDuration = (std::max)(growDuration, 0.001f);
    group.expireAge = (std::max)(group.expireAge, group.age + (std::max)(lifetime, 0.001f));
}

void particle_system::SetProjectileGroupFront(uint32_t groupId,
    const DirectX::XMFLOAT3& front, const DirectX::XMFLOAT3& direction)
{
    auto it = m_projectileGroups.find(groupId);
    if (it == m_projectileGroups.end() || m_projectileImpacts.count(groupId) != 0) return;
    float length = sqrtf(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    if (length <= 0.00001f) return;
    it->second.front = front;
    it->second.direction = { direction.x / length, direction.y / length, direction.z / length };
    it->second.hasFront = true;
}

int particle_system::BuildParticleVertices(bool& useBeamShader)
{
    useBeamShader = false;
    int n = 0;
	for (int i = 0; i < num_particles; i++)
	{
		if (data[i].type < 0) continue;

		vertices[n].position.x = data[i].x;
		vertices[n].position.y = data[i].y;
		vertices[n].position.z = data[i].z;
		vertices[n].texcoord.x = data[i].w;
		vertices[n].texcoord.y = data[i].h;
		vertices[n].color.x = data[i].color_r;
        vertices[n].color.y = data[i].color_g;
		vertices[n].color.z = data[i].color_b;
		vertices[n].color.w = data[i].alpha;

		if (data[i].projectile)
		{
			useBeamShader = true;
			DirectX::XMFLOAT3 dir =
			{
				data[i].vx,
				data[i].vy,
				data[i].vz
			};

			float len =
				sqrtf(
					dir.x * dir.x +
					dir.y * dir.y +
					dir.z * dir.z);

			if (len > 0.00001f)
			{
				dir.x /= len;
				dir.y /= len;
				dir.z /= len;
			}
			else
			{
				dir = { 0,0,1 };
			}

			vertices[n].param.x = dir.x;
			vertices[n].param.y = dir.y;
			vertices[n].param.z = dir.z;

            float headV = data[i].beamHeadV;
            auto group = m_projectileGroups.find(data[i].groupId);
            if (group != m_projectileGroups.end() && group->second.hasFront)
            {
                const auto& state = group->second;
                const auto& normal = state.direction;
                float frontDistance = (state.front.x - data[i].x) * normal.x
                    + (state.front.y - data[i].y) * normal.y
                    + (state.front.z - data[i].z) * normal.z;
                float length = data[i].h;
                float clippedLength = (std::min)(length, frontDistance + length * 0.5f);
                if (clippedLength <= 0.0f || length <= 0.00001f) continue;
                float shift = (clippedLength - length) * 0.5f;
                vertices[n].position.x += normal.x * shift;
                vertices[n].position.y += normal.y * shift;
                vertices[n].position.z += normal.z * shift;
                vertices[n].texcoord.y = clippedLength;
                headV = 1.0f - (1.0f - headV) * clippedLength / length;
            }
            vertices[n].param.w = -(1.0f + headV);
		}
		else
		{
			// 元の通常 particle
			vertices[n].param.x = data[i].rot;
			vertices[n].param.y = data[i].type;
			vertices[n].param.z = static_cast<float>(komax);
			vertices[n].param.w = static_cast<float>(komay);
		}
		++n;
	}
    return n;
}

void particle_system::render(const RenderContext& rc)
{
	bool useBeamShader = false;
	const int vertexCount = BuildParticleVertices(useBeamShader);
	if (vertexCount == 0) return;

	ID3D11DeviceContext* dc = rc.deviceContext;
	//定数バッファの更新
	constants cb{};
    cb.dummy = { smokeShaderTime, 0.0f };
	cb.size = { 1.0f, 1.0f }; // 実サイズはvertexのtexcoordで個別制御
	dc->UpdateSubresource(constant_buffer.Get(), 0, nullptr, &cb, 0, 0);
	dc->VSSetConstantBuffers(1, 1, constant_buffer.GetAddressOf());
	dc->GSSetConstantBuffers(1, 1, constant_buffer.GetAddressOf());
	dc->PSSetConstantBuffers(1, 1, constant_buffer.GetAddressOf());

	{
		CbScene cbScene{};
		DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&rc.view);
		DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&rc.projection);
		DirectX::XMStoreFloat4x4(&cbScene.view_transform, V);
		DirectX::XMStoreFloat4x4(&cbScene.projection_transform, P);
		DirectX::XMStoreFloat4x4(&cbScene.viewProjection, V * P);

		cbScene.ambientLightColor = rc.ambientLightColor;


		cbScene.directionalLightData = { rc.directionalLightData.direction,rc.directionalLightData.color };

		memcpy_s(cbScene.pointLightData,
			sizeof(cbScene.pointLightData),
			rc.pointLightData,
			sizeof(rc.pointLightData));
		cbScene.pointLightCount = rc.pointLightCount;

		memcpy_s(cbScene.spotLightData,
			sizeof(cbScene.spotLightData),
			rc.spotLightData,
			sizeof(rc.spotLightData));
		cbScene.spotLightCount = rc.spotLightCount;

		const DirectX::XMFLOAT3& eye = rc.camera->GetEye();
		cbScene.cameraPosition.x = eye.x;
		cbScene.cameraPosition.y = eye.y;
		cbScene.cameraPosition.z = eye.z;

		dc->UpdateSubresource(sceneConstantBuffer.Get(), 0, nullptr, &cbScene, 0, 0);
		dc->VSSetConstantBuffers(0, 1, sceneConstantBuffer.GetAddressOf());
		dc->GSSetConstantBuffers(0, 1, sceneConstantBuffer.GetAddressOf());
		dc->PSSetConstantBuffers(0, 1, sceneConstantBuffer.GetAddressOf());
	}


	//	点描画設定
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);

	//	シェーダー設定
	dc->VSSetShader(vertex_shader.Get(), nullptr, 0);
	dc->PSSetShader(pixel_shader.Get(), nullptr, 0);

	if (useBeamShader)
		dc->GSSetShader(geometry_beam_shader.Get(), nullptr, 0);
	else
		dc->GSSetShader(geometry_shader.Get(), nullptr, 0);

	//	入力レイアウト設定
	dc->IASetInputLayout(input_layout.Get());

	//	テクスチャ設定
	dc->PSSetShaderResources(0, 1, shader_resource_view.GetAddressOf());

	//	パーティクル情報を頂点バッファに転送
	const D3D11_BOX vertexRange{0, 0, 0, static_cast<UINT>(vertexCount * sizeof(vertex)), 1, 1};
	//	頂点データ更新
	dc->UpdateSubresource(vertex_buffer.Get(), 0, &vertexRange, vertices, 0, 0);

	//	バーテックスバッファーをセット
	UINT stride = sizeof(vertex);
	UINT offset = 0;
	dc->IASetVertexBuffers(0, 1, vertex_buffer.GetAddressOf(), &stride, &offset);

	//	パーティクル情報分描画コール
	dc->Draw(static_cast<UINT>(vertexCount), 0);

	//	シェーダ無効化
	dc->VSSetShader(nullptr, nullptr, 0);
	dc->GSSetShader(nullptr, nullptr, 0);
	dc->PSSetShader(nullptr, nullptr, 0);
}

void particle_system::set(int type, float timer, DirectX::XMFLOAT3 p, DirectX::XMFLOAT3 v, DirectX::XMFLOAT3 f, DirectX::XMFLOAT2 size, bool anime, float anime_speed)
{
	if (type < 0) return;
	const int i = AcquireFreeSlot();
	if (i < 0) return;

	data[i] = particle_data{};

	data[i].type = (float)type;
	data[i].x = p.x;
	data[i].y = p.y;
	data[i].z = p.z;
	data[i].vx = v.x;
	data[i].vy = v.y;
	data[i].vz = v.z;
	data[i].ax = f.x;
	data[i].ay = f.y;
	data[i].az = f.z;
	data[i].w = size.x;
	data[i].h = size.y;
	data[i].alpha = 1.0f;
	data[i].timer = timer;
	data[i].anime = anime;
	data[i].anime_speed = anime_speed;
}

void particle_system::setSmoke(int type,float timer,const DirectX::XMFLOAT3& p,const DirectX::XMFLOAT3& v,
	const DirectX::XMFLOAT3& f,float size_start,float size_end, float alpha_start,float rot_speed, DirectX::XMFLOAT3 color, bool applyForce)
{
	if (type < 0) return;
	const int i = AcquireFreeSlot();
	if (i < 0) return;

	data[i] = particle_data{};

	data[i].type = static_cast<float>(type);
	data[i].x = p.x;
	data[i].y = p.y;
	data[i].z = p.z;

	data[i].vx = v.x;
	data[i].vy = v.y;
	data[i].vz = v.z;

	data[i].ax = f.x;
	data[i].ay = f.y;
	data[i].az = f.z;

	data[i].w_start = data[i].w = size_start;
	data[i].h_start = data[i].h = size_start;
	data[i].w_end = size_end;
	data[i].h_end = size_end;

	data[i].alpha_start = alpha_start;
	data[i].alpha = alpha_start;

    data[i].color_r = color.x;
    data[i].color_g = color.y;
    data[i].color_b = color.z;

	data[i].timer = timer;
	data[i].max_timer = timer;

	data[i].anime = false;
	data[i].anime_speed = 0.0f;

	// ランダムな初期回転とゆっくり回る速度
	data[i].rot = (float)(rand() % 628) * 0.01f; // 0〜2π
	data[i].rot_speed = rot_speed * ((rand() % 2 == 0) ? 1.0f : -1.0f);

	data[i].applyForce = applyForce;
}

void particle_system::setFlame(int type,float timer,const DirectX::XMFLOAT3& position,
	const DirectX::XMFLOAT3& velocity,const DirectX::XMFLOAT3& force,const DirectX::XMFLOAT2& sizeStart,
	const DirectX::XMFLOAT2& sizeEnd,float alphaStart,float rotation,float rotationSpeed,
	const DirectX::XMFLOAT3& color,bool applyForce,bool anime,float animeSpeed,bool projectile,
	float growDuration,uint32_t groupId)
{
	if (type < 0) return;
	const int i = AcquireFreeSlot();
	if (i < 0) return;

	data[i] = particle_data{};

	data[i].type = (float)type;

	data[i].x = position.x;
	data[i].y = position.y;
	data[i].z = position.z;

	data[i].vx = velocity.x;
	data[i].vy = velocity.y;
	data[i].vz = velocity.z;

	data[i].ax = force.x;
	data[i].ay = force.y;
	data[i].az = force.z;

	// 炎を「細く -> 長く」できる
	data[i].w_start = data[i].w = sizeStart.x;
	data[i].h_start = data[i].h = sizeStart.y;

	data[i].w_end = sizeEnd.x;
	data[i].h_end = sizeEnd.y;

	data[i].alpha_start = alphaStart;
	data[i].alpha = wispySmoke ? 0.0f : alphaStart;

	data[i].color_r = color.x;
	data[i].color_g = color.y;
	data[i].color_b = color.z;

	data[i].timer = timer;
	data[i].max_timer = timer;

	data[i].anime = anime;
	data[i].anime_speed = animeSpeed;

	data[i].rot = rotation;
	data[i].rot_speed = rotationSpeed;

	data[i].applyForce = applyForce;

	data[i].projectile = projectile;

	data[i].prev_x = position.x;
	data[i].prev_y = position.y;
	data[i].prev_z = position.z;

	data[i].travelledDistance = 0.0f;
	data[i].projectileAge = 0.0f;
	data[i].growDuration =
		(std::max)(growDuration, 0.001f);

    data[i].groupId = groupId;
    data[i].beamHeadV = 0.0f;
    auto group = m_projectileGroups.find(groupId);
    if (projectile && group != m_projectileGroups.end())
    {
        data[i].projectileAge = group->second.age;
        data[i].growDuration = group->second.growDuration;
        float t = std::clamp(data[i].projectileAge / data[i].growDuration, 0.0f, 1.0f);
        t = t * t * (3.0f - 2.0f * t);
        data[i].w = sizeStart.x + (sizeEnd.x - sizeStart.x) * t;
        data[i].h = sizeStart.y + (sizeEnd.y - sizeStart.y) * t;
    }
}

 void particle_system::SetBillboard(int slot,
	const DirectX::XMFLOAT3 & position,
	const DirectX::XMFLOAT2 & size,
	const DirectX::XMFLOAT4 & color)
{
	if (slot < 0 || slot >= num_particles)
		return;
	
	ActivateSlot(slot);
	auto& p = data[slot];
	p = {};
	p.type = 0.0f;
	p.x = position.x;
	p.y = position.y;
	p.z = position.z;
	p.w = p.w_start = p.w_end = size.x;
	p.h = p.h_start = p.h_end = size.y;
	p.color_r = color.x;
	p.color_g = color.y;
	p.color_b = color.z;
	p.alpha = p.alpha_start = color.w;
	p.timer = p.max_timer = 1.0f;
}

void particle_system::ClearBillboards(int slot)
{
	if (slot >= 0 && slot < num_particles)
		ReleaseSlot(slot);
}

void particle_system::ClearAll()
{
	std::fill(freeSlotMasks.begin(), freeSlotMasks.end(), ~std::uint64_t{0});
	for (int i = 0; i < num_particles; i++)
	{
		data[i] = {};
		data[i].type = -1.0f;
	}

	m_projectileGroups.clear();
	m_projectileImpacts.clear();
}

void particle_system::BeginProjectileGroupImpact(uint32_t groupId,const DirectX::XMFLOAT3& hitPosition,
	const DirectX::XMFLOAT3& direction, float fadeDuration)
{
	if (groupId == 0)
		return;

	DirectX::XMFLOAT3 dir = direction;

	float dirLength = sqrtf(
			dir.x * dir.x +
			dir.y * dir.y +
			dir.z * dir.z);

	if (dirLength <= 0.0001f)
		return;


	dir.x /= dirLength;
	dir.y /= dirLength;
	dir.z /= dirLength;


	ProjectileImpactState state{};
	state.position = hitPosition;
	state.direction = dir;
	state.timer = 0.0f;
	state.duration = (std::max)(fadeDuration,0.001f);
	m_projectileImpacts[groupId] = state;

    auto group = m_projectileGroups.find(groupId);
    if (group != m_projectileGroups.end())
    {
        group->second.front = hitPosition;
        group->second.direction = dir;
        group->second.hasFront = true;
    }

	for (int i = 0;
		i < num_particles;
		++i)
	{
		particle_data& p =
			data[i];


		if (p.type < 0)
			continue;

		if (!p.projectile)
			continue;

		if (p.groupId != groupId)
			continue;


		DirectX::XMFLOAT3 pos = { p.x,p.y,p.z };


		DirectX::XMFLOAT3 relative =
		{
			pos.x - hitPosition.x,
			pos.y - hitPosition.y,
			pos.z - hitPosition.z
		};


		float centerDistance =
			relative.x * dir.x +
			relative.y * dir.y +
			relative.z * dir.z;


		float halfLength = p.h * 0.5f;


		float backDistance = centerDistance - halfLength;

		float frontDistance = centerDistance + halfLength;


		if (backDistance >= 0.0f)
		{
			ReleaseSlot(i);
			p.projectile = false;
			continue;
		}


		if (frontDistance > 0.0f)
		{
			float newLength = -backDistance;

            if (newLength <= 0.00001f)
            {
                ReleaseSlot(i);
                p.projectile = false;
                continue;
            }


			float newCenterDistance = -newLength * 0.5f;

			float shift = newCenterDistance - centerDistance;

			p.x += dir.x * shift;
			p.y += dir.y * shift;
			p.z += dir.z * shift;

            p.beamHeadV = 1.0f - (1.0f - p.beamHeadV) * newLength / p.h;
            p.h = newLength;
		}


		p.ax = 0.0f;
		p.ay = 0.0f;
		p.az = 0.0f;

		p.applyForce = false;

		p.w_start = p.w;
		p.w_end = p.w;
		p.h_start = p.h;
		p.h_end = p.h;


		p.alpha_start = p.alpha;
	}
}
#pragma once
#include "System/Model.h"
#include <memory>
#include <DirectXCollision.h>
#include <SphereCast.h>
#include <algorithm>

enum CollisionLayer : uint32_t
{
	Layer_Player = 1 << 0,
	Layer_Enemy = 1 << 1,
	Layer_Checkpoint = 1 << 2,
	Layer_Stage = 1 << 3,
};

class Spherecast
{
public:
	uint64_t inital(Model* stage, const DirectX::XMFLOAT4X4& stageTransform, uint32_t layer,
		uint32_t mask);
	void Remove(uint64_t id);
	void clear();

	// スフィアキャスト
	bool SphereCast(
		const DirectX::XMFLOAT3& origin,
		const DirectX::XMFLOAT3& direction,
		float radius,
		float& distance,
		DirectX::XMFLOAT3& hitPosition,
		DirectX::XMFLOAT3& hitNormal,
		uint32_t casterLayer);

	bool RayCast(
		const DirectX::XMFLOAT3& start,
		const DirectX::XMFLOAT3& end,
		DirectX::XMFLOAT3& hitPosition,
		DirectX::XMFLOAT3& hitNormal);


private:
	struct CollisionMesh
	{
		uint64_t id = 0;

		uint32_t layer = Layer_Stage;
		uint32_t mask = 0xffffffff;

		struct Triangle
		{
			DirectX::XMFLOAT3	positions[3];
			DirectX::XMFLOAT3	normal;
			int type;
			void* owner;
		};
		std::vector<Triangle>	triangles;

		struct Area
		{
			DirectX::BoundingBox	boundingBox;
			std::vector<int>		triangleIndices;
		};
		std::vector<Area>		areas;

	};

	uint64_t m_nextCollisionID = 1;
	std::vector<CollisionMesh> m_collisionMeshes;

private:
	DirectX::XMVECTOR ClosestPointOnTriangle(DirectX::XMVECTOR P,
		DirectX::XMVECTOR A, DirectX::XMVECTOR B, DirectX::XMVECTOR C);

	
public:
	static Spherecast& Instance()
	{
		static Spherecast instance;
		return instance;
	}

};


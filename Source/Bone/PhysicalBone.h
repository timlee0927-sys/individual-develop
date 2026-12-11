#pragma once
#include "System/Model.h"
#include <memory>

struct CollisionBone
{
	Model::Node* node = nullptr;
	DirectX::XMFLOAT3	offset;
	float				radius = 0.1f;
};

struct PhysicsBone
{
	Model::Node* node = nullptr;
	bool         isRoot = false;
	float collisionRadius = 0.1f;
	DirectX::XMFLOAT3	localPosition;
	DirectX::XMFLOAT4	localRotation;
	DirectX::XMFLOAT4	defaultLocalRotation;
	DirectX::XMFLOAT4X4	defaultLocalTransform;
	DirectX::XMFLOAT4X4	worldTransform;
	DirectX::XMFLOAT3	oldWorldPosition;
};

class PhysicalBone
{
public:
	static void ComputePhysicsBones(
		std::vector<PhysicsBone>& bones,
		const std::vector<CollisionBone>& collisionBones,
		const DirectX::XMFLOAT3& force,
		float maxVelocity);

private:
	static void ComputeCollisionBones(
		const std::vector<CollisionBone>& collisionBones,
		DirectX::XMVECTOR& Position,
		float radius);
};
#include "PhysicalBone.h"

// コリジョン骨
void PhysicalBone::ComputeCollisionBones(const std::vector<CollisionBone>& collisionBones, DirectX::XMVECTOR& Position, float radius)
{
    for (const CollisionBone& bone : collisionBones)
    {
        DirectX::XMMATRIX WorldTransform = DirectX::XMLoadFloat4x4(&bone.node->worldTransform);
        DirectX::XMVECTOR Offset = DirectX::XMLoadFloat3(&bone.offset);
        DirectX::XMVECTOR WorldPosition = DirectX::XMVector3Transform(Offset, WorldTransform);

        DirectX::XMVECTOR Vec = DirectX::XMVectorSubtract(Position, WorldPosition);
        DirectX::XMVECTOR LengthSq = DirectX::XMVector3LengthSq(Vec);
        float lengthSq = DirectX::XMVectorGetX(LengthSq);
        float range = bone.radius + radius;
        if (lengthSq < range * range)
        {
            Vec = DirectX::XMVector3Normalize(Vec);
            Position = DirectX::XMVectorAdd(WorldPosition, DirectX::XMVectorScale(Vec, range));
        }
    }
}

// 物理ボーン計算処理
void PhysicalBone::ComputePhysicsBones(
    std::vector<PhysicsBone>& bones,
    const std::vector<CollisionBone>& collisionBones,
    const DirectX::XMFLOAT3& force,
    float maxVelocity)
{

    DirectX::XMVECTOR Force = DirectX::XMLoadFloat3(&force);

    // ルートボーンのワールド行列更新
    PhysicsBone& root = bones.at(0);
    root.worldTransform = root.node->worldTransform;

    for (size_t i = 1; i < bones.size(); ++i)
    {
        PhysicsBone& bone = bones[i - 1];
        PhysicsBone& child = bones[i];

        if (bone.isRoot)
        {
            bone.worldTransform = bone.node->worldTransform;

            DirectX::XMMATRIX ParentWorldTransform = DirectX::XMLoadFloat4x4(&bone.worldTransform);
            DirectX::XMMATRIX ChildLocalPositionTransform = DirectX::XMMatrixTranslation(child.localPosition.x, child.localPosition.y, child.localPosition.z);
            DirectX::XMMATRIX ChildLocalRotationTransform = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&child.defaultLocalRotation));
            DirectX::XMMATRIX ChildLocalTransform = DirectX::XMMatrixMultiply(ChildLocalRotationTransform, ChildLocalPositionTransform);
            DirectX::XMMATRIX ChildWorldTransform = DirectX::XMMatrixMultiply(ChildLocalTransform, ParentWorldTransform);
            DirectX::XMStoreFloat4x4(&child.worldTransform, ChildWorldTransform);

            // oldWorldPosition もリセットして、次フレームの速度計算が
            // 急に跳ねないようにする
            DirectX::XMVECTOR ChildWorldPosition = ChildWorldTransform.r[3];
            DirectX::XMStoreFloat3(&child.oldWorldPosition, ChildWorldPosition);

            bone.node->worldTransform = bone.worldTransform;
            child.node->worldTransform = child.worldTransform;
            continue;   // ← この bone は物理演算をスキップ
        }
        DirectX::XMMATRIX ChildWorldTransform = DirectX::XMLoadFloat4x4(&child.worldTransform);
        DirectX::XMVECTOR ChildOldWorldPosition = DirectX::XMLoadFloat3(&child.oldWorldPosition);
        DirectX::XMVECTOR ChildWorldPosition = ChildWorldTransform.r[3];
        DirectX::XMStoreFloat3(&child.oldWorldPosition, ChildWorldPosition);

        // 前回位置から今回位置の差分と重力による速力を算出する
        DirectX::XMVECTOR Velocity = DirectX::XMVectorSubtract(ChildWorldPosition, ChildOldWorldPosition);
        DirectX::XMVECTOR LengthSq = DirectX::XMVector3LengthSq(Velocity);
        if (DirectX::XMVectorGetX(LengthSq) > maxVelocity * maxVelocity)
        {
            Velocity = DirectX::XMVectorScale(DirectX::XMVector3Normalize(Velocity), maxVelocity);
        }
        Velocity = DirectX::XMVectorScale(Velocity, 0.9f);
        Velocity = DirectX::XMVectorAdd(Velocity, Force);

        // 子ボーンの位置を動かす
        ChildWorldPosition = DirectX::XMVectorAdd(ChildWorldPosition, Velocity);

        // コリジョン
        ComputeCollisionBones(collisionBones, ChildWorldPosition, child.collisionRadius);

        // デフォルトワールド行列
        DirectX::XMMATRIX ParentWorldTransform = DirectX::XMLoadFloat4x4(&bone.node->parent->worldTransform);
        DirectX::XMMATRIX DefaultLocalTransform = DirectX::XMLoadFloat4x4(&bone.defaultLocalTransform);
        DirectX::XMMATRIX DefaultWorldTransform = DirectX::XMMatrixMultiply(DefaultLocalTransform, ParentWorldTransform);
        DirectX::XMFLOAT4X4 defaultWorldTransform;
        DirectX::XMStoreFloat4x4(&defaultWorldTransform, DefaultWorldTransform);

        // 最終的なボーンの方向
        DirectX::XMMATRIX WorldTransform = DirectX::XMLoadFloat4x4(&bone.worldTransform);
        DirectX::XMVECTOR WorldPosition = WorldTransform.r[3];
        DirectX::XMVECTOR WorldTargetDirection = DirectX::XMVectorSubtract(ChildWorldPosition, WorldPosition);
        WorldTargetDirection = DirectX::XMVector3Normalize(WorldTargetDirection);
        // 初期状態の親のボーン方向
        DirectX::XMVECTOR ChildLocalPosition = DirectX::XMLoadFloat3(&child.localPosition);
        DirectX::XMVECTOR WorldDefaultDirection = DirectX::XMVector3TransformNormal(ChildLocalPosition, DefaultWorldTransform);
        WorldDefaultDirection = DirectX::XMVector3Normalize(WorldDefaultDirection);
        // 回転角度算出
        DirectX::XMVECTOR Dot = DirectX::XMVector3Dot(WorldDefaultDirection, WorldTargetDirection);
        float angle = acosf(DirectX::XMVectorGetX(Dot));
        if (fabsf(angle) > 0.001f)
        {
            // 回転軸算出
            DirectX::XMVECTOR WorldAxis = DirectX::XMVector3Cross(WorldDefaultDirection, WorldTargetDirection);
            if (DirectX::XMVector3NotEqual(WorldAxis, DirectX::XMVectorZero()))
            {
                WorldAxis = DirectX::XMVector3Normalize(WorldAxis);

                // 回転軸をローカル空間変換
                DirectX::XMMATRIX DefaultInverseWorldTransform = DirectX::XMMatrixInverse(nullptr, DefaultWorldTransform);
                DirectX::XMVECTOR LocalAxis = DirectX::XMVector3TransformNormal(WorldAxis, DefaultInverseWorldTransform);
                LocalAxis = DirectX::XMVector3Normalize(LocalAxis);

                // 回転処理
                DirectX::XMMATRIX LocalRotationAxis = DirectX::XMMatrixRotationAxis(LocalAxis, angle);
                WorldTransform = DirectX::XMMatrixMultiply(LocalRotationAxis, DefaultWorldTransform);
                DirectX::XMStoreFloat4x4(&bone.worldTransform, WorldTransform);

                // ローカル空間変換
                DirectX::XMMATRIX LocalTransform = DirectX::XMMatrixMultiply(WorldTransform, DefaultInverseWorldTransform);
                DirectX::XMVECTOR LocalRotation = DirectX::XMQuaternionRotationMatrix(LocalTransform);

                DirectX::XMVECTOR DefaultLocalRotation = DirectX::XMLoadFloat4(&bone.defaultLocalRotation);
                LocalRotation = DirectX::XMQuaternionSlerp(LocalRotation, DefaultLocalRotation, 0.1f);

                DirectX::XMStoreFloat4(&bone.localRotation, LocalRotation);
            }

            // 子ワールド行列更新
            DirectX::XMMATRIX ChildLocalPositionTransform = DirectX::XMMatrixTranslation(child.localPosition.x, child.localPosition.y, child.localPosition.z);
            DirectX::XMMATRIX ChildLocalRotationTransform = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&child.localRotation));
            DirectX::XMMATRIX ChildLocalTransform = DirectX::XMMatrixMultiply(ChildLocalRotationTransform, ChildLocalPositionTransform);
            ChildWorldTransform = DirectX::XMMatrixMultiply(ChildLocalTransform, WorldTransform);
            DirectX::XMStoreFloat4x4(&child.worldTransform, ChildWorldTransform);
        }
        else
        {
            // ワールド行列更新
            DirectX::XMVECTOR LocalRotation = DirectX::XMLoadFloat4(&bone.localRotation);
            DirectX::XMMATRIX LocalTransform = DirectX::XMMatrixRotationQuaternion(LocalRotation);
            LocalTransform.r[3] = DirectX::XMVectorSet(bone.localPosition.x, bone.localPosition.y, bone.localPosition.z, 1);
            WorldTransform = DirectX::XMMatrixMultiply(LocalTransform, ParentWorldTransform);
            DirectX::XMStoreFloat4x4(&bone.worldTransform, WorldTransform);

            // 子ワールド行列更新
            DirectX::XMMATRIX ChildLocalPositionTransform = DirectX::XMMatrixTranslation(child.localPosition.x, child.localPosition.y, child.localPosition.z);
            DirectX::XMMATRIX ChildLocalRotationTransform = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&child.localRotation));
            DirectX::XMMATRIX ChildLocalTransform = DirectX::XMMatrixMultiply(ChildLocalRotationTransform, ChildLocalPositionTransform);
            ChildWorldTransform = DirectX::XMMatrixMultiply(ChildLocalTransform, WorldTransform);
            DirectX::XMStoreFloat4x4(&child.worldTransform, ChildWorldTransform);
        }
        // ノードに反映
        bone.node->worldTransform = bone.worldTransform;
        bone.node->rotation = bone.localRotation;
        child.node->worldTransform = child.worldTransform;
    }

}
#include "IKbone.h"
#include <algorithm>

void IKbone::UpdateLookAtIK(float elapsedTime,LookAtIKBone& lookAtIKBone,DirectX::XMFLOAT4X4 transform,
    DirectX::XMFLOAT3 targetposition, std::shared_ptr<Model> model, bool canTrack, bool vertical)
{
    Model::Node* node = lookAtIKBone.node;
    if (node == nullptr) return;

    // Boss Root World Transform
    DirectX::XMMATRIX BossWorld = DirectX::XMLoadFloat4x4(&transform);
    DirectX::XMVECTOR BossForward = BossWorld.r[2];
    BossForward = DirectX::XMVector3Normalize(BossForward);
    if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(BossForward)) < 0.0001f) return;

    // Boss Position
    DirectX::XMMATRIX NodeWorld = DirectX::XMLoadFloat4x4(&node->worldTransform);
    DirectX::XMVECTOR BonePosition = NodeWorld.r[3];

    // Tracking
    if (canTrack && !lookAtIKBone.recovering)
    {
        DirectX::XMVECTOR PlayerPosition = DirectX::XMLoadFloat3(&targetposition);
        DirectX::XMVECTOR ToPlayer = DirectX::XMVectorSubtract(PlayerPosition, BonePosition);
        if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(ToPlayer)) < 0.0001f) return;

        // YAW
        DirectX::XMVECTOR BossForwardFlat = DirectX::XMVectorSetY(BossForward, 0.0f);
        DirectX::XMVECTOR ToPlayerFlat = DirectX::XMVectorSetY(ToPlayer, 0.0f);

        if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(BossForwardFlat)) > 0.0001f &&
            DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(ToPlayerFlat)) > 0.0001f)
        {
            BossForwardFlat = DirectX::XMVector3Normalize(BossForwardFlat);
            ToPlayerFlat = DirectX::XMVector3Normalize(ToPlayerFlat);

            float dot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(BossForwardFlat, ToPlayerFlat));
            dot = (std::clamp)(dot, -1.0f, 1.0f);

            float crossY = DirectX::XMVectorGetY(DirectX::XMVector3Cross(BossForwardFlat, ToPlayerFlat));
            float targetYaw = std::atan2(crossY, dot);

            const float maxTrackingAngleL = DirectX::XMConvertToRadians(m_lookat.maxTrackingAngleL);
            const float maxTrackingAngleR = DirectX::XMConvertToRadians(m_lookat.maxTrackingAngleR);

            targetYaw = (std::clamp)(targetYaw, -maxTrackingAngleL, maxTrackingAngleR);
            lookAtIKBone.targetYaw = targetYaw * lookAtIKBone.weight;
        }

        // PITCH
        if (vertical)
        {
            float horizontalLength =
                std::sqrt(
                    DirectX::XMVectorGetX(ToPlayer) * DirectX::XMVectorGetX(ToPlayer) +
                    DirectX::XMVectorGetZ(ToPlayer) * DirectX::XMVectorGetZ(ToPlayer));

            float height = DirectX::XMVectorGetY(ToPlayer);

            if (horizontalLength > 0.0001f)
            {
                float targetPitch = std::atan2(height, horizontalLength);

                const float maxPitchUp = DirectX::XMConvertToRadians(m_lookat.maxPitchUp);
                const float maxPitchDown = DirectX::XMConvertToRadians(m_lookat.maxPitchDown);

                targetPitch = (std::clamp)(targetPitch, -maxPitchDown, maxPitchUp);
                lookAtIKBone.targetPitch = targetPitch * lookAtIKBone.weight;
            }
        }
    }

    // Smooth
    float frame = ConvertToGameFrame(elapsedTime);
    float trackingSpeed = m_lookat.trackingSpeed;
    if (lookAtIKBone.recovering) trackingSpeed = m_lookat.recoverSpeed;

    float smooth = 1.0f - std::exp(-trackingSpeed * frame);
    smooth = (std::clamp)(smooth, 0.0f, 1.0f);

    lookAtIKBone.currentYaw += (lookAtIKBone.targetYaw - lookAtIKBone.currentYaw) * smooth;
    lookAtIKBone.currentPitch += (lookAtIKBone.targetPitch - lookAtIKBone.currentPitch) * smooth;

    // Recovery
    if (lookAtIKBone.recovering &&
        std::abs(lookAtIKBone.currentYaw) < 0.001f &&
        std::abs(lookAtIKBone.currentPitch) < 0.001f)
    {
        lookAtIKBone.currentYaw = 0.0f;
        lookAtIKBone.currentPitch = 0.0f;
        lookAtIKBone.targetYaw = 0.0f;
        lookAtIKBone.targetPitch = 0.0f;
        lookAtIKBone.recovering = false;
    }

    // no IK rotation
    if (std::abs(lookAtIKBone.currentYaw) < 0.0001f &&
        std::abs(lookAtIKBone.currentPitch) < 0.0001f)
        return;

    //World Yaw + Pitch
    DirectX::XMVECTOR WorldYaw =
        DirectX::XMQuaternionRotationAxis(DirectX::XMVectorSet(0, 1, 0, 0),lookAtIKBone.currentYaw);

    DirectX::XMVECTOR BossRight = BossWorld.r[0];
    BossRight = DirectX::XMVector3Normalize(BossRight);

    DirectX::XMVECTOR WorldPitch =
        DirectX::XMQuaternionRotationAxis(BossRight,-lookAtIKBone.currentPitch);

    // Yaw + Pitch
    DirectX::XMVECTOR WorldRotation =
        DirectX::XMQuaternionMultiply(WorldPitch, WorldYaw);

    WorldRotation = DirectX::XMQuaternionNormalize(WorldRotation);

    // World Space -> Parent Local Space
    DirectX::XMVECTOR LocalDelta;

    if (node->parentIndex >= 0)
    {
        Model::Node& parent = model->GetNodes()[node->parentIndex];
        DirectX::XMMATRIX ParentWorld = DirectX::XMLoadFloat4x4(&parent.worldTransform);

        DirectX::XMVECTOR ParentScale;
        DirectX::XMVECTOR ParentRotation;
        DirectX::XMVECTOR ParentTranslation;

        DirectX::XMMatrixDecompose(&ParentScale,&ParentRotation,&ParentTranslation,ParentWorld);

        ParentRotation = DirectX::XMQuaternionNormalize(ParentRotation);
        DirectX::XMVECTOR ParentInverse = DirectX::XMQuaternionInverse(ParentRotation);

        LocalDelta = DirectX::XMQuaternionMultiply(ParentRotation, WorldRotation);
        LocalDelta = DirectX::XMQuaternionMultiply(LocalDelta, ParentInverse);
        LocalDelta = DirectX::XMQuaternionNormalize(LocalDelta);
    }
    else
    {
        LocalDelta = WorldRotation;
    }

    // Animation Pose に追加
    DirectX::XMVECTOR LocalRotation = DirectX::XMLoadFloat4(&node->rotation);
    LocalRotation = DirectX::XMQuaternionMultiply(LocalRotation, LocalDelta);
    LocalRotation = DirectX::XMQuaternionNormalize(LocalRotation);
    DirectX::XMStoreFloat4(&node->rotation, LocalRotation);

    ComputeWorldTransform(node, transform);
}

void IKbone::ResetLookAtIK(std::vector<LookAtIKBone>& lookAtChain)
{
    for (LookAtIKBone& bone : lookAtChain)
    {
        bone.targetYaw = 0.0f;
        bone.targetPitch = 0.0f;
        bone.recovering = true;
    }
}

void IKbone::SetLookAtIKParam(DirectX::XMFLOAT2 Yaw, DirectX::XMFLOAT2 Pitch, float trackingSpeed, float recoverSpeed)
{
    m_lookat.maxTrackingAngleL = Yaw.x;
    m_lookat.maxTrackingAngleR = Yaw.y;
    m_lookat.maxPitchUp = Pitch.x;
    m_lookat.maxPitchDown = Pitch.y;
    m_lookat.trackingSpeed = trackingSpeed;
    m_lookat.recoverSpeed = recoverSpeed;   
}


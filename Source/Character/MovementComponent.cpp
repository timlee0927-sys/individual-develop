#include "MovementComponent.h"

void MovementComponent::Move(float elapsedTime, float vx, float vz, float speed)
{
    //移動ベクトル
    MovementData.moveVecX = vx;
    MovementData.moveVecZ = vz;

    MovementData.maxMoveSpeed = speed;

}

void MovementComponent::Turn(float elapsedTime, float& angleY, float vx, float vz, float speed)
{
    const float length = sqrtf(vx * vx + vz * vz);

    if (length < 0.0001f)
        return;

    auto wrapAngle = [](float angle) {
        while (angle > DirectX::XM_PI) angle -= DirectX::XM_2PI;
        while (angle < -DirectX::XM_PI) angle += DirectX::XM_2PI;
        return angle;
        };

    const float targetYaw = atan2f(vx, vz);
    const float deltaYaw = wrapAngle(targetYaw - angleY);
    const float maxTurn = speed * elapsedTime; // turnSpeed の単位は radians / second
    const float turn = std::clamp(deltaYaw, -maxTurn, maxTurn);

    angleY = wrapAngle(angleY + turn);
}

void MovementComponent::AddImpulse(const DirectX::XMFLOAT3& impulse)
{
    MovementData.velocity.x += impulse.x;
    MovementData.velocity.y += impulse.y;
    MovementData.velocity.z += impulse.z;
}

void MovementComponent::UpdateVelocity(float elapsedTime, DirectX::XMFLOAT3& rootMotion, DirectX::XMFLOAT3& position, std::function<void()> onLanding)
{

    UpdateVerticalVelocity(elapsedTime);
    UpdateVerticalMove(elapsedTime,position, onLanding);

    UpdateHorizontalVelocity(elapsedTime);
    UpdateHorizontalMove(elapsedTime, rootMotion, position, onLanding);
}

void MovementComponent::UpdateVerticalVelocity(float elapsedTime)
{
    //gravity
    MovementData.velocity.y += MovementData.gravity * elapsedTime;
}

void MovementComponent::UpdateVerticalMove(float elapsedTime, DirectX::XMFLOAT3& position, std::function<void()> onLanding)
{
    //position
    float moveY = MovementData.velocity.y * elapsedTime;
    if (MovementData.isGround && MovementData.velocity.y <= 0.0f && elapsedTime > 0.0f)
    {
        moveY = (std::min)(moveY, -0.002f);
    }

    const DirectX::XMFLOAT3 move = { 0.0f, moveY, 0.0f };
    MoveAndSlide(position, move, true, elapsedTime, onLanding);

}

void MovementComponent::UpdateHorizontalVelocity(float elapsedTime)
{
    knockbackData.FrameMove = {};
    knockbackData.usedKnockbackThisFrame = false;

    if (knockbackData.Remaining > 0.0f)
    {
        knockbackData.usedKnockbackThisFrame = true;
        float dt = (std::min)(elapsedTime, knockbackData.Remaining);

        float& vx = MovementData.velocity.x;
        float& vz = MovementData.velocity.z;

        float oldSpeed = sqrtf(vx * vx + vz * vz);

        if (oldSpeed > 0.0001f)
        {
            float dirX = vx / oldSpeed;
            float dirZ = vz / oldSpeed;

            // 最終フレームで減速しすぎて速度が 0 未満になるのを防ぐ
            float moveTime = (std::min)(dt,oldSpeed / knockbackData.Deceleration);

            float newSpeed = (std::max)(0.0f,oldSpeed - knockbackData.Deceleration * moveTime);

            // 平均速度からこのフレームの移動量を計算
            float frameDistance =(oldSpeed + newSpeed) * 0.5f * moveTime;

            knockbackData.FrameMove.x = dirX * frameDistance;
            knockbackData.FrameMove.z = dirZ * frameDistance;

            vx = dirX * newSpeed;
            vz = dirZ * newSpeed;

            if (newSpeed <= 0.0001f)
            {
                vx = 0.0f;
                vz = 0.0f;
                knockbackData.Remaining = 0.0f;
            }
            else
            {
                knockbackData.Remaining = (std::max)(0.0f, knockbackData.Remaining - dt);
            }
        }
        else
        {
            vx = 0.0f;
            vz = 0.0f;
            knockbackData.Remaining = 0.0f;
        }

        return;
    }

    if (MovementData.brakeRemaining > 0.0f)
    {
        const float t = std::clamp(
            elapsedTime / MovementData.brakeRemaining,0.0f,1.0f);

        MovementData.velocity.x *= (1.0f - t);
        MovementData.velocity.z *= (1.0f - t);

        MovementData.brakeRemaining -= elapsedTime;

        if (MovementData.brakeRemaining <= 0.0f)
        {
            MovementData.brakeRemaining = 0.0f;
            MovementData.velocity.x = 0.0f;
            MovementData.velocity.z = 0.0f;
        }

        return;
    }

    if (MovementData.useTargetGroundVelocity && MovementData.isGround)
    {
        float& vx = MovementData.velocity.x;
        float& vz = MovementData.velocity.z;
        const float dt = (std::max)(0.0f, elapsedTime);
        const float speed = std::sqrt(vx * vx + vz * vz);
        const float maxSpeed = (std::max)(0.0f, MovementData.maxMoveSpeed);

        if (speed > maxSpeed + 0.001f)
        {
            const float newSpeed = (std::max)(0.0f,
                speed - (std::max)(0.0f, MovementData.friction) * dt);
            const float scale = speed > 0.0001f ? newSpeed / speed : 0.0f;
            vx *= scale;
            vz *= scale;
            MovementData.moveVecX = MovementData.moveVecZ = 0.0f;
            return;
        }

        const float inputLength = std::sqrt(
            MovementData.moveVecX * MovementData.moveVecX +
            MovementData.moveVecZ * MovementData.moveVecZ);
        const bool hasInput = inputLength > 0.0001f;
        const float targetScale = hasInput
            ? maxSpeed * (std::min)(inputLength, 1.0f) / inputLength : 0.0f;
        const float targetX = MovementData.moveVecX * targetScale;
        const float targetZ = MovementData.moveVecZ * targetScale;
        const float dx = targetX - vx;
        const float dz = targetZ - vz;
        const float deltaLength = std::sqrt(dx * dx + dz * dz);
        const float response = (std::max)(0.0f, hasInput
            ? MovementData.acceleration : MovementData.friction);
        const float maxDelta = response * dt;

        if (deltaLength <= maxDelta || deltaLength < 0.0001f)
        {
            vx = targetX;
            vz = targetZ;
        }
        else
        {
            vx += dx * (maxDelta / deltaLength);
            vz += dz * (maxDelta / deltaLength);
        }
        return;
    }

    float length = sqrtf(MovementData.velocity.x * MovementData.velocity.x + MovementData.velocity.z * MovementData.velocity.z);

    if (length > 0.0f)
    {
        float currentFriction = MovementData.friction;

        float friction = currentFriction * elapsedTime;

        // 空中での抵抗を調整
        if (!MovementData.isGround)
        {
            friction *= MovementData.airControl;
        }

        if (length > friction)
        {
            float dirX = MovementData.velocity.x / length;
            float dirZ = MovementData.velocity.z / length;

            MovementData.velocity.x -= friction * dirX;
            MovementData.velocity.z -= friction * dirZ;
        }
        else
        {
            MovementData.velocity.x = 0;
            MovementData.velocity.z = 0;
        }
    }

    length = sqrtf(MovementData.velocity.x * MovementData.velocity.x + MovementData.velocity.z * MovementData.velocity.z);

    if (length <= MovementData.maxMoveSpeed)
    {
        float moveVecLength = sqrtf(MovementData.moveVecX * MovementData.moveVecX + MovementData.moveVecZ * MovementData.moveVecZ);
        if (moveVecLength > 0.0f)
        {
            float acceleration = MovementData.acceleration * elapsedTime;
            float dirX = MovementData.moveVecX / moveVecLength;
            float dirZ = MovementData.moveVecZ / moveVecLength;

            if (!MovementData.isGround)
            {
                acceleration *= MovementData.airControl;
            }

            MovementData.velocity.x += dirX * acceleration;
            MovementData.velocity.z += dirZ * acceleration;

            // プレイヤーの操作による速度を maxMoveSpeed 以下に制限
            float newLength = sqrtf(MovementData.velocity.x * MovementData.velocity.x + MovementData.velocity.z * MovementData.velocity.z);
            if (newLength > MovementData.maxMoveSpeed)
            {
                MovementData.velocity.x = MovementData.velocity.x / newLength * MovementData.maxMoveSpeed;
                MovementData.velocity.z = MovementData.velocity.z / newLength * MovementData.maxMoveSpeed;
            }
        }
    }
    else
    {
        // 吹き飛ばし速度が maxMoveSpeed を超えている間は、プレイヤーのスティック入力を無視する。吹き飛ばされている間に操作で急ブレーキをかけられないようにする。
        MovementData.moveVecX = 0;
        MovementData.moveVecZ = 0;
    }

}



void MovementComponent::UpdateHorizontalMove(float elapsedTime, DirectX::XMFLOAT3& rootMotion, DirectX::XMFLOAT3& position, std::function<void()> onLanding)
{
    const bool movedByKnockback = knockbackData.usedKnockbackThisFrame;
    const DirectX::XMFLOAT3 beforeMove = position;
    DirectX::XMFLOAT3 moveXZ = {};
    if (knockbackData.usedKnockbackThisFrame)
    {
        // Knockback には計算済みの移動量を使う
        moveXZ = knockbackData.FrameMove;
    }
    else
    {
        moveXZ =
        {
            MovementData.velocity.x * elapsedTime + rootMotion.x,
            0,
            MovementData.velocity.z * elapsedTime + rootMotion.z
        };
    }
    rootMotion = { 0.0f, 0.0f, 0.0f };
    knockbackData.FrameMove = {};
    knockbackData.usedKnockbackThisFrame = false;
    MoveAndSlide(position,moveXZ, false, elapsedTime,onLanding);
    if (movedByKnockback)
    {
        const float dx = position.x - beforeMove.x;
        const float dz = position.z - beforeMove.z;
        const float travelled = std::sqrt(dx * dx + dz * dz);
        knockbackData.TravelledDistance = (std::min)(knockbackData.TargetDistance,
                knockbackData.TravelledDistance + travelled);
    }

}

void MovementComponent::MoveAndSlide(DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& move, bool vertical, float elapsedTime, std::function<void()> onLanding)
{
    DirectX::XMVECTOR Position = DirectX::XMLoadFloat3(&position);
    DirectX::XMVECTOR Move = DirectX::XMLoadFloat3(&move);
    DirectX::XMVECTOR CenterOffset = DirectX::XMVectorSet(0, sphereCastFactor.sphereRadius + sphereCastFactor.stepOffset + sphereCastFactor.skinWidth, 0, 0);

    // スフィアキャストによる移動＆滑り処理
    {
        if (vertical)
            MovementData.isGround = false;
        for (int i = 0; i < 3; i++)
        {

            float distance = DirectX::XMVectorGetX(DirectX::XMVector3Length(Move));
            if (distance < 0.0001f) break;

            distance += sphereCastFactor.skinWidth;
            if (vertical)
            {
                distance += sphereCastFactor.stepOffset;
            }


            // Origin / Direction
            DirectX::XMVECTOR Origin = DirectX::XMVectorAdd(Position, CenterOffset);
            DirectX::XMVECTOR Direction = DirectX::XMVector3Normalize(Move);

            DirectX::XMFLOAT3 origin, direction;
            DirectX::XMStoreFloat3(&origin, Origin);
            DirectX::XMStoreFloat3(&direction, Direction);

            DirectX::XMFLOAT3 hitPosition, hitNormal;

            if (Spherecast::Instance().SphereCast(origin, direction, sphereCastFactor.sphereRadius, distance, hitPosition, hitNormal, sphereCastFactor.mask))
            {
                // 余分に足した分を戻す
                distance -= sphereCastFactor.skinWidth;
                if (vertical)
                {
                    distance -= sphereCastFactor.stepOffset;
                }

                // 実際の移動量
                DirectX::XMVECTOR Vec = DirectX::XMVectorScale(Direction, distance);
                Position = DirectX::XMVectorAdd(Position, Vec);

                DirectX::XMVECTOR HitNormal = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&hitNormal));

                // スロープ判定（縦移動時）
                if (vertical)
                {
                    DirectX::XMVECTOR Up = DirectX::XMVectorSet(0, 1, 0, 1);
                    float dot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(HitNormal, Up));
                    float angle = DirectX::XMConvertToDegrees(acosf(std::clamp(dot, -1.0f, 1.0f)));

                    // 登れる角度なら滑り処理しない
                    if (angle <= sphereCastFactor.slopeLimit)
                    {
                        if (onLanding) onLanding();
                        position.y = hitPosition.y;
                        MovementData.velocity.y = 0;
                        break;
                    }
                }
                // 滑り処理
                Move = DirectX::XMVectorSubtract(Move, Vec);

                // 壁に沿った移動ベクトル
                HitNormal = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&hitNormal));
                Move = DirectX::XMVectorSubtract(Move,
                    DirectX::XMVectorScale(HitNormal, DirectX::XMVectorGetX(DirectX::XMVector3Dot(Move, HitNormal))));
            }
            else
            {
                // ヒットしなければ普通に移動
                Position = DirectX::XMVectorAdd(Position, Move);
                break;
            }
        }
    }

    DirectX::XMStoreFloat3(&position, Position);
}

void MovementComponent::StartKnockback(const DirectX::XMFLOAT3& direction,
    float horizontalSpeed, float horizontalDistance, float upwardSpeed)
{
    knockbackData.Started = true;
    knockbackData.TravelledDistance = 0.0f;
    knockbackData.TargetDistance =  (std::max)(0.0f, horizontalDistance);
    knockbackData.Remaining = 0.0f;
    knockbackData.Deceleration = 0.0f;
    knockbackData.FrameMove = {};
    knockbackData.usedKnockbackThisFrame = false;
    MovementData.velocity.x = MovementData.velocity.z = 0.0f;
    MovementData.velocity.y = upwardSpeed;
    if (MovementData.velocity.y > 0.0f) MovementData.isGround = false;
    if (horizontalSpeed <= 0.0f || knockbackData.TargetDistance <= 0.0001f) return;

    // 水平なノックバック方向を正規化
    float length = sqrtf(direction.x * direction.x + direction.z * direction.z);

    if (length < 0.0001f)
        return;

    float dirX = direction.x / length;
    float dirZ = direction.z / length;

    MovementData.brakeRemaining = 0.0f;

    MovementData.moveVecX = 0.0f;
    MovementData.moveVecZ = 0.0f;

    MovementData.velocity.x = dirX * horizontalSpeed;
    MovementData.velocity.z = dirZ * horizontalSpeed;
    MovementData.velocity.y = upwardSpeed;

    if (upwardSpeed > 0.0f)
        MovementData.isGround = false;

    knockbackData.Deceleration =
        (horizontalSpeed * horizontalSpeed) /
        (2.0f * horizontalDistance);

    knockbackData.Remaining =
        (2.0f * horizontalDistance) / horizontalSpeed;

    knockbackData.FrameMove = {};
    knockbackData.usedKnockbackThisFrame = false;
    
}
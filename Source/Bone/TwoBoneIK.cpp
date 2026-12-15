#include "IKbone.h"
#include "Collision/Spherecast.h"
#include "Scene/stage.h"


void IKbone::UpdateTwoBoneIK(FootIKBone& left, FootIKBone& right, bool applyFootIK, DirectX::XMFLOAT3 position, float radius, std::shared_ptr<Model>model, int hipsNodeIndex, DirectX::XMFLOAT3& hipsOffset, DirectX::XMFLOAT4X4 transform)
{
	bool processedFootIK = false;
	if (applyFootIK)
	{
		float maxOffset = 0.25f;	// 腰骨を下げる最大幅
		// 地面に向けてレイキャスト
		DirectX::XMFLOAT3 rayStart, rayEnd;
		rayStart.x = position.x;
		rayStart.y = position.y + radius;
		rayStart.z = position.z;

		rayEnd.x = position.x;
		rayEnd.y = position.y - maxOffset;
		rayEnd.z = position.z;

		DirectX::XMFLOAT3 hitposition, hitnormal;

		if (Spherecast::Instance().RayCast(rayStart, rayEnd,
			hitposition, hitnormal))
		{
			ComputeRaycastLegs(left,right);
			ComputeAnkleTarget(left, right);
			ApplyHipOffset(left, right,model, hipsNodeIndex, hipsOffset, transform);
			SolveFootIK(left, right,transform);
			processedFootIK = true;
		}
	}
	if (!processedFootIK)
	{
		DirectX::XMVECTOR HipsOffset = DirectX::XMLoadFloat3(&hipsOffset);
		HipsOffset = DirectX::XMVectorLerp(HipsOffset, DirectX::XMVectorZero(), 0.1f);
		DirectX::XMStoreFloat3(&hipsOffset, HipsOffset);
	}
}

void IKbone::ComputeRaycastLegs(FootIKBone& left, FootIKBone& right)
{
	auto raycastLegs = [this](FootIKBone& bone, float heightOffset)
		{

			bone.anklePosition.x = bone.footNode->worldTransform._41;
			bone.anklePosition.y = bone.footNode->worldTransform._42;
			bone.anklePosition.z = bone.footNode->worldTransform._43;

			bone.rayStart.x = bone.anklePosition.x;
			bone.rayStart.y = bone.anklePosition.y + heightOffset;
			bone.rayStart.z = bone.anklePosition.z;

			bone.rayEnd.x = bone.rayStart.x;
			bone.rayEnd.y = bone.rayStart.y - 100.0f;
			bone.rayEnd.z = bone.rayStart.z;

			bone.hit = Spherecast::Instance().RayCast(bone.rayStart, bone.rayEnd,
				bone.hitposition, bone.hitnormal);
		};
	raycastLegs(left, 0.1f);
	raycastLegs(right, 0.1f);
}

void IKbone::ComputeAnkleTarget(FootIKBone& left, FootIKBone& right)
{
	// 踵の最終的な位置を計算する
	auto computeAnkleTarget = [](FootIKBone& bone, float footHeight)
		{
			if (!bone.hit) return;

			DirectX::XMVECTOR RayStart = DirectX::XMLoadFloat3(&bone.rayStart);
			DirectX::XMVECTOR HitPosition = DirectX::XMLoadFloat3(&bone.hitposition);
			DirectX::XMVECTOR HitNormal = DirectX::XMLoadFloat3(&bone.hitnormal);
			DirectX::XMVECTOR Vec = DirectX::XMVectorSubtract(RayStart, HitPosition);
			DirectX::XMVECTOR ABLength = DirectX::XMVector3Dot(Vec, HitNormal);
			float abLength = DirectX::XMVectorGetX(ABLength);
			if (abLength == 0.f) return;

			DirectX::XMVECTOR B = DirectX::XMVectorSubtract(RayStart, DirectX::XMVectorMultiply(HitNormal, ABLength));
			DirectX::XMVECTOR IB = DirectX::XMVectorSubtract(RayStart, HitPosition);
			DirectX::XMVECTOR IBLength = DirectX::XMVector3Length(IB);
			float ibLength = DirectX::XMVectorGetX(IBLength);
			if (ibLength <= 0.0f)
			{
				DirectX::XMVECTOR C = DirectX::XMVectorAdd(HitPosition, DirectX::XMVectorScale(HitNormal, footHeight));
				DirectX::XMStoreFloat3(&bone.ankleTarget, C);
			}
			else
			{
				float ihLength = ibLength * footHeight / abLength;
				DirectX::XMVECTOR IH = DirectX::XMVectorScale(IB, ihLength / ibLength);
				DirectX::XMVECTOR H = DirectX::XMVectorAdd(HitPosition, IH);
				DirectX::XMVECTOR C = DirectX::XMVectorAdd(H, DirectX::XMVectorScale(HitNormal, footHeight));
				DirectX::XMStoreFloat3(&bone.ankleTarget, C);
			}
		};
	computeAnkleTarget(left, 0.04f);
	computeAnkleTarget(right, 0.04f);
}

DirectX::XMFLOAT3 IKbone::ComputeHipOffset(FootIKBone& left, FootIKBone& right)
{
	auto computeHipsOffset = [](FootIKBone& bone, DirectX::XMFLOAT3& offset, float& maxDot)
		{
			if (!bone.hit) return;

			DirectX::XMVECTOR AnkleTarget = DirectX::XMLoadFloat3(&bone.ankleTarget);
			DirectX::XMVECTOR AnklePosition = DirectX::XMLoadFloat3(&bone.anklePosition);
			DirectX::XMVECTOR AnkleToTarget = DirectX::XMVectorSubtract(AnkleTarget, AnklePosition);
			DirectX::XMVECTOR Down = DirectX::XMVectorSet(0, -1, 0, 0);
			DirectX::XMVECTOR Dot = DirectX::XMVector3Dot(AnkleToTarget, Down);
			float dot = DirectX::XMVectorGetX(Dot);
			if (dot > maxDot)
			{
				maxDot = dot;
				DirectX::XMVECTOR Offset = DirectX::XMVectorScale(Down, dot);
				DirectX::XMStoreFloat3(&offset, Offset);
			}
		};
	DirectX::XMFLOAT3 offset = { 0, 0, 0 };
	float maxDot = -FLT_MAX;
	computeHipsOffset(left, offset, maxDot);
	computeHipsOffset(right, offset, maxDot);

	return offset;
}

void IKbone::ApplyHipOffset(FootIKBone& left, FootIKBone& right,
	std::shared_ptr<Model>model, int hipsNodeIndex,
	DirectX::XMFLOAT3& hipsOffset, DirectX::XMFLOAT4X4 transform)
{
	DirectX::XMFLOAT3 targetOffset = ComputeHipOffset(left, right);
	// 腰骨調整
	DirectX::XMVECTOR HipsOffset = DirectX::XMLoadFloat3(&hipsOffset);
	DirectX::XMVECTOR Offset = DirectX::XMLoadFloat3(&targetOffset);
	HipsOffset = DirectX::XMVectorLerp(HipsOffset, Offset, 0.1f);
	DirectX::XMStoreFloat3(&hipsOffset, HipsOffset);

	Model::Node& hipNode = model->GetNodes().at(hipsNodeIndex);
	DirectX::XMMATRIX HipWorldTransform = DirectX::XMLoadFloat4x4(&hipNode.worldTransform);
	DirectX::XMMATRIX HipParentWorldTransform = DirectX::XMLoadFloat4x4(&hipNode.parent->worldTransform);
	DirectX::XMMATRIX InverseHipParentWorldTransform = DirectX::XMMatrixInverse(nullptr, HipParentWorldTransform);
	DirectX::XMVECTOR HipWorldPosition = DirectX::XMVectorAdd(HipWorldTransform.r[3], HipsOffset);
	DirectX::XMVECTOR HipLocalPosition = DirectX::XMVector3Transform(HipWorldPosition, InverseHipParentWorldTransform);
	DirectX::XMStoreFloat3(&hipNode.position, HipLocalPosition);
	ComputeWorldTransform(&hipNode,transform);
}

DirectX::XMVECTOR IKbone::ComputeStablePolePosition(FootIKBone& bone)
{
	using namespace DirectX;

	auto NodeWorldPosition = [](const Model::Node* node)
		{
			const XMFLOAT4X4& m = node->worldTransform;
			return XMVectorSet(m._41, m._42, m._43, 1.0f);
		};
	const XMVECTOR hip = NodeWorldPosition(bone.thighNode);
	const XMVECTOR knee = NodeWorldPosition(bone.legNode);
	const XMVECTOR ankle = NodeWorldPosition(bone.footNode);

	const float length = XMVectorGetX(XMVector3Length(ankle - hip));

	const XMVECTOR hipToAnkle =
		length > 0.0001f ? XMVector3Normalize(ankle - hip) : XMVectorSet(0, -1, 0, 0);

	const XMVECTOR hipToKnee = knee - hip;

	// hip->ankle 軸の方向成分を取り除くと、残るのは knee が曲がる平面の方向。
	XMVECTOR bendDirection =
		hipToKnee - hipToAnkle *
		XMVectorGetX(XMVector3Dot(hipToKnee, hipToAnkle));

	const float bendLength =
		XMVectorGetX(XMVector3Length(bendDirection));

	if (bendLength > 0.002f)
	{
		bendDirection = XMVector3Normalize(bendDirection);
		XMStoreFloat3(&bone.lastPoleDirectionWorld, bendDirection);
		bone.hasLastPoleDirection = true;
	}
	else if (bone.hasLastPoleDirection)
		bendDirection = XMLoadFloat3(&bone.lastPoleDirectionWorld);
	else
		// 最初のフレームで脚が完全に伸びていて、履歴データがない場合のみ使う。
		bendDirection = XMVectorSet(0, 0, 1, 0);

	return knee + bendDirection * m_poleDistance;
}

void IKbone::ComputeTwoBoneIK(Model::Node* rootBone, Model::Node* midBone, Model::Node* tipBone, const DirectX::XMFLOAT3& targetPosition, const DirectX::XMFLOAT3& polePosition, DirectX::XMFLOAT4X4 transform)
{
	// ターゲット座標を取得
	DirectX::XMVECTOR TargetWorldPosition = DirectX::XMLoadFloat3(&targetPosition);

	// 各ボーン座標を取得
	DirectX::XMMATRIX RootWorldTransform = DirectX::XMLoadFloat4x4(&rootBone->worldTransform);
	DirectX::XMMATRIX MidWorldTransform = DirectX::XMLoadFloat4x4(&midBone->worldTransform);
	DirectX::XMMATRIX TipWorldTransform = DirectX::XMLoadFloat4x4(&tipBone->worldTransform);

	DirectX::XMVECTOR RootWorldPosition = RootWorldTransform.r[3];
	DirectX::XMVECTOR MidWorldPosition = MidWorldTransform.r[3];
	DirectX::XMVECTOR TipWorldPosition = TipWorldTransform.r[3];

	// 根本→中間、中間→先端、根本→先端ベクトルを算出
	DirectX::XMVECTOR RootMidVec = DirectX::XMVectorSubtract(MidWorldPosition, RootWorldPosition);
	DirectX::XMVECTOR RootTargetVec = DirectX::XMVectorSubtract(TargetWorldPosition, RootWorldPosition);
	DirectX::XMVECTOR MidTipVec = DirectX::XMVectorSubtract(TipWorldPosition, MidWorldPosition);

	// 各ベクトルの長さを算出
	float rootMidLength = DirectX::XMVectorGetX(DirectX::XMVector3Length(RootMidVec));
	float midTipLength = DirectX::XMVectorGetX(DirectX::XMVector3Length(MidTipVec));
	float rootTargetLength = DirectX::XMVectorGetX(DirectX::XMVector3Length(RootTargetVec));

	// ボーン回転関数(２つのベクトルから回転角と回転軸を算出し、ボーンを回転させる）
	auto rotateBone = [&](Model::Node* bone, const DirectX::XMVECTOR& Direction1, const DirectX::XMVECTOR& Direction2)
		{
			// 回転軸算出
			DirectX::XMVECTOR WorldAxis = DirectX::XMVector3Cross(Direction1, Direction2);
			if (DirectX::XMVector3Equal(WorldAxis, DirectX::XMVectorZero())) return;
			WorldAxis = DirectX::XMVector3Normalize(WorldAxis);

			// 回転軸をローカル空間変換
			DirectX::XMMATRIX ParentWorldTransform = DirectX::XMLoadFloat4x4(&bone->parent->worldTransform);
			DirectX::XMMATRIX InverseParentWorldTransform = DirectX::XMMatrixInverse(nullptr, ParentWorldTransform);
			DirectX::XMVECTOR LocalAxis = DirectX::XMVector3TransformNormal(WorldAxis, InverseParentWorldTransform);
			LocalAxis = DirectX::XMVector3Normalize(LocalAxis);

			// 回転角度算出
			DirectX::XMVECTOR Dot = DirectX::XMVector3Dot(Direction1, Direction2);
			float dot = DirectX::XMVectorGetX(Dot);
			float angle = acosf(std::clamp(dot, -1.0f, 1.0f));	// 内積の結果が誤差で-1.0～1.0の間に収まらない場合がある

			// 回転クォータニオン算出
			DirectX::XMVECTOR LocalRotationAxis = DirectX::XMQuaternionRotationAxis(LocalAxis, angle);
			DirectX::XMVECTOR LocalRotation = DirectX::XMLoadFloat4(&bone->rotation);
			LocalRotation = DirectX::XMQuaternionMultiply(LocalRotation, LocalRotationAxis);
			DirectX::XMStoreFloat4(&bone->rotation, LocalRotation);
		};

	// 各ベクトルを単位ベクトル化
	DirectX::XMVECTOR RootTargetDirection = DirectX::XMVector3Normalize(RootTargetVec);
	DirectX::XMVECTOR RootMidDirection = DirectX::XMVector3Normalize(RootMidVec);

	// ルートボーンをターゲットの方へ向くように回転させる
	rotateBone(rootBone, RootMidDirection, RootTargetDirection);

	// ルートボーンからターゲットまでの距離が２つのボーンの長さの合計より短い場合は
	// 先端ボーンがターゲット位置と同じになるように回転調整をする
	if (rootTargetLength < rootMidLength + midTipLength)
	{
		// ヘロンの公式で三角形の面積を求める
		float s = (rootMidLength + midTipLength + rootTargetLength) / 2;
		float square = sqrtf(s * (s - rootMidLength) * (s - midTipLength) * (s - rootTargetLength));

		// ルートボーンを底辺とした時の三角形の高さを求める
		float rootMidHeight = (2 * square) / rootMidLength;

		// 直角三角形の斜辺と高さから角度を求める
		float angle = asinf(rootMidHeight / rootTargetLength);

		if (angle > FLT_EPSILON)
		{
			DirectX::XMVECTOR PoleWorldPosition = DirectX::XMLoadFloat3(&polePosition);

			// ルートボーンからポールターゲットへのベクトル算出
			DirectX::XMVECTOR RootPoleVec = DirectX::XMVectorSubtract(PoleWorldPosition, RootWorldPosition);
			DirectX::XMVECTOR RootPoleDirection = DirectX::XMVector3Normalize(RootPoleVec);
			// ルートボーンを回転させる回転軸を求める
			DirectX::XMMATRIX RootParentWorldTransform = DirectX::XMLoadFloat4x4(&rootBone->parent->worldTransform);
			DirectX::XMMATRIX InverseRootParentWorldTransform = DirectX::XMMatrixInverse(nullptr, RootParentWorldTransform);
			DirectX::XMVECTOR PoleWorldAxis = DirectX::XMVector3Cross(RootMidDirection, RootPoleDirection);
			DirectX::XMVECTOR PoleLocalAxis = DirectX::XMVector3TransformNormal(PoleWorldAxis, InverseRootParentWorldTransform);
			PoleLocalAxis = DirectX::XMVector3Normalize(PoleLocalAxis);
			// ルートボーンを回転させる
			DirectX::XMVECTOR LocalRotationAxis = DirectX::XMQuaternionRotationAxis(PoleLocalAxis, angle);
			DirectX::XMVECTOR LocalRotation = DirectX::XMLoadFloat4(&rootBone->rotation);
			LocalRotation = DirectX::XMQuaternionMultiply(LocalRotation, LocalRotationAxis);
			DirectX::XMStoreFloat4(&rootBone->rotation, LocalRotation);
		}

	}
	// ワールド行列計算
	ComputeWorldTransform(rootBone, transform);

	// 中間ボーンと先端ボーンのワールド座標を取得する
	MidWorldTransform = DirectX::XMLoadFloat4x4(&midBone->worldTransform);
	MidWorldPosition = MidWorldTransform.r[3];
	TipWorldTransform = DirectX::XMLoadFloat4x4(&tipBone->worldTransform);
	TipWorldPosition = TipWorldTransform.r[3];

	// 中間ボーンをターゲットの方へ向くように回転させる
	MidTipVec = DirectX::XMVectorSubtract(TipWorldPosition, MidWorldPosition);
	DirectX::XMVECTOR MidTipDirection = DirectX::XMVector3Normalize(MidTipVec);
	DirectX::XMVECTOR MidTargetVec = DirectX::XMVectorSubtract(TargetWorldPosition, MidWorldPosition);
	DirectX::XMVECTOR MidTargetDirection = DirectX::XMVector3Normalize(MidTargetVec);

	rotateBone(midBone, MidTipDirection, MidTargetDirection);
	ComputeWorldTransform(midBone, transform);
}

void IKbone::SolveFootIK(FootIKBone& left, FootIKBone& right, DirectX::XMFLOAT4X4 transform)
{
	// IK処理
	auto computeFootIK = [this](FootIKBone& bone, DirectX::XMFLOAT4X4 Transform, FootIKAxisSetting axis1)
		{
			if (!bone.hit) return;

			const DirectX::XMVECTOR polePosition =
				ComputeStablePolePosition(bone);

			DirectX:: XMFLOAT3 polePositionFloat3;
			XMStoreFloat3(&polePositionFloat3, polePosition);

			ComputeTwoBoneIK(bone.thighNode, bone.legNode, bone.footNode, bone.ankleTarget,
				polePositionFloat3, Transform);

			// world transform を更新
			DirectX::XMMATRIX LegWorld = XMLoadFloat4x4(&bone.legNode->worldTransform);
			DirectX::XMMATRIX FootWorld = XMLoadFloat4x4(&bone.footNode->worldTransform);
			DirectX::XMMATRIX ToeWorld = XMLoadFloat4x4(&bone.toeNode->worldTransform);

			// 2) 地面の normal
			DirectX::XMVECTOR groundUp = DirectX::XMVector3Normalize(XMLoadFloat3(&bone.hitnormal));

			// 3) axis1 を使って local 軸を反転する（左右の脚を分ける）
			DirectX::XMVECTOR footForward = DirectX::XMVectorScale(
				FootWorld.r[2], axis1.forwardSign);
			DirectX::XMVECTOR footUp = DirectX::XMVectorScale(
				FootWorld.r[0], axis1.upSign);
			DirectX::XMVECTOR footRight = DirectX::XMVectorScale(
				FootWorld.r[1], axis1.rightSign);

			footForward = DirectX::XMVector3Normalize(footForward);
			footUp = DirectX::XMVector3Normalize(footUp);
			footRight = DirectX::XMVector3Normalize(footRight);

			// 4) forward を地面平面に投影
			float dotFU = DirectX::XMVectorGetX(DirectX::XMVector3Dot(footForward, groundUp));
			DirectX::XMVECTOR forwardProj = DirectX::XMVectorSubtract(footForward,
				DirectX::XMVectorScale(groundUp, dotFU));
			forwardProj = DirectX::XMVector3Normalize(forwardProj);

			// 5) 新しい right / up
			DirectX::XMVECTOR right = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(forwardProj, groundUp));
			DirectX::XMVECTOR up = groundUp;

			// 6) 新しい Foot world matrix を構成
			DirectX::XMMATRIX FootTargetWorld = FootWorld;
			FootTargetWorld.r[0] = DirectX::XMVectorScale(up, axis1.upSign);
			FootTargetWorld.r[1] = DirectX::XMVectorScale(right, axis1.rightSign);
			FootTargetWorld.r[2] = DirectX::XMVectorScale(forwardProj, axis1.forwardSign);

			// 7) local に戻す
			DirectX::XMMATRIX InverseLegWorld = DirectX::XMMatrixInverse(nullptr, LegWorld);
			DirectX::XMMATRIX FootLocal = DirectX::XMMatrixMultiply(FootTargetWorld, InverseLegWorld);

			FootLocal.r[0] = DirectX::XMVector3Normalize(FootLocal.r[0]);
			FootLocal.r[1] = DirectX::XMVector3Normalize(FootLocal.r[1]);
			FootLocal.r[2] = DirectX::XMVector3Normalize(FootLocal.r[2]);

			DirectX::XMVECTOR FootLocalRot = XMQuaternionRotationMatrix(FootLocal);
			XMStoreFloat4(&bone.footNode->rotation, FootLocalRot);

			ComputeWorldTransform(bone.footNode, Transform);

		};
	computeFootIK(left, transform, m_axisL);
	computeFootIK(right, transform, m_axisR);
}

void IKbone::DrawFootIKDebugGUI()
{
	ImGui::DragFloat4("axisL",&m_axisL.forwardSign, 0.01,-1.0f, 1.0f);
	ImGui::DragFloat4("axisR",&m_axisR.forwardSign, 0.01f,-1.0f, 1.0f);
	ImGui::DragFloat("poleDistance", &m_poleDistance, 0.01f, -1.0f, 1.0f);
}


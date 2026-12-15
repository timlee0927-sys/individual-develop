#pragma once
#include "System/Model.h"
#include <memory>
#include <imgui.h>
#include <cmath>
struct FootIKBone
{
	Model::Node* thighNode = nullptr;
	Model::Node* legNode = nullptr;
	Model::Node* footNode = nullptr;
	Model::Node* toeNode = nullptr;

	DirectX::XMFLOAT3	rayStart = {};
	DirectX::XMFLOAT3	rayEnd = {};
	DirectX::XMFLOAT3	anklePosition = {};
	DirectX::XMFLOAT3	ankleTarget = {};
	DirectX::XMFLOAT3	hitposition = {};
	DirectX::XMFLOAT3	hitnormal = {};
	bool				hit = false;

	// 各脚の状態を個別に保存する。脚が伸びきったときに前フレームの値を使い、pole の反転を防ぐ。
	DirectX::XMFLOAT3 lastPoleDirectionWorld = { 0, 0, 0 };
	bool hasLastPoleDirection = false;
};

struct LookAtIKBone
{
	Model::Node* node = nullptr;

	DirectX::XMFLOAT3 forward = {};
	DirectX::XMFLOAT3 target = {};

	// 現在の平滑化後の yaw
	float currentYaw = 0.0f;
	float targetYaw = 0.0f;

	// 上下
	float currentPitch = 0.0f;
	float targetPitch = 0.0f;

	// この bone が担当する割合
	float weight = 1.0f;
	bool recovering = false;
};

class IKbone
{
public:
	//TwoBoneIK
	void UpdateTwoBoneIK(FootIKBone& left, FootIKBone& right, bool applyFootIK, DirectX::XMFLOAT3 position, float radius, std::shared_ptr<Model>model, int hipsNodeIndex, DirectX::XMFLOAT3& hipsOffset, DirectX::XMFLOAT4X4 transform);

	//Look-At IK
	void UpdateLookAtIK(float elapsedTime, LookAtIKBone& lookAtIKBone, DirectX::XMFLOAT4X4 transform, DirectX::XMFLOAT3 targetposition, std::shared_ptr<Model> model, bool canTrack, bool vertical);
	void ResetLookAtIK(std::vector<LookAtIKBone>& lookAtChain);
    void SetLookAtIKParam(DirectX::XMFLOAT2 Yaw, DirectX::XMFLOAT2 Pitch = {45.0f, 45.0f}, float trackingSpeed = 1.0f, float recoverSpeed = 0.03f);

	void DrawFootIKDebugGUI();

private:
	static void ComputeWorldTransform(Model::Node* node,const DirectX::XMFLOAT4X4& modelWorld);

	static float ConvertToGameFrame(float seconds) { return seconds * 60.0f; }

	//TwoBoneIK
	void ComputeRaycastLegs(FootIKBone& left, FootIKBone& right);
	void ComputeAnkleTarget(FootIKBone& left, FootIKBone& right);
	DirectX::XMFLOAT3 ComputeHipOffset(FootIKBone& left, FootIKBone& right);
	void ApplyHipOffset(FootIKBone& left, FootIKBone& right, 
		std::shared_ptr<Model>model, int hipsNodeIndex,
		DirectX::XMFLOAT3& hipsOffset, DirectX::XMFLOAT4X4 transform);
	DirectX::XMVECTOR ComputeStablePolePosition(FootIKBone& bone);
    void ComputeTwoBoneIK(Model::Node* rootBone, Model::Node* midBone, Model::Node* tipBone, const DirectX::XMFLOAT3& targetPosition, const DirectX::XMFLOAT3& polePosition, DirectX::XMFLOAT4X4 transform);
	void SolveFootIK(FootIKBone& left, FootIKBone& right, DirectX::XMFLOAT4X4 transform);

	


private:
	struct FootIKAxisSetting
	{
		float forwardSign = 1.0f; // local X
		float upSign = 1.0f;      // local Y
		float rightSign = 1.0f;   // local Z
	};
	FootIKAxisSetting m_axisL = { 1,-1,-1 };
	FootIKAxisSetting m_axisR = { 1,1,1 };
	float m_poleDistance = 0.5f;

	struct LookAtIKSetting
	{
		float maxTrackingAngleL =80.0f;
		float maxTrackingAngleR =60.0f;
        float trackingSpeed = 0.03f;
		float recoverSpeed = 0.03f;
        float maxPitchUp = 45.0f;
        float maxPitchDown = 45.0f;
	}m_lookat;
};
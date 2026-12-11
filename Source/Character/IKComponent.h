#pragma once
#include <DirectXMath.h>
#include <unordered_map>

#include "Bone/IKbone.h"
#include "System/Model.h"

struct LookAtProfileData
{
    std::vector<LookAtIKBone> chain;

    DirectX::XMFLOAT2 yawLimit = { 80.0f, 60.0f };   // Left, Right
    DirectX::XMFLOAT2 pitchLimit = { 30.0f, 30.0f }; // Up, Down
    float trackingSpeed = 0.03f;
    float recoverSpeed = 0.03f;
};

class IKComponent
{
public:
    struct CharacterFootIKBone
    {
        FootIKBone							leftFootIKBone;
        FootIKBone							rightFootIKBone;
        int									hipsNodeIndex = -1;;
        DirectX::XMFLOAT3					hipsOffset{ 0, 0, 0 };

    }footIK;

private:
    IKbone ikSolver;


   std::unordered_map<std::string, LookAtProfileData> m_lookAtProfiles;
    std::string m_currentProfile = "";
    std::string m_defaultProfile = "";
    bool m_track = true;
    bool m_open = true;

public:
    //FootIK
    void SetupFootIK(const std::shared_ptr<Model>& model, const char* leftThigh, const char* leftLeg, const char* leftFoot, const char* leftToe,
        const char* rightThigh, const char* rightLeg, const char* rightFoot, const char* rightToe,
        const char* pelvis);

    void UpdateFootIK(bool applyfootIK, const DirectX::XMFLOAT3& bodyPos, float sphereRadius, const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform)
    {
        ikSolver.UpdateTwoBoneIK(footIK.leftFootIKBone, footIK.rightFootIKBone, applyfootIK, bodyPos, sphereRadius, model, footIK.hipsNodeIndex, footIK.hipsOffset, bodyTransform);
    }


    //LookAtIK
    void RegisterLookAtProfile(const std::shared_ptr<Model>& model, const std::string& profileName,  
        const std::vector<std::pair<const char*, float>>& boneDefs, DirectX::XMFLOAT2 yawLimit = { 80.0f, 60.0f } , DirectX::XMFLOAT2 pitchLimit={ 30.0f, 30.0f }, float trackingSpeed = 0.03f, float recoverSpeed = 0.03f);

    void ResetToDefaultProfile(bool track);

    void SetGlobalLookAtOpen(bool Open) { m_open = Open;}
    void SetLookAtProfile(const std::string& profileName, bool track = true);

    void UpdateLookAtIK(float elapsedTime, const DirectX::XMFLOAT4X4& bodyTransform, const DirectX::XMFLOAT3& targetPos, const std::shared_ptr<Model>& model, bool vertical = true);

    void RecoverLookAt(const std::string& profileName);
    
    void DrawDebugGUI();
};


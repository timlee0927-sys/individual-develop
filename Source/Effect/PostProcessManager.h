#pragma once
#include "PostprocessingRenderer.h"
#include <unordered_map>

class PostProcessManager
{
public:
    void Initialize();
    void Finalize() { m_postProcess.clear(); }
    void SetPostProcess(const std::string& presetName, DirectX::XMFLOAT3 pos);
    void DrawDebugGUI();

private:
    std::unordered_map<std::string, PostProcessImpulse> m_postProcess;
};


#pragma once
#include "System/RenderContext.h"

#include "TrailManager.h"
#include "EffectMeshManager.h"
#include "PostProcessManager.h"


class EffectSystem
{

public:
    using TrailDesc = ::TrailDesc;

    void Initialize()
    {
        m_trailMgr.Initialize();
        m_meshMgr.Initialize();
        m_postProcessMgr.Initialize();
    }

    void Finalize()
    {
        m_trailMgr.Finalize();
        m_meshMgr.Finalize();
        m_postProcessMgr.Finalize();
    }

    void Update(float elapsedTime)
    {
        m_trailMgr.Update(elapsedTime);
        m_meshMgr.Update(elapsedTime);
    }

    void Render(const RenderContext& rc)
    {
        m_trailMgr.Render(rc);
        m_meshMgr.Render(rc);
    }

    void DrawDebugGUI()
    {
        m_trailMgr.DrawDebugGUI();
        m_meshMgr.DrawDebugGUI();
        m_postProcessMgr.DrawDebugGUI();
    }

    TrailManager& Trail() { return m_trailMgr; }
    EffectMeshManager& Mesh() { return m_meshMgr; }
    PostProcessManager& PostProcess() { return m_postProcessMgr; }

private:
    TrailManager m_trailMgr;
    EffectMeshManager m_meshMgr;
    PostProcessManager m_postProcessMgr;

    

public:
    static EffectSystem& Instance()
    {
        static EffectSystem instance;
        return instance;
    }
};
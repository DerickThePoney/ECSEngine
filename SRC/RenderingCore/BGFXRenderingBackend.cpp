#include "stdafx.h"

#include "BGFXRenderingBackend.h"

#include "Common/Logger.h"
#include "DrawCommands.h"
#include "GLFWDisplayWindowHandler.h"

#include <bgfx/bgfx.h>

namespace ECSEngine
{
namespace Rendering
{
BGFXRenderingBackend::BGFXRenderingBackend()
    : FCurrentFrame(0)
{
}

BGFXRenderingBackend::~BGFXRenderingBackend()
{
}

void BGFXRenderingBackend::Init()
{
    AssertRelease(GLFWDisplayWindowHandler::HasInstance());
    GLFWDisplayWindowHandler& window = GLFWDisplayWindowHandler::Instance();

    bgfx::Init bgfxInit;
    bgfxInit.swapChain.nwh = window.GetNativeWindowHandle();
    bgfxInit.swapChain.width = window.GetSize().x;
    bgfxInit.swapChain.height = window.GetSize().y;
    bgfxInit.platformData.type = bgfx::NativeWindowHandleType::Default;
    bgfxInit.type = bgfx::RendererType::Direct3D11; // Automatically choose a renderer.

#ifndef ENABLE_BGFX_PROFILING
    bgfxInit.reset = BGFX_RESET_VSYNC;
#endif
    // #ifdef PERFORM_SECURITY_CHECKS
    //     bgfxInit.debug = true;
    // #endif
    bgfx::init(bgfxInit);

#ifdef ENABLE_BGFX_PROFILING
    bgfx::setDebug(BGFX_DEBUG_PROFILER);
#endif

    bgfx::RendererType::Enum chosenType = bgfx::getRendererType();

    bgfx::setViewClear(RenderPassId::EDITOR_PASS, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x00000000, 1.0f, 0);
    bgfx::setViewRect(RenderPassId::EDITOR_PASS, 0, 0, window.GetSize().x, window.GetSize().y);
    bgfx::setViewRect(RenderPassId::EDITOR_UI_PASS, 0, 0, window.GetSize().x, window.GetSize().y);
    bgfx::setViewClear(RenderPassId::DEBUG_PASS, BGFX_CLEAR_DEPTH, 0x00000000, 1.0f, 0);
    bgfx::setViewRect(RenderPassId::DEBUG_PASS, 0, 0, window.GetSize().x, window.GetSize().y);
}

void BGFXRenderingBackend::Shutdown()
{
    bgfx::shutdown();
}
void BGFXRenderingBackend::RenderFrame()
{
    // Set view 0 default viewport.
    bgfx::touch(0);

    FCurrentFrame = bgfx::frame();

    auto itObserversForThisFrame = FSpecificFrameObserver.find(FCurrentFrame);
    if (itObserversForThisFrame != FSpecificFrameObserver.end())
    {
        foreachitem(observer, itObserversForThisFrame->second)
        {
            observer();
        }
        FSpecificFrameObserver.erase(FCurrentFrame);
    }
}

void BGFXRenderingBackend::Resize(u32 width, u32 height)
{
    constexpr uint32_t kSwapChainFlags = 0 | BGFX_SWAP_CHAIN_FULLSCREEN_MASK | BGFX_SWAP_CHAIN_MSAA_MASK | BGFX_SWAP_CHAIN_SRGB_BACKBUFFER | BGFX_SWAP_CHAIN_HDR10 |
          BGFX_SWAP_CHAIN_HIDPI | BGFX_SWAP_CHAIN_TRANSPARENT_BACKBUFFER;

    bgfx::SwapChain swapChain;
    swapChain.width = width;
    swapChain.height = height;
    swapChain.flags = BGFX_RESET_VSYNC & kSwapChainFlags;

    bgfx::reset(BGFX_RESET_VSYNC & ~kSwapChainFlags, &swapChain);

    bgfx::setViewRect(RenderPassId::EDITOR_PASS, 0, 0, width, height);
    bgfx::setViewRect(RenderPassId::EDITOR_UI_PASS, 0, 0, width, height);
    bgfx::setViewRect(RenderPassId::DEBUG_PASS, 0, 0, width, height);
    bgfx::setViewRect(RenderPassId::GAME_RENDERER_COMBINE_PASS, 0, 0, width, height);
}

bool BGFXRenderingBackend::IsInstancingEnabled()
{
    // Get renderer capabilities info.
    const bgfx::Caps* caps = bgfx::getCaps();
    return caps->limits.maxInstanceData > 0;
}

DrawCommandBuffer* BGFXRenderingBackend::CreateCommandBuffer(RenderPassId::Type parViewId /*= RenderPassId::GEOMETRY_PASS */)
{
    DrawCommandBuffer* buffer = new DrawCommandBuffer(parViewId);

    return buffer;
}

void BGFXRenderingBackend::ReleaseCommandBuffer(DrawCommandBuffer* buffer)
{
    delete buffer;
}

void BGFXRenderingBackend::AddRequestOnSpecificFrame(const u32 parFrameNumber, const SpecificFrameObserver& parObserver)
{
    FSpecificFrameObserver[parFrameNumber].push_back(parObserver);
}

void BGFXRenderingBackend::DrawStats(bool* outOpen)
{
    const bgfx::Stats* stats = bgfx::getStats();
    AssertRelease(stats != nullptr);

    ImGui::Begin("BGFX Stats", outOpen, ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::Text("Timings");
    ImGui::Text("CPU frame: %f", (double)stats->cpuTimeFrame / stats->cpuTimerFreq);
    ImGui::Text("GPU frame: %f", (double)(stats->gpuTimeEnd - stats->gpuTimeBegin) / stats->gpuTimerFreq);

    ImGui::Text("Wait for render: %f", (double)stats->waitRender / stats->cpuTimerFreq);
    ImGui::Text("Wait for submit: %f", (double)stats->waitSubmit / stats->cpuTimerFreq);

    ImGui::Separator();
    ImGui::Text("Draw numbers");
    ImGui::Text("Draw number: %d", stats->numDraw);
    ImGui::Text("Compute number: %d", stats->numCompute);
    ImGui::Text("Blit number: %d", stats->numBlit);
    ImGui::Text("Max GPU Driver latency: %d", stats->maxGpuLatency);

    ImGui::Separator();

    ImGui::Text("Buffers statistics");
    ImGui::Text("Num dynamic index buffers: %d", stats->numDynamicIndexBuffers);
    ImGui::Text("Num dynamic vertex buffers: %d", stats->numDynamicVertexBuffers);
    ImGui::Text("Num frame buffers: %d", stats->numFrameBuffers);
    ImGui::Text("Num index buffers: %d", stats->numIndexBuffers);
    ImGui::Text("Num occlusion queries: %d", stats->numOcclusionQueries);
    ImGui::Text("Num programs: %d", stats->numPrograms);
    ImGui::Text("Num shaders: %d", stats->numShaders);
    ImGui::Text("Num textures: %d", stats->numTextures);
    ImGui::Text("Num uniforms: %d", stats->numUniforms);
    ImGui::Text("Num vertex buffers: %d", stats->numVertexBuffers);
    ImGui::Text("Num vertex layouts: %d", stats->numVertexLayouts);

    ImGui::Separator();
    ImGui::Text("Memory statistics");

    ImGui::Text("GPU memory Max: %d", stats->gpuMemoryMax);
    ImGui::Text("GPU memory used: %d", stats->gpuMemoryUsed);
    ImGui::Text("Texture memory used: %d", stats->textureMemoryUsed);
    ImGui::Text("transient VB used: %d", stats->transientVbUsed);
    ImGui::Text("transient IB used: %d", stats->transientIbUsed);

    ImGui::End();
}

} // namespace Rendering
} // namespace ECSEngine

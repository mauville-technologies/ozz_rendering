//
// Created by paulm on 2026-02-21.
//

#pragma once

#include "rhi_backend.h"
#include "rhi_shader.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include <ozz_rendering/rhi_barrier.h>
#include <ozz_rendering/rhi_buffer.h>
#include <ozz_rendering/rhi_descriptors.h>
#include <ozz_rendering/rhi_handle.h>
#include <ozz_rendering/rhi_pipeline_state.h>
#include <ozz_rendering/rhi_renderpass.h>
#include <ozz_rendering/rhi_texture.h>
#include <ozz_rendering/rhi_types.h>

namespace OZZ::rendering {

    // Native window handles for backends that construct their own surface (WebGPU).
    struct NativeWindowHandles {
        enum class Platform { None, Win32, Wayland, X11 } Platform {Platform::None};
        void*    Display {nullptr};  // HINSTANCE / wl_display* / X11 Display*
        void*    Window  {nullptr};  // HWND / wl_surface* / unused for X11
        uint64_t WindowId {0};       // X11 Window id
        // Emscripten: add a Canvas selector variant when web builds are wired up.
    };

    struct PlatformContext {
        std::string AppName {"ozz_rendering_app"};
        std::tuple<int, int, int, int> AppVersion {1, 0, 0, 0};
        std::string EngineName {"ozz_rendering_engine"};
        std::tuple<int, int, int, int> EngineVersion {1, 0, 0, 0};

        std::vector<std::string> RequiredInstanceExtensions;
        std::function<std::pair<int, int>()> GetWindowFramebufferSizeFunction {};
        // CreateSurfaceFunction takes opaque pointers (instance, surface_out).
        // Vulkan-only: instance is VkInstance, surface_out is VkSurfaceKHR*.
        // The WebGPU backend does not use this; it constructs its surface from
        // GetNativeWindowHandlesFunction instead.
        std::function<bool(void*, void*)> CreateSurfaceFunction {};
        // Required by the WebGPU backend, which builds its own WGPUSurface from these
        // native handles. Vulkan ignores it.
        std::function<NativeWindowHandles()> GetNativeWindowHandlesFunction {};
    };

    struct RHIInitParams {
        RHIBackend Backend {RHIBackend::Auto};
        PlatformContext Context {};
    };

    class RHIFrameContext {
    public:
        // Only thing app-level renderables can do:
        [[nodiscard]] RHICommandBufferHandle GetCommandBuffer() const { return commandBuffer; }

        [[nodiscard]] RHITextureHandle GetBackbufferImage() const { return colorAttachment; }

        [[nodiscard]] RHITextureHandle GetBackbufferDepthImage() const {
            return depthAttachment;
        } // for now, assume combined depth+color

        // Non-copyable - one frame in flight at a time
        RHIFrameContext(const RHIFrameContext&) = delete;
        RHIFrameContext& operator=(const RHIFrameContext&) = delete;
        RHIFrameContext(RHIFrameContext&&) = default;

        [[nodiscard]] bool IsValid() const { return commandBuffer.IsValid() && colorAttachment.IsValid(); }

        static RHIFrameContext Null() {
            return {RHICommandBufferHandle::Null(), RHITextureHandle::Null(), RHITextureHandle::Null(), 0, 0};
        }

    private:
        // Only RHIDevice can construct this
        friend class RHIDevice;

        RHIFrameContext(RHICommandBufferHandle cmd,
                        RHITextureHandle colorImage,
                        RHITextureHandle depthImage,
                        uint32_t imageIndex,
                        uint32_t frameIndex)
            : commandBuffer(cmd)
            , colorAttachment(colorImage)
            , depthAttachment(depthImage)
            , imageIndex(imageIndex)    // hidden from app
            , frameIndex(frameIndex) {} // hidden from app

        RHICommandBufferHandle commandBuffer;
        RHITextureHandle colorAttachment;
        RHITextureHandle depthAttachment;

        uint32_t imageIndex; // raw swapchain index - internal only
        uint32_t frameIndex; // frame-in-flight index - internal only
    };

    // Thread safety: resource creation/update/free (buffers, textures, shaders,
    // descriptor sets and layouts) may be called from any thread, including
    // concurrently with frame recording. Frame-recording methods (BeginFrame
    // through SubmitAndPresentFrame, render passes, state/bind calls, draws)
    // must be called from one thread at a time.
    class RHIDevice {
    public:
        virtual ~RHIDevice() = default;
        RHIDevice() = delete;

        // Frame
        virtual RHIFrameContext BeginFrame() = 0;
        virtual void SubmitAndPresentFrame(RHIFrameContext&& frameContext) = 0;
        virtual std::pair<uint32_t, uint32_t> GetSwapchainExtent() const = 0;
        /** The window's drawable area changed size. Backends that cannot detect this themselves (Vulkan on Wayland never
         *  reports the swapchain out of date) resize their swapchain at the next BeginFrame. */
        virtual void NotifySurfaceResized(uint32_t width, uint32_t height) {}
        virtual uint32_t GetFramesInFlight() const = 0;

        // Command Buffer Recording - Render Pass
        virtual void BeginRenderPass(const RHIFrameContext& frameContext,
                                     const RenderPassDescriptor& renderPassDescriptor) = 0;
        virtual void EndRenderPass(const RHIFrameContext& frameContext) = 0;

        // Command Buffer Recording - Barriers
        virtual void TextureResourceBarrier(const RHIFrameContext& frameContext,
                                            const TextureBarrierDescriptor& textureBarrierDescriptor) = 0;
        virtual void BufferMemoryBarrier(const RHIFrameContext& frameContext,
                                         const BufferBarrierDescriptor& bufferBarrierDescriptor) = 0;

        // Command Buffer Recording - State
        virtual void SetViewport(const RHIFrameContext& frameContext, const Viewport& viewport) = 0;
        virtual void SetScissor(const RHIFrameContext& frameContext, const Scissor& scissor) = 0;
        // Contract: graphics state must be set explicitly after each BeginRenderPass,
        // before any draw. State never carries over from a previous render pass.
        virtual void SetGraphicsState(const RHIFrameContext& frameContext,
                                      const GraphicsStateDescriptor& graphicsStateDescriptor) = 0;

        // Command Buffer Recording - Binding
        virtual void BindShader(const RHIFrameContext& frameContext, const RHIShaderHandle& shaderHandle) = 0;
        virtual void BindBuffer(const RHIFrameContext& frameContext, const RHIBufferHandle& bufferHandle) = 0;
        virtual void SetPushConstants(const RHIFrameContext& frameContext,
                                      RHIPipelineLayoutHandle pipelineLayoutHandle,
                                      ShaderStageFlags stageFlags,
                                      uint32_t offset,
                                      uint32_t size,
                                      const void* data) = 0;
        virtual void BindDescriptorSet(const RHIFrameContext& frameContext,
                                       RHIPipelineLayoutHandle pipelineLayoutHandle,
                                       uint32_t setIndex,
                                       RHIDescriptorSetHandle descriptorSetHandle) = 0;

        // Command Buffer Recording - Draw
        virtual void Draw(const RHIFrameContext& frameContext,
                          uint32_t vertexCount,
                          uint32_t instanceCount,
                          uint32_t firstVertex,
                          uint32_t firstInstance) = 0;
        virtual void DrawIndexed(const RHIFrameContext& frameContext,
                                 uint32_t indexCount,
                                 uint32_t instanceCount,
                                 uint32_t firstIndex,
                                 int32_t vertexOffset,
                                 uint32_t firstInstance) = 0;

        // Descriptor Sets
        virtual RHIDescriptorSetHandle CreateDescriptorSet(RHIDescriptorSetLayoutHandle layoutHandle) = 0;
        virtual void UpdateDescriptorSet(RHIDescriptorSetHandle handle, std::span<const RHIDescriptorWrite> writes) = 0;
        virtual void FreeDescriptorSet(RHIDescriptorSetHandle handle) = 0;

        // Resource Creation
        virtual RHITextureHandle CreateTexture(TextureDescriptor&& descriptor) = 0;
        virtual void UpdateTexture(const RHITextureHandle& handle, const void* data, size_t size) = 0;
        virtual void FreeTexture(RHITextureHandle handle) = 0;

        virtual RHIShaderHandle CreateShader(ShaderFileParams&& fileParams) = 0;
        virtual RHIShaderHandle CreateShader(ShaderSourceParams&& sourceParams) = 0;
        virtual void FreeShader(const RHIShaderHandle& shaderHandle) = 0;
        virtual RHIPipelineLayoutDescriptor GetShaderPipelineLayout(const RHIShaderHandle& shaderHandle) = 0;
        virtual RHIPipelineLayoutHandle GetShaderPipelineLayoutHandle(const RHIShaderHandle& shaderHandle) = 0;
        virtual std::vector<RHIDescriptorSetLayoutHandle>
        GetShaderDescriptorSetLayoutHandles(const RHIShaderHandle& shaderHandle) = 0;
        virtual std::pair<RHIPipelineLayoutHandle, std::set<RHIDescriptorSetLayoutHandle>>
        CreatePipelineLayout(const RHIPipelineLayoutDescriptor& pipelineLayoutDescriptor) = 0;
        virtual RHIDescriptorSetLayoutHandle
        CreateDescriptorSetLayout(const RHIDescriptorSetLayoutDescriptor& descriptorSetLayoutDescriptor) = 0;

        virtual RHIBufferHandle CreateBuffer(BufferDescriptor&& bufferDescriptor) = 0;
        virtual void UpdateBuffer(const RHIBufferHandle&, const void* data, size_t size, size_t offset) = 0;
        virtual void FreeBuffer(const RHIBufferHandle& handle) = 0;

    protected:
        // doing it this way will force the child classes to take in the platform context, which is necessary for
        // initialization, but allows the base class to be agnostic of the platform context details
        explicit RHIDevice(const PlatformContext&) {};

        static RHIFrameContext BuildFrameContext(RHICommandBufferHandle cmd,
                                                 RHITextureHandle colorImage,
                                                 RHITextureHandle depthImage,
                                                 uint32_t imageIndex,
                                                 uint32_t frameIndex) {
            return {cmd, colorImage, depthImage, imageIndex, frameIndex};
        }

        static uint32_t GetFrameNumberFromFrameContext(const RHIFrameContext& context) { return context.frameIndex; }

        static uint32_t GetImageIndexFromFrameContext(const RHIFrameContext& context) { return context.imageIndex; }
    };

    std::unique_ptr<RHIDevice> CreateRHIDevice(const RHIInitParams&);
} // namespace OZZ::rendering
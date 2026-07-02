#pragma once

#include <ozz_rendering/rhi_descriptors.h>
#include <ozz_rendering/rhi_handle.h>
#include <ozz_rendering/rhi_shader.h>

#if !defined(__EMSCRIPTEN__)
#include <slang.h>
#endif
#include <webgpu/webgpu.h>

#include <string>
#include <vector>

namespace OZZ::rendering::webgpu {

#if defined(__EMSCRIPTEN__)
    // No Slang runtime on the web; the global-session pointer is opaque and unused.
    // Shaders are precompiled to WGSL offline (see the client's build step).
    using SlangGlobalSession = void;
#else
    using SlangGlobalSession = slang::IGlobalSession;
#endif

    class RHIShaderWebGPU {
    public:
        RHIShaderWebGPU(WGPUDevice device, SlangGlobalSession* slangSession, ShaderFileParams&& params);
        RHIShaderWebGPU(WGPUDevice device, SlangGlobalSession* slangSession, ShaderSourceParams&& params);

        void Destroy();

        [[nodiscard]] bool IsValid() const { return vertexModule != nullptr; }

        std::string vertexEntryPoint   {"vertexMain"};
        std::string fragmentEntryPoint {"fragmentMain"};

        WGPUShaderModule vertexModule   {nullptr};
        WGPUShaderModule fragmentModule {nullptr};

#if !defined(__EMSCRIPTEN__)
        // Slang 2026.8.1 bug: session->release() triggers heap corruption for shaders
        // with std140 matrix types targeting WGSL. Hold the compile session alive;
        // OS reclaims at program exit.
        slang::ISession* slangCompileSession {nullptr};
#endif

        RHIPipelineLayoutDescriptor pipelineLayoutDescriptor {};

        RHIPipelineLayoutHandle pipelineLayoutHandle {};
        std::vector<RHIDescriptorSetLayoutHandle> descriptorSetLayoutHandles {};

    private:
#if !defined(__EMSCRIPTEN__)
        bool compile(WGPUDevice device, slang::IGlobalSession* slangSession, ShaderSourceParams&& params);
        static RHIPipelineLayoutDescriptor reflectLayout(slang::IComponentType* linked);
#else
        // Web: load the offline-compiled WGSL and derive the bind-group layout by
        // scanning its @group/@binding declarations (no runtime reflection).
        bool loadWGSL(WGPUDevice device, const std::string& wgsl);
        static RHIPipelineLayoutDescriptor parseLayoutFromWGSL(const std::string& wgsl);
#endif

        static WGPUShaderModule createWGSLModule(WGPUDevice device,
                                                  const char* wgsl,
                                                  const char* label);
    };

} // namespace OZZ::rendering::webgpu

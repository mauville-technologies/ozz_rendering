//
// Created by paulm on 2026-02-21.
//

#include "../include/ozz_rendering/utils/resource_pool.h"
#include <ozz_rendering/rhi_device.h>

// The Vulkan backend is desktop-only (no Vulkan loader in wasm). On web the
// WebGPU backend is the sole backend.
#if !defined(__EMSCRIPTEN__)
#include "vulkan/rhi_device_vulkan.h"
#endif

#if defined(OZZ_WEBGPU_ENABLED)
#include "webgpu/rhi_device_webgpu.h"
#endif

OZZ::rendering::RHIBackend OZZ::rendering::ResolveBackend(RHIBackend preferred) {
    if (preferred != RHIBackend::Auto) {
        return preferred;
    }
#if defined(__EMSCRIPTEN__)
    // The browser provides WebGPU only.
    return RHIBackend::WebGPU;
#elif defined(__linux__) || defined(_WIN32)
    return RHIBackend::Vulkan;
#else
    throw std::runtime_error("Only vulkan is currently supported");
#endif
}

std::unique_ptr<OZZ::rendering::RHIDevice> OZZ::rendering::CreateRHIDevice(const RHIInitParams& params) {
    switch (ResolveBackend(params.Backend)) {
        case RHIBackend::Vulkan:
#if !defined(__EMSCRIPTEN__)
            return std::make_unique<vk::RHIDeviceVulkan>(params.Context);
#else
            throw std::runtime_error("Vulkan backend not available on web");
#endif
        case RHIBackend::WebGPU:
#if defined(OZZ_WEBGPU_ENABLED)
            return std::make_unique<webgpu::RHIDeviceWebGPU>(params.Context);
#else
            throw std::runtime_error("WebGPU backend not compiled in (set OZZ_ENABLE_WEBGPU=ON)");
#endif
        case RHIBackend::OpenGL:
        default:
            throw std::runtime_error("Only Vulkan and WebGPU backends are currently supported");
    }
}
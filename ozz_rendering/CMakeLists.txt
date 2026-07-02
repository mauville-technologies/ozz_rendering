cmake_minimum_required(VERSION 3.20)

project(ozz_rendering)

include(FetchContent)

set(CMAKE_CXX_STANDARD 23)

add_subdirectory(third_party)

# The backend factory is always compiled. The Vulkan backend and its GLSL→SPIR-V
# plumbing are desktop-only: wasm has no Vulkan loader, so they are excluded on
# the web build, which ships the WebGPU backend exclusively.
set(SOURCES
        src/rhi_device.cpp
)

if(NOT EMSCRIPTEN)
    list(APPEND SOURCES
            src/glslang/resources.cpp

            src/vulkan/utils/physical_devices.cpp

            src/vulkan/vma.cpp
            src/vulkan/rhi_buffer_vulkan.cpp
            src/vulkan/rhi_device_vulkan.cpp
            src/vulkan/rhi_shader_vulkan.cpp
            src/vulkan/rhi_texture_vulkan.cpp
    )
endif()

if(OZZ_ENABLE_SLANG)
    list(APPEND SOURCES
            src/slang/slang_compile.cpp
    )
endif()

if(OZZ_ENABLE_WEBGPU)
    list(APPEND SOURCES
            src/webgpu/rhi_device_webgpu.cpp
            src/webgpu/rhi_shader_webgpu.cpp
    )
endif()

add_library(${PROJECT_NAME} STATIC ${SOURCES})

target_link_libraries(${PROJECT_NAME}
        PUBLIC
        ozz_rendering_third_party
)

target_include_directories(${PROJECT_NAME}
        PUBLIC
        include/
        PRIVATE
        src/
)

# Conditionally link Tracy when available (e.g. built as part of lights engine)
if (TARGET TracyClient)
    target_link_libraries(${PROJECT_NAME} PUBLIC TracyClient)
    target_compile_definitions(${PROJECT_NAME} PUBLIC OZZ_PROFILING_ENABLED)
endif ()

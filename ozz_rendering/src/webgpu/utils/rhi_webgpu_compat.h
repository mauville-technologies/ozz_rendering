#pragma once
//
// WebGPU header compatibility shim.
//
// The WebGPU backend was written against desktop Dawn's (chromium/6736)
// webgpu.h. Emscripten's emdawnwebgpu port ships a newer webgpu.h in which a
// few structs were renamed and string fields became WGPUStringView. This header
// bridges those differences so the shared backend code compiles on both,
// without a full webgpu-header version migration.
//
#include <webgpu/webgpu.h>

#if defined(__EMSCRIPTEN__)
// Renamed structs (identical layout/fields, new names).
using WGPUImageCopyTexture  = WGPUTexelCopyTextureInfo;
using WGPUTextureDataLayout = WGPUTexelCopyBufferLayout;

// String fields (label, entryPoint, ...) are WGPUStringView in the newer header
// but plain `const char*` in the desktop header. Wrap at assignment sites.
#define OZZ_WGPU_STR(s) (WGPUStringView{ (s), WGPU_STRLEN })
#else
#define OZZ_WGPU_STR(s) (s)
#endif

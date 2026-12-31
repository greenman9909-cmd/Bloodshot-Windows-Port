#pragma once
#include <stdint.h>
#include <webgpu/webgpu.h>
#define BS_STORAGE_LIMIT (128ull << 20)
// Ask a native adapter for its real table size instead of WebGPU's portable
// 128 MiB default. Leaves every other limit at the default.
static inline WGPULimits bs_native_limits(WGPUAdapter adapter) {
  WGPULimits have=WGPU_LIMITS_INIT,want=WGPU_LIMITS_INIT;
  if (wgpuAdapterGetLimits(adapter,&have)!=WGPUStatus_Success) return want;
  const uint64_t cap=2ull<<30;
  uint64_t bind=have.maxStorageBufferBindingSize<cap ? have.maxStorageBufferBindingSize : cap;
  if (have.maxBufferSize<bind) bind=have.maxBufferSize;
  if (bind<=BS_STORAGE_LIMIT) return want;
  want.maxStorageBufferBindingSize=bind&~255ull;
  want.maxBufferSize=(bind&~255ull)<(256ull<<20) ? 256ull<<20 : bind&~255ull;
  return want;
}

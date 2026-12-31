// Headless compute, independent of the UI swapchain and its submission
// deadline. A thread owns its device and pipelines. Callers own all buffers.
#pragma once
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>
#include <stdint.h>
#include <stddef.h>

typedef struct {
  WGPUInstance instance;
  WGPUDevice device;
  WGPUQueue queue;
  bool software;
  bool rays; // the device was made with hardware ray queries
  char adapter[256];
  char error[2048];
} Compute;

typedef struct {
  WGPUBuffer handle;
  size_t size;
} Storage;

typedef struct {
  WGPUBindGroupEntry entries[6];
  unsigned count;
  // Ray scenes at RayBinding.. (rays.h); none leaves the group as before.
  struct RayScene *const *rays;
  unsigned ray_count;
} Extras;
typedef struct {
  Storage storage;
  size_t offset;
} Binding;
#include "native_limits.h"
#pragma GCC visibility push(hidden)
Compute *bs_compute(void);
WGPUComputePipeline bs_pipeline(Compute *gpu,const WGPUShaderModuleDescriptor *md,const char *entry);
WGPUComputePipeline bs_wgsl(Compute *gpu,const char *source,const char *entry);
void bs_release(Storage *buf);
bool bs_reserve(Compute *gpu,Storage *buf,size_t size,WGPUBufferUsage usage);
// Scene tables only: may use the device's own limit, never less than 128 MiB.
size_t bs_table_limit(Compute *gpu);
bool bs_reserve_table(Compute *gpu,Storage *buf,size_t size,WGPUBufferUsage usage);
bool bs_upload(Compute *gpu,Storage *buf,const void *bytes,size_t size);
void bs_push(Compute *gpu);
bool bs_pop(Compute *gpu);
bool bs_dispatch(Compute *gpu,WGPUCommandEncoder enc,WGPUComputePipeline pipe,
                 const Binding *args,unsigned count,unsigned nx,unsigned ny,unsigned nz);
bool bs_dispatch_mask(Compute *gpu,WGPUCommandEncoder enc,WGPUComputePipeline pipe,
                      const Binding *args,unsigned mask,unsigned nx,unsigned ny,unsigned nz);
bool bs_dispatch_inputs(Compute *gpu,WGPUCommandEncoder enc,WGPUComputePipeline pipe,
                        const Binding *args,unsigned mask,const Extras *extra,unsigned nx,unsigned ny,unsigned nz);
bool bs_read(Compute *gpu,WGPUCommandEncoder enc,Storage from,Storage staging,void *result,size_t n);
bool bs_read_rect(Compute *gpu,WGPUCommandEncoder enc,Storage from,Storage staging,void *result,
                  size_t row_bytes,size_t x_off,size_t y_off,size_t copy_bytes,unsigned rows);
#pragma GCC visibility pop

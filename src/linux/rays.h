// Hardware ray structures through wgpu. The entry points are an addition to
// wgpu-native (names start with bsRay); a stock library simply lacks them and
// Blood keeps its own walk, so nothing here is a link-time dependency.
#pragma once
#include "compute.h"
typedef struct RayMesh RayMesh;
typedef struct RayScene RayScene;
typedef struct { const RayMesh *mesh; uint32_t first_index,reserved; } RayMeshBuild;
typedef struct { float transform[12]; const RayMesh *mesh; uint32_t custom,mask; } RayInstance;
typedef struct { const RayScene *scene; const RayInstance *instances; size_t count; } RaySceneBuild;
enum { RaySlots=64, RayBinding=16, RayInputUsage=1<<10 };
typedef struct {
  uint32_t (*supported)(WGPUAdapter);
  RayMesh *(*mesh)(WGPUDevice,uint32_t vertices,uint32_t indices,uint32_t opaque);
  void (*mesh_release)(RayMesh *);
  RayScene *(*scene)(WGPUDevice,uint32_t instances);
  void (*scene_release)(RayScene *);
  uint32_t (*build)(WGPUCommandEncoder,WGPUBuffer vertices,uint64_t stride,WGPUBuffer indices,
                    const RayMeshBuild *,size_t,const RaySceneBuild *,size_t);
  WGPUBindGroup (*bind)(WGPUDevice,const WGPUBindGroupDescriptor *,uint32_t first,RayScene *const *,size_t);
} RayApi;
#pragma GCC visibility push(hidden)
// NULL unless this wgpu has the entry points and BLOODSHOT_TRACE_WALK=rays asks for them.
const RayApi *bs_rays(void);
// Ask for the feature when it was requested and the adapter has it.
void bs_rays_request(WGPUAdapter adapter,WGPUDeviceDescriptor *desc);
bool bs_rays_on(WGPUDevice device);
#pragma GCC visibility pop

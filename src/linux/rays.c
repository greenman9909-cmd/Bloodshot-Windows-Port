#include "rays.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static RayApi api;
static _Atomic int state; // 0 unknown, 1 absent, 2 ready
static void *symbol(const char *name) {
#ifdef _WIN32
  HMODULE m=GetModuleHandleA("wgpu_native.dll");
  return m ? (void *)GetProcAddress(m,name) : NULL;
#else
  return dlsym(RTLD_DEFAULT,name);
#endif
}
static void load(void) {
  // Two threads may both look: they store the same pointers.
  void *f[]={symbol("bsRaySupported"),symbol("bsRayMeshCreate"),symbol("bsRayMeshRelease"),symbol("bsRaySceneCreate"),
             symbol("bsRaySceneRelease"),symbol("bsRayBuild"),symbol("bsRayCreateBindGroup")};
  static_assert(sizeof f==sizeof api);
  bool ready=true;
  for (size_t j=0;j<sizeof f/sizeof *f;j++) ready=ready && f[j];
  if (ready) memcpy(&api,f,sizeof api);
  atomic_store_explicit(&state,ready ? 2 : 1,memory_order_release);
}
const RayApi *bs_rays(void) {
  const char *walk=getenv("BLOODSHOT_TRACE_WALK");
  if (!walk || strcmp(walk,"rays")) return NULL;
  if (!atomic_load_explicit(&state,memory_order_acquire)) load();
  return atomic_load_explicit(&state,memory_order_acquire)==2 ? &api : NULL;
}
void bs_rays_request(WGPUAdapter adapter,WGPUDeviceDescriptor *desc) {
  static const WGPUFeatureName ray_query=(WGPUFeatureName)WGPUNativeFeature_RayQuery;
  const char *walk=getenv("BLOODSHOT_TRACE_WALK");
  if (!walk || strcmp(walk,"rays")) return;
  const RayApi *rays=bs_rays();
  bool ask=rays && rays->supported(adapter);
  if (ask) { desc->requiredFeatures=&ray_query; desc->requiredFeatureCount=1; }
  if (!ask || getenv("BLOODSHOT_GPU_INFO"))
    fprintf(stderr,"compute: %s\n",ask ? "hardware ray queries on" : rays ? "this adapter has no ray queries; using the software walk"
                                      : "this wgpu has no ray entry points; using the software walk");
}
bool bs_rays_on(WGPUDevice device) {
  return bs_rays() && wgpuDeviceHasFeature(device,(WGPUFeatureName)WGPUNativeFeature_RayQuery);
}

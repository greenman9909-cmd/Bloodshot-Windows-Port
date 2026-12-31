#pragma once
#include "../../compute.h"
#include "../../rays.h"
#include "../transport.h"
#include "../maps.h"
#include "../../../gpu/pathtrace_map_abi.h"

enum { PageWidth=8192, MaxPages=8192 };
typedef struct {
  Storage buffer;
  WGPUTexture texture;
  WGPUTextureView view;
  size_t capacity,written;
} Table;
typedef struct {
  WGPUTexture texture;
  WGPUTextureView view;
  WGPUSampler sampler;
  unsigned width,height,depth;
} Volume;
typedef struct TraceBuffers {
  Volume volume;
  Storage batch,objects,result,read,aux;
  Table nodes,indices,vertices,atlas;
  uint64_t bank_version,maps_version;
  // A role index includes the colour/data bit. Zero means absent in the
  // last successful upload. Live mip chains always follow the descriptors.
  uint32_t role_start[2*BS_MAP_MAX_COUNT];
  int sky;
  uint32_t *roots;
  size_t node_count,index_count,pose_word;
  // Hardware ray structures (hardware.c). `flat`: the bank was packed for them.
  bool flat;
  Storage ray_index;
  RayMesh **ray_mesh;
  size_t ray_meshes;
  // Bending meshes own one structure per shutter slot, built from these
  // interpolated copies. NULL for every other mesh.
  RayMesh *(*ray_bent)[RaySlots];
  Storage bent_vertex,bent_index;
  RayScene *ray_scene[RaySlots];
  unsigned ray_slots,ray_room;
  // Settled tile height and samples per submission from the previous frame.
  // Only sizes the next frame's submissions; never reaches a pixel.
  uint32_t warm_width,warm_rows,warm_spp,warm_key;
} TraceBuffers;

// Exact counts include the cached prefix and each posed mesh instance.
// Keep the sizes on the host; no bounds decision depends on the driver.
typedef struct {
  size_t nodes,words,vertices,sky,texels;
  unsigned rows;
  bool paged,rays;
} Layout;

// film.wgsl.inc. Chunks use aligned uniform offsets, not queue writes to
// one address between commands in a single submission.
typedef struct {
  float camera[CameraWords];
  uint32_t width,height,top,lights,origin,rows,first,end,sky,sphere_base,sw,sh,mode;
  float env_p;
  uint32_t backdrop,di_base,di_origin,di_rows,di_fields,cells,iteration,panes;
  uint32_t stellar,draws,orbit,count,coal,clusters;
  V4 domain;
  float map_pitch;
  uint32_t pilots,mists;
  float contact_range,contact_loss;
  float fog_sun_inscatter,fog_anisotropy;
  uint32_t sphere_top;
  V4 fog0,fog1,fog3,fog4;
  uint32_t clip[4];
} Batch;
typedef struct {
  Material m;
  V4 nx,ny,nz;
  uint32_t mesh,mask,span,light;
  V4 ext; // x: specular_aa, other components reserved zero
} DrawPacket;
typedef struct {
  V4 total,normal_z,tint_rough;
  uint32_t id,samples;
  float second,third;
  V4 worst,next;
} Pixel;
static_assert(sizeof(Batch)==560 && offsetof(Batch,sw)==360 && offsetof(Batch,backdrop)==376 && offsetof(Batch,domain)==432 && offsetof(Batch,fog0)==480);
static_assert(sizeof(DrawPacket)==4*DrawWords+80 && sizeof(DrawPacket)==496 && sizeof(Pixel)==96);
#pragma GCC visibility push(hidden)
bool pt_reserve(Compute *g,Table *table,bool paged,size_t bytes);
void pt_write(Compute *g,Table *table,size_t offset,const void *data,size_t bytes);
void pt_rays_clear(TraceBuffers *b);
bool pt_rays_move(const World *w);
bool pt_rays_fit(Compute *g,const World *w,const Layout *p);
size_t pt_ray_indices(const Bank *bank);
const char *pt_rays(Compute *g,TraceBuffers *b,const World *w,size_t first);
size_t pt_clusters(const World *w,Batch *batch);
const char *pt_volume(Compute *g,TraceBuffers *b,const World *w,Batch *packet,Extras *extra);
size_t pt_tile(const Exposure *e,Batch *batch);
const char *pt_layout(const Exposure *e,Layout *plan);
const char *pt_pack(Compute *gpu,TraceBuffers *b,const World *w,const Layout *plan,Batch *batch);
#pragma GCC visibility pop

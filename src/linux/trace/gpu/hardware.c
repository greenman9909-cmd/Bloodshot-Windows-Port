// Blood's meshes and placed objects as hardware ray structures. One mesh
// structure per bank mesh, rebuilt only when that mesh changes. A shutter that
// sees motion gets one scene per time slot; the shader snaps time to the same
// slot centres, so pose() and the hardware always agree on where things are.
#include "packet.h"
#include <stdio.h>
#include <stdlib.h>

// A bend is rebuilt RaySlots times, so only small ones are worth the build.
enum { BentLimit=32768 };
static bool bends(const Mesh *m) { return (m->span.count&MotionBit)!=0; }
static void drop_bent(const RayApi *api,TraceBuffers *b,size_t j) {
  if (!b->ray_bent) return;
  for (unsigned s=0;s<RaySlots;s++) {
    if (b->ray_bent[j][s]) api->mesh_release(b->ray_bent[j][s]);
    b->ray_bent[j][s]=NULL;
  }
}
void pt_rays_clear(TraceBuffers *b) {
  const RayApi *api=bs_rays();
  if (api) {
    for (size_t j=0;j<b->ray_meshes;j++) if (b->ray_mesh[j]) api->mesh_release(b->ray_mesh[j]);
    for (unsigned j=0;j<RaySlots;j++) if (b->ray_scene[j]) api->scene_release(b->ray_scene[j]);
    for (size_t j=0;j<b->ray_meshes;j++) drop_bent(api,b,j);
  }
  bs_release(&b->bent_vertex);
  bs_release(&b->bent_index);
  free(b->ray_bent);
  b->ray_bent=NULL;
  free(b->ray_mesh);
  b->ray_mesh=NULL; b->ray_meshes=0; b->ray_slots=0; b->ray_room=0;
  memset(b->ray_scene,0,sizeof b->ray_scene);
  bs_release(&b->ray_index);
}
size_t pt_ray_indices(const Bank *bank) {
  size_t meshes=bank->ns/4,n=0;
  for (size_t j=0;j<meshes;j++) {
    size_t end=(size_t)bank->meshes[j].span.index+bank->meshes[j].span.length;
    if (end>n) n=end;
  }
  return n;
}
bool pt_rays_move(const World *w) {
  for (unsigned j=0;j<w->count;j++)
    if (w->objects[j].m.close_origin.w>0 || bends(w->bank->meshes+w->objects[j].mesh)) return true;
  return false;
}
bool pt_rays_fit(Compute *g,const World *w,const Layout *p) {
  if (!g->rays || p->paged || !w->count) return false;
  size_t bent=0;
  for (unsigned j=0;j<w->count;j++) {
    const Object *o=w->objects+j;
    const Span *span=&w->bank->meshes[o->mesh].span;
    if (o->canopy || o->mask>255u) return false;
    if (span->count&MotionBit) bent+=span->length/3+(span->count&CountMask);
  }
  if (bent>BentLimit) return false;
  return true;
}
// One structure per slot for each placed bending mesh, at the slot centres the
// shader uses in slotTime(). A film can keep a mesh for every frame in its
// bank: build a mesh when it is first placed and drop it when it leaves.
static const char *bend(Compute *g,TraceBuffers *b,const World *w,WGPUCommandEncoder enc) {
  const Bank *bank=w->bank;
  const RayApi *api=bs_rays();
  size_t nv=0,ni=0,nb=0,meshes=bank->ns/4;
  uint8_t *want=calloc(meshes+1,1);
  if (!want) return "cannot stage bending ray meshes";
  for (unsigned j=0;j<w->count;j++) {
    const size_t k=w->objects[j].mesh;
    const Mesh *m=bank->meshes+k;
    if (!bends(m) || !m->tree.used || m->span.length<3 || want[k]) continue;
    if (b->ray_bent[k][0]) { want[k]=2; continue; }
    want[k]=1;
    nv+=(m->span.count&CountMask)*(size_t)RaySlots; ni+=m->span.length/3*3*(size_t)RaySlots; nb+=RaySlots;
  }
  for (size_t j=0;j<meshes;j++) if (!want[j]) drop_bent(api,b,j);
  if (!nb) { free(want); return NULL; }
  if ((nv*32>b->bent_vertex.size && !bs_reserve_table(g,&b->bent_vertex,(nv*36+255)&~(size_t)255,WGPUBufferUsage_CopyDst|RayInputUsage)) ||
      (ni*4>b->bent_index.size && !bs_reserve_table(g,&b->bent_index,(ni*5+255)&~(size_t)255,WGPUBufferUsage_CopyDst|RayInputUsage)))
    { free(want); return "cannot reserve bending ray meshes"; }
  float *v=calloc(nv,32);
  uint32_t *ix=malloc(ni*4);
  RayMeshBuild *build=calloc(nb,sizeof *build);
  const char *err=NULL;
  size_t av=0,ai=0,ab=0;
  if (!v || !ix || !build) err="cannot stage bending ray meshes";
  for (size_t j=0;!err && j<meshes;j++) {
    const Mesh *m=bank->meshes+j;
    if (want[j]!=1) continue;
    const size_t count=m->span.count&CountMask,n=m->span.length/3*3;
    const float *p=bank->vertices+8ull*m->span.start,*q=p+8*count;
    for (unsigned s=0;s<RaySlots && !err;s++) {
      const float t=((float)s+.5f)/RaySlots;
      for (size_t k=0;k<count;k++) for (int c=0;c<3;c++)
        v[8*(av+k)+c]=p[8*k+c]+(q[8*k+c]-p[8*k+c])*t;
      for (size_t k=0;k<n;k++) ix[ai+k]=(uint32_t)av+bank->indices[m->span.index+k];
      RayMesh *made=api->mesh(g->device,(uint32_t)nv,(uint32_t)n,0);
      if (!made) { err="cannot create a bending ray mesh"; break; }
      b->ray_bent[j][s]=made;
      build[ab++]=(RayMeshBuild){made,(uint32_t)ai,0};
      av+=count; ai+=n;
    }
  }
  if (!err) {
    wgpuQueueWriteBuffer(g->queue,b->bent_vertex.handle,0,v,nv*32);
    wgpuQueueWriteBuffer(g->queue,b->bent_index.handle,0,ix,ni*4);
    RaySceneBuild none={0};
    if (!api->build(enc,b->bent_vertex.handle,32,b->bent_index.handle,build,nb,&none,0)) err="cannot build bending ray meshes";
  }
  free(v); free(ix); free(build); free(want);
  return err;
}
const char *pt_rays(Compute *g,TraceBuffers *b,const World *w,size_t first) {
  const RayApi *api=bs_rays();
  const Bank *bank=w->bank;
  size_t meshes=bank->ns/4;
  if (!api) return "ray structures are not available";
  const char *err=NULL;
  RayMeshBuild *build=NULL;
  RayInstance *inst=NULL;
  WGPUCommandEncoder enc=NULL;
  size_t builds=0;
  if (first<meshes || b->ray_meshes!=meshes) {
    if (b->ray_meshes!=meshes) first=first<b->ray_meshes ? first : b->ray_meshes;
    for (size_t j=first;j<b->ray_meshes;j++) {
      if (b->ray_mesh[j]) api->mesh_release(b->ray_mesh[j]);
      b->ray_mesh[j]=NULL;
      drop_bent(api,b,j);
    }
    RayMesh *(*bent)[RaySlots]=calloc(meshes?meshes:1,sizeof *bent);
    if (!bent) return "cannot allocate ray meshes";
    if (b->ray_bent) memcpy(bent,b->ray_bent,(first<meshes?first:meshes)*sizeof *bent);
    free(b->ray_bent);
    b->ray_bent=bent;
    RayMesh **grown=realloc(b->ray_mesh,(meshes?meshes:1)*sizeof *grown);
    if (!grown) return "cannot allocate ray meshes";
    b->ray_mesh=grown;
    b->ray_meshes=meshes;
    for (size_t j=first;j<meshes;j++) grown[j]=NULL;
    build=calloc(meshes-first+1,sizeof *build);
    if (!build) return "cannot allocate ray meshes";
    for (size_t j=first;j<meshes;j++) {
      const Span *span=&bank->meshes[j].span;
      if (!bank->meshes[j].tree.used || span->length<3 || bends(bank->meshes+j)) continue;
      size_t n=span->length/3*3;
      uint32_t *ix=malloc(n*4);
      if (!ix) { err="cannot stage ray indices"; goto done; }
      for (size_t k=0;k<n;k++) ix[k]=span->start+bank->indices[span->index+k];
      wgpuQueueWriteBuffer(g->queue,b->ray_index.handle,(size_t)span->index*4,ix,n*4);
      free(ix);
      grown[j]=api->mesh(g->device,(uint32_t)(bank->packed_nv/8),(uint32_t)n,0);
      if (!grown[j]) { err="cannot create a ray mesh"; goto done; }
      build[builds++]=(RayMeshBuild){grown[j],span->index,0};
    }
  }
  unsigned slots=pt_rays_move(w) ? RaySlots : 1;
  if (w->count>b->ray_room || slots>b->ray_slots) {
    unsigned room=w->count>b->ray_room ? w->count+w->count/4+16 : b->ray_room;
    for (unsigned j=0;j<RaySlots;j++) {
      if (b->ray_scene[j]) api->scene_release(b->ray_scene[j]);
      b->ray_scene[j]=NULL;
    }
    for (unsigned j=0;j<slots;j++)
      if (!(b->ray_scene[j]=api->scene(g->device,room))) { b->ray_room=0; err="cannot create a ray scene"; goto done; }
    b->ray_room=room; b->ray_slots=slots;
  }
  // Before the instances: they point at the structures this creates.
  enc=wgpuDeviceCreateCommandEncoder(g->device,NULL);
  if (enc && (err=bend(g,b,w,enc))) goto done;
  inst=malloc((size_t)slots*w->count*sizeof *inst);
  if (!inst) { err="cannot place ray objects"; goto done; }
  RaySceneBuild scene[RaySlots];
  size_t n=0;
  for (unsigned s=0;s<slots;s++) {
    float t=((float)s+.5f)/RaySlots;
    RayInstance *start=inst+n;
    for (unsigned j=0;j<w->count;j++) {
      const Object *o=w->objects+j;
      const RayMesh *mesh=bends(bank->meshes+o->mesh) ? b->ray_bent[o->mesh][s] : b->ray_mesh[o->mesh];
      if (!o->mask || !mesh) continue;
      const Material *m=&o->m;
      Pose p={{m->x.xyz,m->y.xyz,m->z.xyz},m->origin.xyz};
      if (m->close_origin.w!=0.f) {
        Pose q={{m->close_x.xyz,m->close_y.xyz,m->close_z.xyz},m->close_origin.xyz};
        p=m->close_origin.w==3.f ? interpolate_srt(p,q,t) : interpolate(p,q,t);
      }
      inst[n++]=(RayInstance){{p.b.x.x,p.b.y.x,p.b.z.x,p.o.x, p.b.x.y,p.b.y.y,p.b.z.y,p.o.y, p.b.x.z,p.b.y.z,p.b.z.z,p.o.z},
                              mesh,j,o->mask};
    }
    scene[s]=(RaySceneBuild){b->ray_scene[s],start,(size_t)(inst+n-start)};
  }
  if (!enc || !api->build(enc,b->vertices.buffer.handle,32,b->ray_index.handle,build,builds,scene,slots))
    err="cannot build ray structures";
  WGPUCommandBuffer cb=enc ? wgpuCommandEncoderFinish(enc,NULL) : NULL;
  if (cb) { wgpuQueueSubmit(g->queue,1,&cb); wgpuCommandBufferRelease(cb); }
  else err="cannot build ray structures";
done:
  if (enc) wgpuCommandEncoderRelease(enc);
  free(build);
  free(inst);
  return err;
}

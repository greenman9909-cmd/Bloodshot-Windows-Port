// Depth-first nodes with escape links: a miss skips the entire subtree.
// A leaf references a count plus either IDs or triples of absolute vertex
// indices and the local triangle ID (the stable equal-t tie breaker).
#include "packet.h"
#include "../fuzz.h"
#include "../reservoir.h"
#include "../probes.h"
#include "../spheres_packet.h"
#include "../../rows.h"

// Reserve data[0..FuzzWords) for the 32x32x3 LTC sheen LUT so fuzz.wgsl.inc
// reads the bound table via indexAt() instead of a 12 KiB WGSL const array.
enum { FuzzWords=sizeof k_fuzz_ltc/sizeof k_fuzz_ltc[0] };
static_assert(FuzzWords==3072 && sizeof k_fuzz_ltc==FuzzWords*4 && FuzzWords%4==0);

typedef struct {
  Node *nodes;
  uint32_t *words;
  size_t base,offset,nn,nw;
  V eye;
} Stream;
static uint32_t gpu_sphere_cloud(const PtSpheres *sp,uint32_t prim) {
  uint32_t lo=0, hi=sp->cloud_count-1;
  while (lo<hi) { uint32_t mid=(lo+hi+1)/2;
    if (sp->clouds[mid].first<=prim) lo=mid; else hi=mid-1; }
  return lo;
}
static void emit(Stream *s,const Tree *tree,unsigned i,const Bank *bank,const Span *span,
                 const PtSpheres *sp) {
  Node n=tree->nodes[i],*dst=s->nodes+s->nn++;
  *dst=n;
  if (n.count) {
    dst->start=s->offset+s->nw;
    s->words[s->nw++]=n.count;
    for (size_t k=n.start;k<n.start+n.count;k++) {
      unsigned id=tree->order[k];
      if (span) {
        const uint32_t *ix=bank->indices+span->index+3*id;
        for (int j=0;j<3;j++)
          s->words[s->nw++]=span->start+ix[j];
      }
      s->words[s->nw++]=id;
      if (sp) s->words[s->nw++]=gpu_sphere_cloud(sp,id);
    }
  } else {
    dst->start=UINT32_MAX;
    // Bias the stackless order towards the primary rays. Camera-
    // independent BLASes stay resident. Change neither the candidate
    // sets nor the equal-distance tie keys in either hierarchy.
    unsigned r=0;
    if (!span) {
      Box a=node_box(tree->nodes[n.start]),b=node_box(tree->nodes[n.start+1]);
      V da=vmax(rgb(0),vmax(a.min-s->eye,s->eye-a.max));
      V db=vmax(rgb(0),vmax(b.min-s->eye,s->eye-b.max));
      r=dot(db,db)<dot(da,da);
    }
    emit(s,tree,n.start+r,bank,span,sp);
    emit(s,tree,n.start+1-r,bank,span,sp);
  }
  dst->count=s->base+s->nn;
}
static void append(Stream *s,const Tree *tree,const Bank *bank,const Span *span,const PtSpheres *sp) {
  if (!tree->used) return;
  size_t first=s->nn;
  emit(s,tree,0,bank,span,sp);
  for (size_t j=first;j<s->nn;j++)
    if (s->nodes[j].count==s->base+s->nn) s->nodes[j].count=UINT32_MAX;
}
// The hardware owns the tree: keep only the triangles, in bank order, so that
// a hit's primitive number is an address: roots[mesh] + 4 * primitive.
static void flat(Stream *s,const Bank *bank,const Span *span) {
  const uint32_t *ix=bank->indices+span->index;
  for (uint32_t k=0;k<span->length/3;k++) {
    for (int j=0;j<3;j++) s->words[s->nw++]=span->start+ix[3*k+j];
    s->words[s->nw++]=k;
  }
}
// Each binary SAH has (nodes + 1) / 2 leaves, each with one length word.
static void size_mesh(Layout *p,const Mesh *m) {
  p->nodes+=m->tree.used;
  p->words+=(m->tree.used+1ull)/2+4ull*(m->span.length/3);
}
static size_t aligned(size_t n) { return (n+3)&~(size_t)3; }
static size_t tile_bytes(const Exposure *e,unsigned rows) {
  Batch t={.origin=lo(6,e->height-rows),.rows=rows};
  return pt_tile(e,&t);
}
// Layout and descriptor order must be a function of this exposure alone,
// not of which mips happened to be decoded by previous seeks or edits.
static const Mips *bound_role(const Maps *m,unsigned j) {
  static const Mips empty={0};
  const Image *image=m->images+j/2;
  return image->active&(1u<<(j%2)) ? &image->role[j%2] : &empty;
}
static bool mat_ext_active(const BsMatExt *ext,bool visible) {
  // pt_mediums_attach clears mask on optically inactive ior==1 null-medium boxes
  // so they can stay on wgpu; guard any still-visible medium_id defensively.
  return ext && (ext->present_bits || ext->matte_group || ext->weather_flags ||
                 (visible && ext->medium_id) ||
                 ext->triplanar_scale!=0.f || ext->dielectric_priority ||
                 ext->weave_warp || ext->weft_finish || ext->weft_anisotropy!=0.f ||
                 ext->sheer || ext->fiber_tt || ext->fiber_tint);
}
const char *pt_layout(const Exposure *e,Layout *p) {
  const World *w=e->world;
  const Bank *bank=w->bank;
  const PtSpheres *sp=w->spheres;
  if (w->mediums) return "Scene3D Medium3D is unsupported on wgpu";
  // Alpha map is tested during analytic triangle traversal using the same level-0 data map and ray/sample hash as CPU.
  if (w->reveal) return "Scene3D PassReveal3D is unsupported on wgpu";
  // Fog's analytic and procedural optical-depth integrals are supported.
  // Extended air still explicitly fails.
  if (w->air0.y>0.f || w->air0.z>0.f || w->air1.x>0.f || w->air1.y>0.f)
    return "Scene3D extended Fog and Air3D fields are unsupported on wgpu";
  // Dome linear filtering reuses the same uploaded radiance/CDF cells.
  if (e->groups) return "Scene3D light-group AOVs are unsupported on wgpu";
  if (e->matte) {
    // Under auto/unset, fall back to CPU so matte is written instead of skipped;
    // explicit BLOODSHOT_TRACE=wgpu still renders other AOVs and skips matte.
    const char *mode=getenv("BLOODSHOT_TRACE");
    if (!mode || strcmp(mode,"wgpu")) return "Scene3D matte AOV is unsupported on wgpu";
  }
  for (unsigned j=0;j<w->count+w->sphere_clouds;j++)
    if (mat_ext_active(w->objects[j].ext,w->objects[j].mask!=0u))
      return "Scene3D MatExt is unsupported on wgpu";
  if (e->width>65535*8) return "Scene3D width exceeds wgpu dispatch limit";
  if ((size_t)(w->count+w->sphere_clouds)*sizeof(DrawPacket)>BS_STORAGE_LIMIT) return "Scene3D draws exceed a 128 MiB wgpu binding";
  *p=(Layout){.words=FuzzWords,.vertices=bank->packed_nv/8};
  // Align the final BLAS as well as the end of the bank. If a pose
  // replaces it, its first leaf never shares a texel with the prefix.
  size_t meshes=bank->ns/4;
  if (meshes) {
    size_t last=meshes-1;
    for (size_t j=0;j<last;j++) size_mesh(p,bank->meshes+j);
    p->words=aligned(p->words);
    size_mesh(p,bank->meshes+last);
  }
  p->words=aligned(p->words);
  for (unsigned j=0;j<w->count;j++) {
    const Mesh *m=w->objects[j].canopy;
    if (!m) continue;
    size_mesh(p,m);
    p->vertices+=2ull*(m->span.count&CountMask);
  }
  p->nodes+=w->tree.used;
  p->words=aligned(p->words+w->count+(w->tree.used+1ull)/2);
  if (sp && sp->tree.used) {
    p->nodes+=sp->tree.used;
    p->words=aligned(p->words+2ull*sp->total+(sp->tree.used+1ull)/2);
    p->vertices+=2ull*sp->total;
  }
  const Maps *m=w->maps;
  p->sky=2*m->used;
  for (unsigned j=0;j<2*m->used;j++) {
    const Mips *img=bound_role(m,j);
    unsigned x=img->width,y=img->height;
    for (unsigned k=0;k<img->levels;k++) {
      p->sky+=(size_t)x*y;
      x=(x+1)/2; y=(y+1)/2;
    }
  }
  p->texels=p->sky+1+(w->dome ? (size_t)w->dome->width*w->dome->height : 0);
  // When any immutable table or geometry stream would exceed a storage
  // binding, address all four as unfiltered, byte-preserving texture pages.
  size_t limit=PageWidth*(size_t)MaxPages;
  if (p->nodes>limit/2 || p->words>limit*4 || p->vertices>limit/2 ||
      p->texels>limit) return "Scene3D table exceeds 8192^2 uint4 pages";
  size_t n=p->nodes*2,i=p->words/4,v=p->vertices*2,t=p->texels;
  if (n+i+v+t>2*limit) return "Scene3D tables exceed a 2 GiB wgpu budget";
  limit=BS_STORAGE_LIMIT/16;
  p->paged=n>limit || i>limit || v>limit || t>limit;
  // A wide strip can spend more space on halos than on the image. Find
  // an admissible number of rows before committing to a device exposure.
  p->rows=262144/e->width;
  if (!p->rows) p->rows=1;
  if (p->rows>e->height) p->rows=e->height;
  while (tile_bytes(e,p->rows)>BS_STORAGE_LIMIT) {
    p->rows/=2;
    if (!p->rows) return "Scene3D fields exceed a 128 MiB wgpu binding";
  }
  return NULL;
}
// For a small final mesh (<= 512 triangles), leave enough room for a sampled
// pose's SAH to split differently on every tap without reallocating. Larger
// final meshes grow via the capacity check in hierarchy().
static size_t with_slack(size_t size,size_t extra,bool paged) {
  size_t limit=paged ? (size_t)PageWidth*MaxPages*16 : BS_STORAGE_LIMIT;
  // A native table can be larger than the portable limit: leave it as it is.
  if (size>limit) return size;
  return size<=limit-extra ? size+extra : limit;
}
static const char *hierarchy(Compute *g,TraceBuffers *b,const World *w,const Layout *p,
                             DrawPacket *draws,Batch *batch) {
  const Bank *bank=w->bank;
  size_t meshes=bank->ns/4;
  size_t nodes=p->nodes*sizeof(Node),words=p->words*4,vertices=p->vertices*32;
  // Three residency states: exact bank, identical prefix (including
  // indices and mesh ranges) with new pose, or full replacement. The
  // prefix stamp is the version at its last change. The device may have
  // missed host versions due to validation failures or CPU exposures.
  size_t ray_bytes=p->rays ? pt_ray_indices(bank)*4 : 0;
  bool replace=!meshes || b->bank_version<bank->prefix || p->paged!=(b->nodes.view!=NULL) ||
               p->rays!=b->flat || ray_bytes>b->ray_index.size ||
               nodes>b->nodes.capacity || words>b->indices.capacity || vertices>b->vertices.capacity;
  size_t first=replace ? 0 : b->bank_version==bank->version ? meshes : meshes-1;
  Stream s={.eye=load3(w->c)};
  if (replace) {
    b->bank_version=0;
    pt_rays_clear(b);
    b->flat=p->rays;
    if (ray_bytes && !bs_reserve_table(g,&b->ray_index,(ray_bytes+ray_bytes/8+255)&~(size_t)255,WGPUBufferUsage_CopyDst|RayInputUsage))
      return "cannot reserve ray indices";
    uint32_t *roots=realloc(b->roots,(meshes?meshes:1)*4);
    if (!roots) return "cannot allocate mesh roots";
    b->roots=roots;
    const Mesh *last=meshes ? bank->meshes+meshes-1 : NULL;
    size_t n=last ? last->span.length/3 : 0;
    if (n && n<=512 && meshes>1) {
      size_t extra=2*n-1-last->tree.used;
      nodes=with_slack(nodes,extra*sizeof(Node),p->paged);
      words=with_slack(words,aligned(extra/2)*4,p->paged);
    }
    if (!pt_reserve(g,&b->nodes,p->paged,nodes) || !pt_reserve(g,&b->indices,p->paged,words) ||
        !pt_reserve(g,&b->vertices,p->paged,vertices)) return "cannot reserve Scene3D geometry";
  } else if (first==meshes) {
    s.base=b->node_count;
    s.offset=b->index_count;
  } else {
    s.base=b->roots[first];
    s.offset=b->pose_word;
  }
  s.nodes=malloc((p->nodes-s.base+1)*sizeof(Node));
  s.words=calloc(p->words-s.offset,4);
  if (!s.nodes || !s.words) {
    free(s.nodes);
    free(s.words);
    return "cannot pack Scene3D hierarchy";
  }
  if (replace) {
    memcpy(s.words,k_fuzz_ltc,sizeof k_fuzz_ltc);
    s.nw=FuzzWords;
  }
  if (first<meshes) {
    size_t cut=replace ? 0 : 8ull*bank->meshes[first].span.start;
    pt_write(g,&b->vertices,cut*4,bank->vertices+cut,(bank->packed_nv-cut)*4);
    for (size_t j=first;j<meshes;j++) {
      const Mesh *mesh=bank->meshes+j;
      if (j+1==meshes) {
        s.nw=aligned(s.nw);
        b->pose_word=s.offset+s.nw;
      }
      if (p->rays) {
        b->roots[j]=mesh->tree.used ? s.offset+s.nw : UINT32_MAX;
        if (mesh->tree.used) flat(&s,bank,&mesh->span);
        continue;
      }
      b->roots[j]=s.base+s.nn;
      if (mesh->tree.used) append(&s,&mesh->tree,bank,&mesh->span,NULL);
    }
    b->node_count=s.base+s.nn;
    s.nw=aligned(s.nw);
    b->index_count=s.offset+s.nw;
  }
  size_t next=bank->packed_nv/8;
  for (unsigned j=0;j<w->count;j++) {
    const Object *o=w->objects+j;
    const Mesh *mesh=o->canopy;
    if (!mesh) { draws[j].mesh=b->roots[o->mesh]; continue; }
    // Instances can share a rest mesh but not a pose: move both endpoints
    // together and use absolute indices just like any other swept BLAS.
    draws[j].mesh=s.base+s.nn;
    Span span=mesh->span;
    size_t count=2ull*(span.count&CountMask);
    span.start=next;
    append(&s,&mesh->tree,bank,&span,NULL);
    pt_write(g,&b->vertices,next*32,mesh->posed,count*32);
    next+=count;
  }
  batch->top=w->tree.used ? (uint32_t)(s.base+s.nn) : UINT32_MAX;
  append(&s,&w->tree,bank,NULL,NULL);
  s.nw=aligned(s.nw);
  batch->sphere_top=UINT32_MAX;
  const PtSpheres *sp=w->spheres;
  if (sp && sp->tree.used) {
    batch->sphere_top=(uint32_t)(s.base+s.nn);
    batch->sphere_base=(uint32_t)next;
    append(&s,&sp->tree,bank,NULL,sp);
    // Two 32-byte vertex cells per analytic primitive. Pack validated
    // world-space sphere, swept ellipsoid/motion, axis/tint and rotation;
    // no tessellation, no changed material IDs or CPU raster fallback.
    const size_t window=4096;
    V4 *data=malloc(window*4*sizeof(V4));
    if (!data) { free(s.nodes);free(s.words);return "cannot stage SphereCloud3D"; }
    for (size_t k=0;k<sp->total;k+=window) {
      size_t count=sp->total-k; if(count>window) count=window;
      for(size_t j=0;j<count;j++) {
        const size_t i=k+j;
        data[4*j]=sp->pos_r[i];
        data[4*j+1]=sp->has_ext ? sp->ext0[i] : (V4){0,0,0,1};
        data[4*j+2]=sp->has_ext ? sp->ext1[i] : (V4){0,1,0,0};
        const uint32_t tint=sp->has_ext ? sp->tint[i] : UINT32_MAX;
        // Only RGB is used; 24 bits are exact as a numeric f32, avoiding NaN payload transport.
        data[4*j+2].w=(float)(tint&0xffffffu);
        data[4*j+3]=sp->has_rot ? sp->rot[i] : (V4){0,0,0,1};
      }
      pt_write(g,&b->vertices,(next+2*k)*32,data,count*4*sizeof(V4));
    }
    free(data);
  }
  pt_write(g,&b->nodes,s.base*sizeof(Node),s.nodes,s.nn*sizeof(Node));
  free(s.nodes);
  pt_write(g,&b->indices,s.offset*4,s.words,aligned(s.nw)*4);
  free(s.words);
  if (p->rays) {
    const char *err=pt_rays(g,b,w,first);
    if (err) { pt_rays_clear(b); b->flat=false; b->bank_version=0; return err; }
  }
  b->bank_version=bank->version;
  return NULL;
}
// Partition large contiguous packing work only. The caller retains the
// staging window and is the sole submitter. bs_rows joins before returning.
enum { AtlasBlock=4096, AtlasParallel=262144 };
typedef struct { const V *src; V4 *dst; size_t count; } AtlasCopy;
static void pack_block(void *ctx,unsigned block) {
  const AtlasCopy *copy=ctx;
  size_t first=(size_t)block*AtlasBlock,last=first+AtlasBlock;
  if (last>copy->count) last=copy->count;
  for (size_t i=first;i<last;i++) {
    V v=copy->src[i];
    copy->dst[i]=(V4){v.x,v.y,v.z,0};
  }
}
static void pack_role(V4 *dst,const V *src,size_t count) {
  AtlasCopy copy={src,dst,count};
  unsigned blocks=(unsigned)((count+AtlasBlock-1)/AtlasBlock);
  if (count>=AtlasParallel) bs_rows(blocks,pack_block,&copy);
  else for (unsigned j=0;j<blocks;j++) pack_block(&copy,j);
}
static const char *atlas(Compute *g,TraceBuffers *b,const World *w,const Layout *plan) {
  const Dome *sky=w->dome;
  const Maps *m=w->maps;
  Table *table=&b->atlas;
  // The host may have prepared intervening CPU-only frames. Reuse depends
  // on the last GPU layout and an immutable byte bank, never a host pointer.
  bool resident=b->maps_version && b->maps_version>=m->bank_version &&
                b->maps_version<=m->version && plan->paged==(table->view!=NULL) &&
                plan->texels*sizeof(V4)<=table->capacity;
  if (resident && b->maps_version==m->version && b->sky==(sky ? sky->source : 0)) return NULL;
  b->maps_version=0;
  if (!pt_reserve(g,table,plan->paged,plan->texels*sizeof(V4))) return "cannot reserve Scene3D atlas";
  // A single longitude-latitude image can already be hundreds of MiB;
  // consume each mip directly, retaining only a bounded transfer window.
  size_t window=1u<<20;
  if (plan->texels<window) window=plan->texels;
  V4 *buf=calloc(window,sizeof(V4));
  if (!buf) return "cannot stage Scene3D textures";
  size_t first=2*m->used;
  for (unsigned j=0;j<2*m->used;j++) {
    const Mips *p=bound_role(m,j);
    unsigned x=p->width,y=p->height;
    // The first texel can be beyond 2^24. Descriptors are raw uint4;
    // converting this offset to float rounds into a neighbouring image.
    uint32_t header[4]={x,y,first,p->levels};
    memcpy(buf+j,header,sizeof header);
    for (unsigned k=0;k<p->levels;k++) {
      first+=(size_t)x*y;
      x=(x+1)/2; y=(y+1)/2;
    }
  }
  size_t start=0,filled=2*m->used;
  for (unsigned j=0;j<=2*m->used;j++) {
    const Mips *p=j<2*m->used ? bound_role(m,j) : NULL;
    unsigned x=p ? p->width : sky ? sky->width : 0;
    unsigned y=p ? p->height : sky ? sky->height : 0;
    unsigned levels=p ? p->levels : sky!=NULL;
    if (p) {
      size_t pos=start+filled;
      bool skip=resident && levels && b->role_start[j]==pos;
      b->role_start[j]=levels ? (uint32_t)pos : 0;
      if (skip) {
        // Flush the prefix before leaving a hole in the transfer stream.
        // A later dirty role may start in the middle of a texture page.
        if (filled) pt_write(g,table,start*sizeof(V4),buf,filled*sizeof(V4));
        start=pos;
        filled=0;
        for (unsigned k=0;k<levels;k++) {
          start+=(size_t)x*y;
          x=(x+1)/2; y=(y+1)/2;
        }
        continue;
      }
    }
    for (unsigned k=0;k<levels;k++) {
      const V *in=p ? p->pixels[k] : sky->pixels;
      size_t i=0;
      while (i<x*y) {
        size_t n=window-filled;
        if (n>x*y-i) n=x*y-i;
        if (p) {
          pack_role(buf+filled,in+i,n);
        } else {
          for (size_t q=0;q<n;q++)
            buf[filled+q]=(V4){in[i+q].x,in[i+q].y,in[i+q].z,sky->cdf[i+q]};
        }
        filled+=n; i+=n;
        if (filled==window) {
          pt_write(g,table,start*sizeof(V4),buf,filled*sizeof(V4));
          start+=filled; filled=0;
        }
      }
      x=(x+1)/2; y=(y+1)/2;
    }
  }
  buf[filled++]=(V4){0,0,0,1};
  pt_write(g,table,start*sizeof(V4),buf,filled*sizeof(V4));
  free(buf);
  b->maps_version=m->version;
  b->sky=sky ? sky->source : 0;
  return NULL;
}
const char *pt_pack(Compute *gpu,TraceBuffers *b,const World *w,const Layout *plan,Batch *batch) {
  b->nodes.written=b->indices.written=b->vertices.written=b->atlas.written=0;
  const char *err=atlas(gpu,b,w,plan);
  if (err) return err;
  memcpy(batch->camera,w->c,sizeof batch->camera);
  batch->map_pitch=w->map_pitch;
  batch->pilots=w->pilots;
  batch->mists=w->mists;
  batch->contact_range=w->contact_range;
  batch->contact_loss=w->contact_loss;
  batch->fog_sun_inscatter=w->fog_sun_inscatter;
  batch->fog_anisotropy=w->fog_anisotropy;
  batch->sphere_top=UINT32_MAX; batch->sphere_base=0;
  batch->fog0=w->fog0;
  batch->fog1=w->fog1;
  batch->fog3=w->fog3;
  batch->fog4=w->fog4;
  batch->lights=w->light_count;
  batch->sky=plan->sky; batch->env_p=w->env_p;
  batch->sw=w->dome ? w->dome->width : 1;
  batch->sh=w->dome ? w->dome->height : 1;
  const size_t total=(size_t)w->count+w->sphere_clouds;
  size_t bytes=total*sizeof(DrawPacket);
  DrawPacket *packet=calloc(total?total:1,sizeof(DrawPacket));
  if (!packet) return "cannot stage Scene3D draw packets";
  err=hierarchy(gpu,b,w,plan,packet,batch);
  if (err) { free(packet); return err; }
  for (unsigned j=0;j<w->count;j++) {
    const Object *o=w->objects+j;
    DrawPacket *p=packet+j;
    p->m=o->m;
    p->nx.xyz=o->dual.x; p->nx.w=o->area;
    p->ny.xyz=o->dual.y; p->ny.w=o->pmf;
    p->nz.xyz=o->dual.z; p->nz.w=o->cdf;
    p->mask=o->mask;
    p->ext.x=o->ext?o->ext->specular_aa:0.f;
    uint32_t count=o->canopy ? o->canopy->span.count : w->bank->meshes[o->mesh].span.count;
    p->span=count;
    p->light=j<w->light_count || j>=w->count-w->mists ? w->lights[j] : 0;
  }
  if (w->spheres) for (uint32_t j=0;j<w->sphere_clouds;j++) {
    const uint32_t id=w->count+j; const Object *o=w->objects+id; DrawPacket *p=packet+id;
    p->m=o->m; p->nx.xyz=o->dual.x; p->ny.xyz=o->dual.y; p->nz.xyz=o->dual.z;
    p->mask=o->mask; p->mesh=UINT32_MAX;
    p->ext.x=o->ext?o->ext->specular_aa:0.f;
    p->span=(w->spheres->has_ext?1u:0u)|(w->spheres->has_rot?2u:0u);
  }
  bool ok=bs_upload(gpu,&b->objects,packet,bytes?bytes:sizeof(DrawPacket));
  free(packet);
  return ok ? NULL : "cannot upload Scene3D draws";
}

// Read-only within the path kernel. Keep the whole (ping-ponged) probe
// lattice across strips, but only the usable rows of reservoir/backdrop.
// Explicit halo means an edge pixel has the same neighbours at any tiling.
size_t pt_tile(const Exposure *e,Batch *t) {
  const World *w=e->world;
  const float *c=w->c;
  unsigned width=e->width,height=e->height;
  t->cells=c[BS_CAM_PROBE_ITERS] ? c[BS_CAM_PROBE_W]*c[BS_CAM_PROBE_H]*c[BS_CAM_PROBE_D] : 0;
  size_t words=t->cells*2ull*sizeof(Probe)/sizeof(V4);
  t->coal=words;
  words+=pt_clusters(w,t);
  t->di_base=words;
  if (c[BS_CAM_DI_CANDIDATES] && (w->light_count || w->dome)) {
    unsigned last=t->origin+t->rows+6;
    if (last>height) last=height;
    t->di_origin=t->origin>6 ? t->origin-6 : 0;
    t->di_rows=last-t->di_origin;
    t->di_fields=pt_fields(e);
    words+=(size_t)t->di_rows*width*t->di_fields*sizeof(Reservoir)/sizeof(V4);
  }
  t->backdrop=UINT32_MAX;
  if (e->backdrop) {
    t->backdrop=words;
    words+=(size_t)t->rows*width;
  }
  return (words ? words : 1)*sizeof(V4);
}

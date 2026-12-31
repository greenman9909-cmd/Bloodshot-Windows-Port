// Private shading-normal, pixel-budget, and TLS plate-scratch helpers for
// integrate.c. Included solely by src/linux/trace/integrate.c.
#pragma once

static inline V valid_reflection(V ng,V v,V n) {
  V r=2*dot(v,n)*n-v;
  float rng=dot(r,ng),vng=hi(0,dot(v,ng)),thresh=lo(.08f,vng);
  if (rng>=thresh) return n;
  V proj=r-ng*rng;
  float plen=sqrtf(dot(proj,proj));
  V rn=plen>1.e-6f ? proj*(sqrtf(hi(0,1-thresh*thresh))/plen)+ng*thresh : ng;
  V h=v+rn;
  return dot(h,h)>1.e-8f ? unit(h) : ng;
}

// A lottery in sample zero cannot decide its own weight. Keep full
// paths for a vitreous first hit at either shoulder of a moving exposure
// (one central pinhole ray when static). Pilots never contribute colour.
static inline unsigned budget(const Exposure *e,unsigned x,unsigned y) {
  if (e->budget) return e->budget[y*e->width+x];
  const World *w=e->world;
  unsigned full=w->c[BS_CAM_SPP],cap=w->c[BS_CAM_OPAQUE_SPP];
  if (!cap || cap>=full) return full;
  if (w->alpha) pt_set_coverage_key(hash32(y*e->width+x+(uint32_t)w->c[BS_CAM_SAMPLE_TICK]*0x9e3779b9u));
  for (unsigned i=0;i<w->pilots;i++) {
    float t=w->pilots==1 ? .5f : .125f+i*.75f;
    Lens l=w->c[BS_CAM_CLOSE_TAN_HALF_FOV] ? pt_lens(w->c,t) : e->lens;
    Ray r={l.eye,unit(axis_ray(l,x+.5f,y+.5f,e->width,e->height))};
    Hit h=pt_hit(w,r,t,Primary,0,FLT_MAX);
    if (found(h) && w->objects[h.id].m.medium.w>1) return full;
  }
  return cap;
}

static inline V4 moment(V x) {
  V c=vmin(vmax(x,rgb(-1.e16f)),rgb(1.e16f));
  return (V4){x.x,x.y,x.z,dot(c,c)/3};
}

typedef struct {
  V4 *output,*glossy,*tmp;
  Guide *guide;
  size_t out_cap,glossy_cap,guide_cap,tmp_cap;
  bool busy;
} PlateScratch;
static pthread_key_t plate_key;
static pthread_once_t plate_once=PTHREAD_ONCE_INIT;
static bool plate_key_ok;
static void plate_drop(void *ptr) {
  PlateScratch *ps=ptr;
  if (!ps) return;
  free(ps->output);
  free(ps->glossy);
  free(ps->guide);
  free(ps->tmp);
  free(ps);
}
static void plate_init(void) { plate_key_ok=pthread_key_create(&plate_key,plate_drop)==0; }
static PlateScratch *plate_acquire(size_t n) {
  if (n>2097152) return NULL; // cap persistent TLS cache at ~2M pixels (1080p)
  pthread_once(&plate_once,plate_init);
  if (!plate_key_ok) return NULL;
  PlateScratch *ps=pthread_getspecific(plate_key);
  if (!ps) {
    ps=calloc(1,sizeof *ps);
    if (!ps || pthread_setspecific(plate_key,ps)!=0) { free(ps); return NULL; }
  }
  if (ps->busy) return NULL;
  ps->busy=true;
  return ps;
}
static void *plate_grow(void *cur,size_t *cap,size_t bytes) {
  if (*cap<bytes) {
    void *p=malloc(bytes);
    if (!p) return NULL;
    free(cur); *cap=bytes;
    return p;
  }
  return cur;
}

static inline void plate_roi_reset(Exposure *e) {
  e->roi_x=0; e->roi_y=0; e->roi_w=e->width; e->roi_h=e->height; e->cropped=false;
}
typedef struct { uint32_t x,y,w,h; } PtRegion;
static _Thread_local PtRegion g_trace_region;
// A live session keeps its last finished plate, so a region lands inside the picture it
// belongs to and bloom, glare and grade read real neighbours instead of black.
static _Thread_local struct { V4 *px; size_t cap; unsigned w,h,pass; bool on,full; } g_keep;
// The learned denoiser looks further than any halo worth tracing, so its inputs are kept
// too: a region is pasted into the noisy frame and the whole frame is cleaned again.
static _Thread_local struct { V4 *output,*glossy; Guide *guide; size_t n; unsigned w,h; } g_raw;
static void raw_drop(void) {
  free(g_raw.output); free(g_raw.glossy); free(g_raw.guide);
  g_raw.output=g_raw.glossy=NULL; g_raw.guide=NULL; g_raw.n=0;
}
void pt_keep_plate(bool on) {
  raw_drop();
  if (!on) { free(g_keep.px); g_keep.px=NULL; g_keep.cap=0; }
  g_keep.on=on; g_keep.full=false; g_keep.pass=0;
}
// Outside the requested rect, `out` takes the kept plate; the rest replaces it. Only the
// first Scene3D after a region call is kept: a second one in the frame is another picture.
static inline void plate_keep(const Exposure *e,float *out) {
  if (!g_keep.on || g_keep.pass++) return;
  size_t n=(size_t)e->width*e->height;
  bool same=g_keep.full && g_keep.w==e->width && g_keep.h==e->height;
  if (e->cropped && !same) return;
  if (n>g_keep.cap) {
    V4 *px=malloc(n*sizeof(V4));
    if (!px) { g_keep.full=false; return; }
    free(g_keep.px); g_keep.px=px; g_keep.cap=n;
  }
  if (!e->cropped) {
    memcpy(g_keep.px,out,n*sizeof(V4));
    g_keep.w=e->width; g_keep.h=e->height; g_keep.full=true;
    return;
  }
  const size_t row=sizeof(V4),x0=g_trace_region.x,y0=g_trace_region.y;
  const size_t x1=g_trace_region.w<e->width-x0 ? x0+g_trace_region.w : e->width;
  const size_t y1=g_trace_region.h<e->height-y0 ? y0+g_trace_region.h : e->height;
  for (size_t y=y0;y<y1;y++)
    memcpy(g_keep.px+y*e->width+x0,out+4*(y*e->width+x0),(x1-x0)*row);
  memcpy(out,g_keep.px,n*row);
}
static inline void raw_keep(Exposure *e) {
  if (!g_keep.on || g_keep.pass || !e->glossy || !e->guide) return;
  size_t n=(size_t)e->width*e->height;
  if (!e->cropped) {
    if (g_raw.n!=n) {
      raw_drop();
      g_raw.output=malloc(n*sizeof(V4)); g_raw.glossy=malloc(n*sizeof(V4)); g_raw.guide=malloc(n*sizeof(Guide));
      if (!g_raw.output || !g_raw.glossy || !g_raw.guide) { raw_drop(); return; }
      g_raw.n=n;
    }
    memcpy(g_raw.output,e->output,n*sizeof(V4));
    memcpy(g_raw.glossy,e->glossy,n*sizeof(V4));
    memcpy(g_raw.guide,e->guide,n*sizeof(Guide));
    g_raw.w=e->width; g_raw.h=e->height;
    return;
  }
  if (g_raw.n!=n || g_raw.w!=e->width) return;
  for (unsigned y=0;y<e->roi_h;y++) {
    size_t p=(size_t)(e->roi_y+y)*e->width+e->roi_x;
    memcpy(g_raw.output+p,e->output+p,e->roi_w*sizeof(V4));
    memcpy(g_raw.glossy+p,e->glossy+p,e->roi_w*sizeof(V4));
    memcpy(g_raw.guide+p,e->guide+p,e->roi_w*sizeof(Guide));
  }
  memcpy(e->output,g_raw.output,n*sizeof(V4));
  memcpy(e->glossy,g_raw.glossy,n*sizeof(V4));
  memcpy(e->guide,g_raw.guide,n*sizeof(Guide));
  plate_roi_reset(e);
}
void pt_set_region(uint32_t x,uint32_t y,uint32_t w,uint32_t h) {
  g_keep.pass=0;
  g_trace_region=(w>0u && h>0u) ? (PtRegion){x,y,w,h} : (PtRegion){0u,0u,0u,0u};
}
// Match MetalRT's resolve_trace_roi: keep camera projection and per-pixel RNG
// keys full-frame, expand by the exact spatial-filter/bilateral-air halo, and
// fall back to full frame for temporal, photon-caustic, or out-of-bounds rects.
static inline void plate_resolve_roi(Exposure *e,const World *world,const float *c) {
  plate_roi_reset(e);
  uint32_t w=e->width,h=e->height;
  if (c[BS_CAM_HISTORY_COUNT] || (c[BS_CAM_PHOTONS]>0.f && world->glass) ||
      !g_trace_region.w || !g_trace_region.h ||
      g_trace_region.x>=w || g_trace_region.y>=h) return;
  uint32_t cx=g_trace_region.x,cy=g_trace_region.y;
  uint32_t cw=g_trace_region.w<w-cx ? g_trace_region.w : w-cx;
  uint32_t ch=g_trace_region.h<h-cy ? g_trace_region.h : h-cy;
  if (!cx && !cy && cw==w && ch==h) return;
  uint32_t halo=0u;
  unsigned passes=(unsigned)c[BS_CAM_DENOISE_PASSES];
  if (passes>0u) {
    unsigned p=passes<6u ? passes : 6u;
    uint32_t ah=2u*((1u<<p)-1u);
    if (c[BS_CAM_IN_COVERAGE_FILTER]>0.f && ah<4u) ah=4u;
    halo=ah;
  }
  if (c[BS_CAM_AIR_SIGMA_S]>0.f && c[BS_CAM_AIR_BILATERAL]>0.f && halo<8u) halo=8u;
  uint32_t x0=cx>halo ? cx-halo : 0u;
  uint32_t y0=cy>halo ? cy-halo : 0u;
  uint64_t x1=(uint64_t)cx+cw+halo,y1=(uint64_t)cy+ch+halo;
  if (x1>w) x1=w;
  if (y1>h) y1=h;
  if (!x0 && !y0 && x1==w && y1==h) return;
  e->roi_x=x0; e->roi_y=y0; e->roi_w=(unsigned)(x1-x0); e->roi_h=(unsigned)(y1-y0);
  e->cropped=true;
}
static inline void plate_clear_roi(Exposure *e) {
  size_t n=(size_t)e->width*e->height;
  memset(e->output,0,n*sizeof(V4));
  if (e->glossy) memset(e->glossy,0,n*sizeof(V4));
  if (e->guide) {
    memset(e->guide,0,n*sizeof(Guide));
    for (size_t j=0;j<n;j++) e->guide[j].id=UINT32_MAX;
  }
  if (e->media) memset(e->media,0,n*sizeof(PtMedia));
  if (e->matte) memset(e->matte,0,n*sizeof(V));
  if (e->groups) memset(e->groups,0,n*sizeof(PtLightGroups));
}

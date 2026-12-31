// Opt-in Open Image Denoise (OIDN 2.x) for Linux and Windows, selected by
// BLOODSHOT_DENOISE=oidn. It replaces the a trous filter for one exposure and
// honours the same environment names as the macOS host. The library is loaded
// at run time from BLOODSHOT_OIDN_LIB, so nothing is linked or bundled.
// A request that can't be met is an error: never fall back to another filter.
#include "transport.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
typedef void *Handle;
// Values from OpenImageDenoise/oidn.h (OIDN 2.x).
enum { DeviceCpu=1,DeviceCuda=3,DeviceHip=4,Float3=3,QualityFast=4,QualityBalanced=5,QualityHigh=6 };
enum { AuxPrefilter,AuxClean,AuxNoisy };
static struct {
  atomic_flag busy;
  bool ready;
  char error[320];
  Handle device,beauty,albedo,normal,buffer[3];
  unsigned width,height;
  int quality,aux;
  const char *kind;
  float *host;
  size_t host_floats;
  Handle (*new_device)(int);
  void (*commit_device)(Handle);
  int (*device_error)(Handle,const char **);
  int (*device_int)(Handle,const char *);
  void (*release_device)(Handle);
  Handle (*new_buffer)(Handle,size_t);
  void (*release_buffer)(Handle);
  void (*write_buffer)(Handle,size_t,size_t,const void *);
  void (*read_buffer)(Handle,size_t,size_t,void *);
  Handle (*new_filter)(Handle,const char *);
  void (*set_image)(Handle,const char *,Handle,int,size_t,size_t,size_t,size_t,size_t);
  void (*set_bool)(Handle,const char *,bool);
  void (*set_int)(Handle,const char *,int);
  void (*commit_filter)(Handle);
  void (*execute)(Handle);
} O={.busy=ATOMIC_FLAG_INIT};
bool pt_oidn_enabled(void) {
  const char *v=getenv("BLOODSHOT_DENOISE");
  return v && !strcmp(v,"oidn");
}
static const char *failed(const char *what) {
  const char *msg=NULL;
  int code=O.device_error ? O.device_error(O.device,&msg) : 0;
  if (!code) return NULL;
  snprintf(O.error,sizeof O.error,"BLOODSHOT_DENOISE=oidn %s failed (code %d): %s",what,code,msg ? msg : "unknown error");
  return O.error;
}
static void *symbol(void *lib,const char *name) {
#ifdef _WIN32
  return (void *)GetProcAddress((HMODULE)lib,name);
#else
  return dlsym(lib,name);
#endif
}
static const char *load(void) {
  const char *path=getenv("BLOODSHOT_OIDN_LIB");
  void *lib=NULL;
#ifdef _WIN32
  if (!path || !path[0])
    return "BLOODSHOT_DENOISE=oidn needs BLOODSHOT_OIDN_LIB set to the full path of OpenImageDenoise.dll";
  wchar_t wide[1024];
  if (MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,1024)>0) {
    for (wchar_t *p=wide;*p;p++) if (*p==L'/') *p=L'\\';
    // Search only the library's own directory and the system, never the cwd.
    lib=(void *)LoadLibraryExW(wide,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  }
#else
  lib=dlopen(path && path[0] ? path : "libOpenImageDenoise.so.2",RTLD_NOW|RTLD_LOCAL);
#endif
  if (!lib) {
    snprintf(O.error,sizeof O.error,"BLOODSHOT_DENOISE=oidn could not load '%s'",path && path[0] ? path : "libOpenImageDenoise.so.2");
    return O.error;
  }
  const struct { void *to; const char *name; } names[]={
    {&O.new_device,"oidnNewDevice"},{&O.commit_device,"oidnCommitDevice"},{&O.device_error,"oidnGetDeviceError"},
    {&O.device_int,"oidnGetDeviceInt"},{&O.release_device,"oidnReleaseDevice"},{&O.new_buffer,"oidnNewBuffer"},
    {&O.release_buffer,"oidnReleaseBuffer"},{&O.write_buffer,"oidnWriteBuffer"},{&O.read_buffer,"oidnReadBuffer"},
    {&O.new_filter,"oidnNewFilter"},{&O.set_image,"oidnSetFilterImage"},{&O.set_bool,"oidnSetFilterBool"},
    {&O.set_int,"oidnSetFilterInt"},{&O.commit_filter,"oidnCommitFilter"},{&O.execute,"oidnExecuteFilter"},
  };
  for (size_t j=0;j<sizeof names/sizeof *names;j++) {
    void *p=symbol(lib,names[j].name);
    if (!p) {
      O.device_error=NULL;
      snprintf(O.error,sizeof O.error,"BLOODSHOT_DENOISE=oidn: library has no %s (OIDN 2.x required)",names[j].name);
      return O.error;
    }
    memcpy(names[j].to,&p,sizeof p);
  }
  return NULL;
}
static const char *start(void) {
  if (O.ready) return NULL;
  const char *error=O.new_filter ? NULL : load();
  if (error) return error;
  const char *q=getenv("BLOODSHOT_DENOISE_QUALITY"),*a=getenv("BLOODSHOT_DENOISE_AUX");
  O.quality=q && !strcmp(q,"fast") ? QualityFast : q && !strcmp(q,"balanced") ? QualityBalanced : QualityHigh;
  // Lens and shutter samples leave the guides themselves noisy, so auto cleans them first.
  O.aux=a && !strcmp(a,"clean") ? AuxClean : a && !strcmp(a,"noisy") ? AuxNoisy : AuxPrefilter;
  static const struct { int type; const char *name; } kinds[]={{DeviceCuda,"CUDA"},{DeviceHip,"HIP"},{DeviceCpu,"CPU"}};
  for (unsigned j=0;j<3 && !O.device;j++) {
    Handle d=O.new_device(kinds[j].type);
    if (d) {
      O.commit_device(d);
      if (O.device_error(d,NULL)) { O.release_device(d); d=NULL; }
    } else O.device_error(NULL,NULL);
    O.device=d; O.kind=kinds[j].name;
  }
  if (!O.device) return "BLOODSHOT_DENOISE=oidn found no usable device";
  O.beauty=O.new_filter(O.device,"RT");
  O.albedo=O.new_filter(O.device,"RT");
  O.normal=O.new_filter(O.device,"RT");
  if ((error=failed("filter creation"))) return error;
  O.set_bool(O.beauty,"hdr",true);
  O.set_bool(O.beauty,"cleanAux",O.aux!=AuxNoisy);
  O.set_int(O.beauty,"quality",O.quality);
  int aux=O.quality>QualityFast ? O.quality-1 : QualityFast;
  O.set_int(O.albedo,"quality",aux);
  O.set_int(O.normal,"quality",aux);
  if ((error=failed("filter options"))) return error;
  if (getenv("BLOODSHOT_GPU_INFO")) {
    int v=O.device_int(O.device,"version");
    fprintf(stderr,"trace: oidn %d.%d.%d on %s\n",v/10000,v/100%100,v%100,O.kind);
  }
  O.ready=true;
  return NULL;
}
static const char *resize(unsigned w,unsigned h) {
  if (O.width==w && O.height==h) return NULL;
  O.width=O.height=0;
  size_t floats=(size_t)w*h*3,bytes=floats*sizeof(float);
  if (floats*3>O.host_floats) {
    float *p=realloc(O.host,floats*3*sizeof(float));
    if (!p) return "BLOODSHOT_DENOISE=oidn host buffer allocation failed";
    O.host=p; O.host_floats=floats*3;
  }
  for (int j=0;j<3;j++) {
    if (O.buffer[j]) O.release_buffer(O.buffer[j]);
    O.buffer[j]=O.new_buffer(O.device,bytes);
  }
  const char *error=failed("buffer allocation");
  if (error) return error;
  static const char *const name[3]={"color","albedo","normal"};
  for (int j=0;j<3;j++) O.set_image(O.beauty,name[j],O.buffer[j],Float3,w,h,0,0,0);
  O.set_image(O.beauty,"output",O.buffer[0],Float3,w,h,0,0,0);
  O.commit_filter(O.beauty);
  if (O.aux==AuxPrefilter) {
    Handle f[2]={O.albedo,O.normal};
    for (int j=0;j<2;j++) {
      O.set_image(f[j],name[j+1],O.buffer[j+1],Float3,w,h,0,0,0);
      O.set_image(f[j],"output",O.buffer[j+1],Float3,w,h,0,0,0);
      O.commit_filter(f[j]);
    }
  }
  if ((error=failed("filter setup"))) return error;
  O.width=w; O.height=h;
  return NULL;
}
typedef struct { const Exposure *e; float *plane[3]; } Copy;
static void pack_row(void *ptr,unsigned row) {
  Copy *k=ptr;
  const Exposure *e=k->e;
  for (unsigned x=0;x<e->roi_w;x++) {
    size_t p=(size_t)(e->roi_y+row)*e->width+e->roi_x+x,q=((size_t)row*e->roi_w+x)*3;
    V4 c=e->output[p];
    if (e->has_glossy) c+=e->glossy[p];
    const Guide *g=e->guide+p;
    for (int j=0;j<3;j++) {
      k->plane[0][q+j]=c[j];
      k->plane[1][q+j]=isfinite(g->tint[j]) ? bound(g->tint[j],0,1) : 0;
      k->plane[2][q+j]=isfinite(g->normal[j]) ? bound(g->normal[j],-1,1) : 0;
    }
  }
}
static void unpack_row(void *ptr,unsigned row) {
  Copy *k=ptr;
  const Exposure *e=k->e;
  for (unsigned x=0;x<e->roi_w;x++) {
    size_t p=(size_t)(e->roi_y+row)*e->width+e->roi_x+x,q=((size_t)row*e->roi_w+x)*3;
    const float *c=k->plane[0]+q;
    e->output[p]=(V4){c[0],c[1],c[2],e->output[p].w};
  }
}
const char *pt_oidn(const Exposure *e) {
  while (atomic_flag_test_and_set_explicit(&O.busy,memory_order_acquire)) {
#ifdef _WIN32
    Sleep(1);
#endif
  }
  const char *error=start();
  if (!error) error=resize(e->roi_w,e->roi_h);
  if (!error) {
    size_t floats=(size_t)e->roi_w*e->roi_h*3,bytes=floats*sizeof(float);
    Copy k={e,{O.host,O.host+floats,O.host+2*floats}};
    bs_rows(e->roi_h,pack_row,&k);
    for (int j=0;j<3;j++) O.write_buffer(O.buffer[j],0,bytes,k.plane[j]);
    if (O.aux==AuxPrefilter) { O.execute(O.albedo); O.execute(O.normal); }
    O.execute(O.beauty);
    error=failed("filter");
    if (!error) {
      O.read_buffer(O.buffer[0],0,bytes,k.plane[0]);
      error=failed("readback");
    }
    if (!error) bs_rows(e->roi_h,unpack_row,&k);
  }
  atomic_flag_clear_explicit(&O.busy,memory_order_release);
  return error;
}

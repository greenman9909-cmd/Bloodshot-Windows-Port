# Fast rendering

Measured on one laptop: NVIDIA RTX 5070 Laptop GPU, 8 GB, 32 threads, Windows 11, 1920x1080. Your card and scene will give other numbers.

## What made it fast

| Step | Before | After | Measured on |
|---|---:|---:|---|
| Ray cores for moving but rigid scenes | 16.2 s | 3.3 s | `race`, frames 851 to 853, 24 rays, same picture within noise |
| Ray cores for bending meshes (cloth, robes) | 10.4 s | 1.2 s | `duel` |
| The same | 5.4 s | 0.9 s | `night` |
| Fewer rays plus denoiser | 95.9 s at 1,024 rays | 4.1 s at 24 rays | one car frame, older walk. Not the same picture: 77.5 % of pixels within 5 of 255 steps |

The whole `race` film, 1,480 pictures, took 69 minutes of rendering with 20 to 24 rays, repeats and program starts included.

## Switch it on

```bash
export BLOODSHOT_TRACE=wgpu BLOODSHOT_WGPU_BACKEND=vulkan   # the graphics card, never a silent fallback
export BLOODSHOT_TRACE_WALK=rays                             # hardware ray cores
export BLOODSHOT_DENOISE=oidn                                # clean-up
export BLOODSHOT_OIDN_LIB=C:/path/to/OpenImageDenoise.dll
export BLOODSHOT_SPP=24                                      # rays per pixel
export BLOODSHOT_GPU_INFO=1                                  # prints what really ran
```

Ray cores need the patched `wgpu_native.dll` **next to the film's exe**. `docs/fast-path.md` in this repository shows how to build it and where the denoiser comes from. Read the log: `hardware ray queries on` must appear. If it says `using the software walk`, the wrong DLL is loaded.

## How it works, in short

- Every mesh becomes a hardware structure once. Placed objects are cheap copies.
- Motion blur needs the scene at many moments. The shutter is split into 64 slots. 16 slots gave dotted rain.
- A bending mesh gets one structure per slot, and only while it is on screen.
- The older software walk stays as a fallback and as a check: leave `BLOODSHOT_TRACE_WALK` unset. Compare one frame both ways after any engine change.

## Order of savings

1. Find mistakes in small pictures: 640x360, 8 rays. Most frames should never reach full size.
2. Fewer rays plus the denoiser. 20 to 30 is enough for hard surfaces at speed. Fine texture on dark wet ground smears first; give those shots 48 or more.
3. Many frames per program start. Loading the car scene took about 13 s, a first run with new shaders much longer. Blocks of 100 to 250 pictures.
4. Render only what changed.
5. One job at a time on the card. Two together were slower (1.9 s against 1.77 s a picture).
6. Leave memory free. When main memory ran full, everything crawled. Fewer workers finished sooner.

## The queue

`jobs.txt`:

```
race 0 480 150
duel 0 300 150
```

`bash scripts/queue.sh jobs.txt out` renders `race.exe` frames 0 to 479 in blocks of 150, then the duel. It skips finished pictures, so you can stop it and go on later. After six failed blocks it stops.

`f48` is frame 48 at the film's own rate. For slow motion add `--fps 120` and count frames at 120.

## Measure like this

Same scene, same size, same rays, same machine, nothing else running. Leave out the first picture (it builds shaders). At least three pictures. Say what the number leaves out. A time without the picture next to it is worth nothing: put both on one page.

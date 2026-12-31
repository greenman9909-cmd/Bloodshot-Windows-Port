# The fast path: ray cores and denoiser on Windows

The engine works without this page. With it, films render several times faster on an NVIDIA RTX card. Both parts are optional and separate.

First build the engine once with [the Windows guide](windows.md). All commands here are for Git Bash, in the repository folder.

## 1. Ray cores

wgpu can use hardware ray tracing, but its C library has no functions for it. We add a small set (`bsRay...`) to wgpu-native v29.0.1.1 and build that library ourselves. The patch is [wgpu-rays.patch](../overlay/tools/wgpu-rays.patch), the new code is [wgpu-rays.rs](../overlay/tools/wgpu-rays.rs).

You need [Rust](https://rustup.rs) for `x86_64-pc-windows-msvc` and LLVM (already needed for the engine).

```bash
bash tools/build-ray-library.sh
```

The script downloads the pinned source from GitHub and its packages from crates.io, applies the patch and writes `.work/fast/wgpu_native.dll`. Put that file next to the film:

```bash
mkdir -p film
cp .work/engine/target/race.exe .work/fast/wgpu_native.dll film/
```

Windows loads the DLL that lies next to the exe first. A film without it still runs, on the software walk.

## 2. Denoiser

[Intel Open Image Denoise](https://github.com/RenderKit/oidn/releases/tag/v2.5.1) 2.5.1, file `oidn-2.5.1.x64.windows.zip`. Unpack it anywhere, keep its files together, and point the engine at the DLL. It is loaded at run time and not part of this repository.

## 3. Render

```bash
source .work/engine/target/win/env.sh
export BLOODSHOT_TRACE=wgpu BLOODSHOT_WGPU_BACKEND=vulkan BLOODSHOT_GPU_INFO=1
export BLOODSHOT_TRACE_WALK=rays
export BLOODSHOT_DENOISE=oidn BLOODSHOT_OIDN_LIB=C:/tools/oidn-2.5.1.x64.windows/bin/OpenImageDenoise.dll
export BLOODSHOT_SPP=24
cd film && ./race.exe --stills out --at f851,f852,f853 --size 1920x1080 --scale 1
```

Read the log. It must say `hardware ray queries on`. The first picture of a new film is slow because the driver builds its shaders. Later pictures show the real speed.

## 4. Black hole film and other custom shaders

Films with their own shader (`horizon`) also need `glslc.exe` on the PATH. It comes with the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home).

## If something is wrong

| You see | Do this |
|---|---|
| `this adapter has no ray queries` | The card or driver cannot do it. Leave `BLOODSHOT_TRACE_WALK` unset |
| `using the software walk` | The standard DLL was loaded. Put the built one next to the exe |
| `could not load ... OpenImageDenoise.dll` | Give the full path with forward slashes, and keep the other OIDN DLLs beside it |
| Smeared texture on dark or wet ground | More rays: `BLOODSHOT_SPP=48` or higher for that shot |
| Not enough card memory | Smaller blocks of pictures, close other programs, smaller size |
| Doubt about a picture | Render the same frame with `BLOODSHOT_TRACE_WALK` unset and compare |

Tested on one machine: RTX 5070 Laptop GPU with 8 GB, driver 621.24, Windows 11. Other cards are not tested. Reports are welcome.

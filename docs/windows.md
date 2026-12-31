# Windows x64 quick start

**Prerequisites:** Git for Windows (includes Git Bash), Python 3.9+, LLVM 19+ with clang, lld-link, llvm-ar, llvm-dlltool and compiler-rt, Visual Studio C++ Build Tools for x64 and a Windows 10/11 SDK. A compatible native GPU driver is needed for the wgpu test. The benchmark machine used LLVM 23, MSVC 14.44 and the Windows 11 SDK 10.0.26100. See [the exact upstream setup guide](https://github.com/anomalyco/bloodshot/blob/dec5773b290b42b55f097c703e7cc4fdd0b55b7e/docs/setup.md#windows-x64-headless).

In PowerShell:

~~~powershell
git clone https://github.com/greenman9909-cmd/Bloodshot-Windows-Port.git
cd Bloodshot-Windows-Port
git submodule update --init --depth 1 upstream
python tools/materialize.py --check
python tools/materialize.py
cd .work/engine
.\scripts\windows-setup.ps1 -FfmpegLicense lgpl
.\scripts\bloodshot.cmd build b3d_spheres
~~~

Materialization uses only the local pinned checkout; it refuses to overwrite an existing destination. Use a fresh `--dest` if repeating it. Setup downloads pinned build dependencies (Blood 0.0.23, wgpu-native v29.0.1.1, FFmpeg and zlib) into the working checkout. Review the upstream script before running it; its default local FFmpeg option is GPL, while the example selects LGPL. No SDK, codec or driver is included in this repository.

**Render a CPU reference, then an explicitly requested GPU frame**, from the materialized engine directory:

~~~powershell
$env:PATH = "$PWD\target\win\bin;$env:PATH"
$env:BLOODSHOT_GPU_INFO = "1"
$env:BLOODSHOT_SPP = "32"
$env:BLOODSHOT_TRACE = "cpu"
.\target\b3d_spheres.exe --still target/spheres-cpu.png --at f0 --size 256x144 --scale 1 --no-audio
$env:BLOODSHOT_TRACE = "wgpu"
.\target\b3d_spheres.exe --still target/spheres-wgpu.png --at f0 --size 256x144 --scale 1 --no-audio
~~~

Check the diagnostic lines for the **actual adapter** and an explicit `trace: wgpu`. A Vulkan device name alone is not evidence that path tracing used it; compositing can use a GPU even during CPU tracing. A failure is not a GPU result. Cold shader startup can dominate a short run.

For a second fixture, build `b3d_fog`, use the corresponding executable, set `BLOODSHOT_SPP=8`, use 128×72 and request `f48`. [The checked-in comparisons](images/) were built with these deterministic synthetic scenes. For timing, use the [benchmark protocol](benchmarks.md); never overwrite your reference frames.

**Next:** [the fast path](fast-path.md) adds the RTX ray cores and the denoiser. The five example films build the same way: `./scripts/bloodshot build race` in Git Bash.

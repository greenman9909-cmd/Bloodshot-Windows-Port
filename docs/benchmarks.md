# Benchmark notebook

One Windows x64 laptop, NVIDIA GeForce RTX 5070 Laptop GPU on Vulkan (driver 621.24). These are engineering measurements, not cross-machine guarantees. The stills used the immutable CPU tracer as reference. No matched Blender, macOS or Linux run is reported.

## Same-frame results (1600 × 900, 48 samples per pixel)

| Input | CPU wall | Warm wgpu wall | Speed ratio | Mean absolute channel error (0–255) | PSNR |
|---|---:|---:|---:|---:|---:|
| Hand, frame 70 | 8.318 s | 2.540 s | 3.28× | 0.1465 | 50.23 dB |
| Eye, frame 110 | 24.770 s | 14.866 s | 1.67× | 0.4359 | 42.04 dB |
| Stars, frame 40 | 12.784 s | 1.814 s | 7.05× | 0.1115 | 44.20 dB |

The geometry, frame, sample count and resolution match **within each pair**. A warm GPU figure excludes the worst first-use stall; handheld-device thermals and workload also matter. These are retained observations from the Windows development builds, not claims that each individual optimization caused the full gain. The external test inputs aren't part of this source distribution. Exact reproduction of the numbers requires those inputs separately; anyone can test the published analytic fixtures instead.

**Counterexample:** an Earth diagnostic at 640 × 360 and 32 spp took 2.991 s on CPU and 10.124 s on a cold GPU. MAE was 14.157/255, with visibly different noise. Not accepted as visual parity. The eye still has material and lighting differences relative to archival graded footage even where its CPU/GPU pair agrees.

## What about motion?

- Stars: 24 distinct frames, 1600 × 900, 24 spp, 24 fps. Cold render/harness **37.673 s** plus finishing **12.361 s** = **50.034 s**. Warm replay: **17.070 + 9.182 = 26.252 s**, with identical output hashes in that run. Native first-frame shader setup was 17.197 s on the cold path. Around 0.30 s/frame after batch startup is an inner-loop reading, **not** export time or playback FPS.
- Eye blink: 18 frames at 640 × 360, 24 spp. About **109 s** end to end including about 38 s of shader startup. A working short motion test, not yet a statement about long sequences or final art direction.

## Texture-atlas reuse

GPU vs GPU, same eye take (frames 4–7), 640 × 360, 24 spp. Both binaries reported the dedicated NVIDIA path. Baseline and candidate produced the same 4 raw PNGs in repeated runs.

| Measure | Before | With resident atlas |
|---|---:|---:|
| Texture-atlas bytes written over four frames | 641,658,752 | 160,416,704 |
| Atlas writes per later frame | 160,414,688 B | 672 B |
| Warm four-frame wall time | 9.404 s | 9.257 and 9.142 s |

**Interpretation:** traffic dropped 75%. Two warm candidate runs average 9.200 s (around 2.2% below the warm baseline); the timing sample is small. This is not a 75% render-speed claim. Sampling variance, cold shader start, PNG writes and synchronization remain separate costs.

## Finishing: a different experiment

In a **separate pipeline wrapper**, grade + encode + metadata took 12.343 → 6.495 s for 24 actual frames. Complete guarded finish took 16.093 → 10.649 s, with identical decoded video pixels. The wrapper and its scene kit are **not included**; these are not renderer timings or a feature of this checkout. Only the validated engine changes in `source-lock.json` are shipped here.

## Opt-in shared topology (shipped)

The original `src/examples/studies/b3d_shared_topology_fixture.blood` uses one ordinary panel, a bent independent mesh and a shutter mesh. Toggle `B3D_SHARED_TOPOLOGY=1` on the same candidate executable to select exact shared immutable index storage. At two frames (0 and 12), 320 x 180, 16 spp, all eight raw PNGs (CPU and RTX, independent and shared modes) were byte-identical. Stored local indices: 18 vs 6 words. This is not a total VRAM or renderer-speed measurement. The combined source revision passed 16/16 selected native tests, plus separate CPU/RTX rigid-motion parity.

## Opt-in stationary rigid contact (shipped)

Original `src/host/tests/contact_pivot_visual_tests.blood` compares the same off-origin triangle, endpoint poses, and flat PBR material, 96x96 at 128 spp. The ordinary rigid interpolation drift-band brightness was 0.44596714; the rebased contact mode was 0, with contact-band brightness 0.34858358 on RTX. This is a pixel intensity measurement, not metres. CPU and RTX 5070 Vulkan produced byte-identical displayed grayscale data for each mode (baseline `f4f72adfe3c820ba4502a3d5b355d47d4b722f8d7c1c424c1cf6b04a31b0924e`, anchored `fecddb47ecfa31e19883c166f6d001695e562826807d3b614631bd09c7fc5c19`). Combined engine 21/21 selected native tests passed. Test invocation includes compilation, so no speedup is claimed. This API supports only one stationary surface vertex, immutable rigid mesh, flat PBR and bounded exposure. One CRLF in the test worktree normalizes to LF in the exact tested Git tree.

## Curved thin optical surface regression (shipped test only)

Original [native test](../src/host/tests/curved_thin_cornea_v2_tests.blood): procedural open spherical cap (1,537 vertices / 3,008 triangles), alternating emissive stripes, 64x64 pixels, 64 spp, four bounces, denoising disabled. No external assets. The comparison changes the actual material and enables deterministic split-glass request for the thin mode; the measured residual is a fixture-specific interior mean absolute deviation from local stripe means, not universal render variance or an eye-scene accuracy score.

| Measure | CPU legacy | CPU thin | RTX legacy | RTX thin |
|---|---:|---:|---:|---:|
| Center transmission relative to no cap | 0.93402755 | 0.98013985 | 0.9305554 | 0.98013985 |
| Mean interior residual | 0.010044392 | 0.00009937286 | 0.010578339 | 0.00009937452 |
| Summed stripe center seed delta | 0.010485984 | 0.00000025331974 | 0.0146179795 | 0.00000024586916 |

Both backends report relative Fresnel reflectance 0.019860258 and white-furnace energy 1.0; zero-pixel measured stripe-edge shift and minimum edge ratio 0.9795108 versus no-cap control. RTX residual reduction 99.06%. CPU 3/3 and RTX 3/3 tests passed with exit 0; the RTX 5070 Laptop GPU Vulkan path performed nine actual 64x64/64-spp traces. Timings include test compilation (~50.65 s CPU and 70.526 s RTX), so they are not render-speed comparisons. Source SHA256 `9e5265e338995ae0e2c4e463df5696f022ffed83fb4e2bd038327feb56b114e7`. Native engine tree `a73952378aea47e110b453287a5d73179f1104b7`. CPU log SHA256 `c8dcb7cad3320349171b45ffd1f10194df54630ff651ddf7fe3a8f72119abf0b`; RTX log SHA256 `794df0cf31892f42023bfb8fdaaa0b33119351b5ea768ee098028b2920d71bfd` (logs remain local). The fixture emits metrics, not saved images.

Reproduce in the materialized engine using the documented Windows build environment: `scripts/bloodshot test --only curved_thin_cornea_v2_tests.blood --release --timeout 120 --show-output`, once on CPU and once with `BLOODSHOT_TRACE=wgpu`, `BLOODSHOT_GPU_INFO=1`, `BLOODSHOT_WGPU_BACKEND=vulkan`. Keep the actual adapter and result. Existing renderer implementation is unchanged; production material approval remains separate.

## Reproduce and report

1. [Materialize the pinned checkout and build the public scene](windows.md). Keep source revisions and settings fixed.
2. Run CPU and explicit wgpu. Confirm the adapter and the trace line. Save the original PNGs; compare decoded RGB without rescaling or grading.
3. For timing, alternate baseline/candidate order and report at least one cold launch and three warm runs, preferably more. For a cold result, state exactly what was reset. Never infer cold state merely because a process restarted.
4. Separate scene prep, shader/device startup, path tracing, readback/PNG write and final encode. Label whole-command wall time as wall time; do not sum overlapping stages.
5. For motion include the scene revision, range, sample count, render resolution, actual output count, playback rate, and any visual differences in moving edges, shading or flicker. [Submit a benchmark](../.github/ISSUE_TEMPLATE/benchmark.md) including failures.

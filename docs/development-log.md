# Development journal

This is a record of experiments, not a feature checklist for the current release. Only the files and revision in [source-lock.json](../source-lock.json) are delivered by the source materializer. The measurements below are from controlled development fixtures on one Intel Core i9-14900HX / RTX 5070 Laptop GPU Windows machine. Some development benchmark inputs are not redistributable and are not bundled. See the [benchmark protocol](benchmarks.md) and [public fixtures](../fixtures/).

## 2026-12-30 — Hybrid processing and architecture

| Experiment | Measured result | Status |
|---|---|---|
| CPU preparation ahead of GPU rendering, 18 frames 640 × 360, 24 spp | 89.426 → 77.258 s (13.6% shorter); 23.075 s real overlap, identical raw PNG, JPEG and silent MP4; resume verified | Separate pipeline candidate; wrapper not shipped |
| Index-range interning, actual four-frame geometry input | 24.05 → 4.06 MB (83.1% lower); exact 45 mesh spans, all 12.2M vertex words; native parser fixture 17–29% faster | Native integration candidate: 30/30 exact raw NVIDIA frames across eye, hand and stars; eye load 113.756 → 92.166 ms (19.0% shorter) and peak working set 644.59 → 609.11 MiB. Two warm pairs are not enough to establish stable whole-render acceleration; not shipped. |
| Static sphere hierarchy reuse, 24 exposures | 101.1 → 11.1 ms construction stage, exact node/primitive ordering | Prototype, small absolute time saved |
| BVH construction, actual 122,596 triangles | 13–16.5% shorter median tree builds, exact node and primitive ordering | Isolated CPU candidate, not render-time gain |
| Rigid transform interpolation, 1,025 native mathematical samples | At a 90° turn midpoint, radius 0.7071 → 1.0; strict mode rejects shear | Shipped opt-in rig method; 4/4 VM and native tests, 13/13 legacy native regression tests, exact displayed CPU/GPU synthetic 64x64 motion proof. Not full rig IK. |
| RTX ray query | Physical adapter advertises required Vulkan acceleration and ray-query features; isolated native executable and shader compiled | Hardware dispatch on RTX 5070: initial 312/24,636 strict numeric mismatches; exact division and sqrt and fast-corrected variant both 24,636/24,636 exact, zero missing/invalid candidates. Bounded separate microfixture; no production integration or speed claim. |
| Import interoperability | Original skinned GLB fixture, three sampled poses; 4/4 CPU VM static-import tests and 22 unsupported-input rejection controls | Evaluated GLB frames only; full native skinned rig import and .blend conversion not yet delivered |

| Public opt-in shared topology API | Synthetic original fixture: 18 to 6 stored index words, eight exact CPU/RTX PNGs; combined 16/16 native tests and rigid-motion visual parity | Shipped; scope is immutable ordered mesh indices, not physical VRAM or whole-render speed. |

| Stationary rigid contact | Original off-origin triangle, native CPU and RTX 96x96/128 spp exact grayscale per mode; drift-band brightness 0.44596714 to 0, contact retained | Shipped opt-in; combined 21/21 tests. Single stationary vertex/flat PBR, not general IK or speed claim. |

| Matched eye atlas traffic, 24 frames 640x360/48 spp | 3,849,952,512 to 962,500,224 bytes (75% less); 107.379 to 105.226 s wall, all 24 raw frames and final MP4 byte-identical | One sequential matched sample; no VRAM/universal speed claim; scene/takes not bundled. |
| Original curved thin optical surface | CPU and RTX 3/3 native tests; on RTX 99.06% lower measured interior residual versus legacy alpha, zero stripe-edge shift, edge ratio 0.9795108 | Shipped original regression test only; existing renderer/defaults unchanged. No private scene or photorealism claim. |

### Tests that did not earn promotion

- Larger eight-frame batches: about 2% shorter in one matched test, higher peak GPU memory. Default stays at four.
- Narrow eye shader: 37.7% smaller source and matching native GPU pixels, but about 0.55% warm wall-time gain.
- Strip readback overlap: matching full-resolution images, about 2% slower for the measured eye sequence. Disabled by default.
- Eye material/light changes: improved some local visual features but did not improve overall reference fidelity. Kept separate.

### Next milestones

Persistent native device/pipeline lifetime with explicit scene ownership, verified device-loss handling, incremental geometry and texture reuse, direct hardware ray-query feasibility, typed natural-motion controls, and a high-fidelity open-format asset bridge. New source will be published only after relevant integration and regression tests pass. No claim of Blender feature parity or production-ready long-form animation yet.

Work is reproducible and contributions are welcome. [Report an issue](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/issues/new/choose) or [discuss an experiment](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/discussions).

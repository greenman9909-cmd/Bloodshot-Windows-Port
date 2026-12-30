# Bloodshot — Improved Native Windows Port

<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/anomalyco/bloodshot/dec5773b290b42b55f097c703e7cc4fdd0b55b7e/docs/brand/bloodshot-dark.svg">
    <img alt="Bloodshot" width="880" src="https://raw.githubusercontent.com/anomalyco/bloodshot/dec5773b290b42b55f097c703e7cc4fdd0b55b7e/docs/brand/bloodshot-light.svg">
  </picture>
  <p><strong>AI-first 3D production in Blood. Native Windows GPU rendering.</strong></p>
</div>

A source fork of [Anomaly's Bloodshot](https://github.com/anomalyco/bloodshot) for AI agents and code-first creators who want to **describe a scene in Blood, trace it on a Windows GPU, and check the result against the CPU**. The design prioritizes declarative scene code, reproducible commands, and direct agent control rather than a click-driven interface. The first release focuses on analytic sphere clouds, alpha coverage, procedural fog and keeping unchanged texture data on the GPU between frames.

**[Engineering updates](docs/development-log.md) | [Build on Windows](docs/windows.md) · [Benchmark data](docs/benchmarks.md) · [Contribute](CONTRIBUTING.md) · [Roadmap](ROADMAP.md)**

> **Early development.** Native NVIDIA tracing and reproducible CPU/GPU fixture checks work on the tested Windows laptop. A complete filmmaking suite or Blender replacement is a goal, not a feature claim.

## See the difference

| CPU reference | Windows GPU (Vulkan / wgpu) |
|:---:|:---:|
| ![CPU frame: tinted ellipsoids and an alpha-cutout card](docs/images/spheres-cpu.png) | ![GPU frame: the same analytic scene](docs/images/spheres-wgpu.png) |
| ![CPU frame: procedural fog over a planar surface](docs/images/fog-cpu.png) | ![GPU frame: the same density variation and lighting](docs/images/fog-wgpu.png) |

These are matched native renders, not concept art. In the first pair only **two RGB channel values** differ by one level out of 255; in the second, just one. In both tests the aim is the same picture on the GPU, not a more dramatic grade. Both [scene files](fixtures/) are included and use no external meshes or textures.

## Native Windows port: real before / after

![Matched native RTX renders: previous and optimized topology loader](docs/images/topology-native-comparison.png)

The original rendered PNG pairs in these three scenes are byte-identical. On the four-frame eye take, the experimental loader reduced stored index words by 83.1%, native scene loading by 19.0% and peak working set by 35.5 MiB. This private-kit-derived loader is not included in the public engine; the separate public topology API below is now included. Rendered comparison credits: Hyperreal 3D by Final Phase; idea after a hand transition film by ryles.aep. Photo textures: [Poly Haven](https://polyhaven.com) (CC0). See [image provenance](NOTICES.md).

![Original synthetic RTX motion comparison: left affine pinches the blur, right rigid TRS preserves curvature](docs/images/rigid-motion-rtx.png)

**New in the engine:** opt-in `Rig.expose_with_motion(..., ShutterMotion.RigidTrs)` preserves the curved rotational shutter path. The default `Rig.expose` remains affine-compatible. Matched 64x64, 128-spp CPU and RTX grayscale output was byte-identical per mode; 4/4 new VM and native tests and 13/13 legacy native tests passed. This is a rigid-shutter fixture, not full character IK.

**New in the engine:** opt-in `ContactMesh.bind` and `ContactMesh.expose` fix an authored stationary surface vertex throughout a rigid shutter interval. The original 96x96, 128-spp triangle test produced identical grayscale bytes per mode on CPU and RTX; drift-band brightness 0.44596714 to 0, anchored contact retained. Combined 21/21 selected native tests passed. This is one stationary vertex of an immutable rigid mesh with flat PBR, not multi-contact IK or a physical-distance measurement.

**New in the engine:** opt-in `Geometry3D.add_shared_topology` and `Geometry3D.shutter_mesh_shared_topology` reuse exactly equal immutable ordered index words while preserving independent geometry and mesh IDs. In an original synthetic scene the stored index words fell from 18 to 6 (two-thirds fewer); all eight raw CPU/RTX PNGs were byte-identical across old and new storage modes. The combined rigid-motion and topology revision passed 16/16 selected native tests. Existing `add` and `shutter_mesh` retain independent index storage. This measures index storage, not total VRAM or render speed.

**New regression coverage:** the original asset-free [curved thin optical surface fixture](src/host/tests/curved_thin_cornea_v2_tests.blood) verifies existing thin transport on CPU and RTX. On a 64x64/64-spp striped target it preserved measured stripe positions and 97.95% edge contrast, with 99.06% lower interior residual than the legacy alpha approximation on RTX. Three tests passed on each backend, nine actual Vulkan traces. This is a material/transport fixture, not a new renderer implementation or a claim that a private eye scene is photorealistic. [Full measurements](docs/benchmarks.md#curved-thin-optical-surface-regression-shipped-test-only).

## What changed

- Analytic sphere rendering on wgpu, including droplet stretch, tint, rotation and alpha-tested interactions with triangle geometry.
- GPU support for procedural height fog, linear environment filtering and specular antialiasing on the tested paths.
- Resident texture-atlas reuse with bounded parallel CPU packing. On one four-frame eye sequence it cut total atlas writes **75%**, not total render time: warm time fell from 9.40 s to 9.20 s on average across two candidate runs.
- The verifier and regression tests distinguish the paths implemented here from unsupported features.

## Performance in practice

![Matched CPU/warm GPU timings for hand, eye and stars on RTX 5070 Laptop GPU](docs/brand/benchmark-chart.svg)

Same Windows laptop, CPU path trace versus warmed NVIDIA RTX 5070 Laptop GPU path trace. Same scene inputs, resolution (1600 × 900) and 48 samples per pixel on both paths.

| Still | CPU | Warm GPU | CPU time ÷ GPU time |
|---|---:|---:|---:|
| Hand | 8.318 s | 2.540 s | 3.28× |
| Eye | 24.770 s | 14.866 s | 1.67× |
| Stars | 12.784 s | 1.814 s | 7.05× |

Not a Blender comparison, a Linux-versus-Windows speedup, or a real-time frame-rate claim. A cold Earth test was **slower and noisier** on GPU. The [full notes](docs/benchmarks.md) separate shader startup, warm execution, image differences and video finishing.

## Original Bloodshot agent skill

The [original upstream Bloodshot skill](skills/bloodshot/SKILL.md), reference guides and examples are included unchanged at the engine-compatible upstream pin. Use [the Windows integration guide](skills/README.md) to author and verify films with an agent such as Claude Code.

## What's in this repository?

The 30 edited engine/test files live under [src](src/). The [upstream](https://github.com/anomalyco/bloodshot/tree/dec5773b290b42b55f097c703e7cc4fdd0b55b7e) submodule pins the unmodified public source. The [materializer](tools/materialize.py) joins the two and verifies the **entire engine Git tree**, not just the changed files, against the tested candidate before adding the two public fixtures. The result is a buildable source checkout, not a Windows binary installer. Blood 0.0.23 is pinned; Windows x64 support was already experimental upstream. This fork extends the rendering paths, not the Blood language itself.

No third-party film kit, private scenes, benchmark footage, camera takes, SDK binaries or artist texture packs are bundled. The public fixtures can be built without them.

## License and community

**Build something with us.**

- [Start a discussion](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/discussions): ideas, workflows and feedback.
- [Report an issue](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/issues/new/choose): reproducible failures and benchmarks.
- [Open a pull request](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/pulls): bring a tested improvement and show your evidence.
- [Roadmap](ROADMAP.md): the next technical milestones and what counts as a win.

Forks and pull requests are welcome. Engine code: [MIT](LICENSE), original copyright © 2026 Anomaly. See [notices](NOTICES.md) for third-party components and fork attribution. Independent project, not an official Anomaly or NVIDIA release.

The Bloodshot wordmark is displayed from the pinned upstream repository and credited to Anomaly; this is an independent community Windows port. If these Windows rendering tools help your work, you can [support the maintainer on Ko-fi](https://ko-fi.com/maximilian54).

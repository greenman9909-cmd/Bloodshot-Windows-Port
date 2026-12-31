# Changelog

## 2026-12-31: a walking character from one picture

- New guide `skills/bloodshot-short-films/references/characters-from-a-picture.md`: run [BloodLathe](https://github.com/Sstobo/bloodlathe) natively on Windows and draw its characters on the ray cores.
- New film `figure` and tools in `scripts/character/`: metal and grooves from a flat drawing, skeleton and moves, ground speed, stills and clips.

## 2026-12-31: film skill, improvement log and upright videos

- `skills/bloodshot-short-films/LOG.md`: every fault from the first films with cause, fix and check, and an open list to work on next. The skill now reads it before a film and adds to it after.
- `scripts/vertical.py`: an upright 1080x1920 version of a wide film that follows the action, with frames you can correct by hand.
- `scripts/edit.py --cuts` prints the exact cut list. `scripts/cutcheck.py` handles any size and frame rate.

## 2026-12-31: ray cores, denoiser, five films and the film skill

**Rendering on Windows**

- Hardware ray queries on RTX cards through an extended wgpu-native library, also for meshes that bend during the shutter. Switch: `BLOODSHOT_TRACE_WALK=rays`. Without the library the engine keeps its software walk.
- Faster software walk that visits the nearest box first. The old fixed order is still there for checks (`BLOODSHOT_TRACE_WALK=rope`).
- Intel Open Image Denoise on Windows. Switch: `BLOODSHOT_DENOISE=oidn`.
- Region renders, holdouts and layered lacquer on the card.
- PNG files are written by several processor threads.

**Working with a film**

- `run_tunable_cli` keeps meshes and textures while values change in a live session.
- Session commands `pick`, `objects` and `help`; render a region by object name. `scripts/live.sh` keeps a session open between separate commands, which suits an AI.
- The graphics card's encoder also writes 10-bit HEVC and AV1. Deep canvases send 16-bit frames to the encoder on Windows.

**Films and guides**

- Sources of five example films: `race`, `duel`, `night`, `fever`, `horizon`.
- New skill `skills/bloodshot-short-films` with guides, scripts and a reviewer prompt.
- `AGENTS.md`, so any coding model can set this up. New README and fast path guide.

## Curved thin optical surface regression

- Added an original asset-free native test for open curved thin transmission, stripe alignment, energy conservation, and seed repeatability. CPU and RTX passed 3/3 tests each; nine actual Vulkan traces. No engine implementation or default changes.

## Stationary rigid contact

- Added opt-in `ContactMesh.bind` and `ContactMesh.expose` for one authored stationary surface vertex, using existing rigid shutter interpolation. Rejects inconsistent endpoints, stale geometry binding, changing scale, and out-of-scope motion; flat PBR only.
- Original 96x96/128-spp CPU and RTX tests produced exact per-mode grayscale bytes. Drift-band brightness fell to zero; 21/21 selected combined native tests passed.

## Shared immutable mesh topology

- Added opt-in `Geometry3D.add_shared_topology` and `Geometry3D.shutter_mesh_shared_topology`, preserving independent vertex data and exact local index order; invalid or mismatched sources fail without mutation.
- Added original synthetic regression and visual fixture. All eight CPU/RTX raw PNGs were byte-identical across storage modes; stored index words fell from 18 to 6.
- Combined revision passed 16/16 selected native tests and repeated rigid-motion CPU/RTX proof. Default paths remain unchanged.

## Rigid motion and verified visual comparisons

- Added opt-in `Rig.expose_with_motion` with strict `ShutterMotion.RigidTrs`; existing affine default unchanged, unsupported scale/shear/light/emission interpolation rejected.
- Added native and VM regression tests plus an original synthetic CPU/GPU visual fixture.
- Added attributed native-port render comparisons and constrained benchmark findings. Hardware ray queries remain experimental.

## Initial Windows GPU source release

- Pinned Anomaly Bloodshot to `dec5773b290b42b55f097c703e7cc4fdd0b55b7e` and preserved upstream copyright and third-party notices.
- Added the tested analytic sphere/alpha and fog paths, shader specialization, verified feature advisories, regression coverage, and resident texture atlas updates.
- Published a verified source materializer, two original asset-free comparison scenes and CPU/GPU image pairs.
- Documented warm/cold timing, negative results, build prerequisites, and which production tools and assets are not included.

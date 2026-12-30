# Changelog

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

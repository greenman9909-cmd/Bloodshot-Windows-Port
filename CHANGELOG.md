# Changelog

## Rigid motion and verified visual comparisons

- Added opt-in `Rig.expose_with_motion` with strict `ShutterMotion.RigidTrs`; existing affine default unchanged, unsupported scale/shear/light/emission interpolation rejected.
- Added native and VM regression tests plus an original synthetic CPU/GPU visual fixture.
- Added attributed native-port render comparisons and constrained benchmark findings. Hardware ray queries and the new public topology API remain experimental.

## Initial Windows GPU source release

- Pinned Anomaly Bloodshot to `dec5773b290b42b55f097c703e7cc4fdd0b55b7e` and preserved upstream copyright and third-party notices.
- Added the tested analytic sphere/alpha and fog paths, shader specialization, verified feature advisories, regression coverage, and resident texture atlas updates.
- Published a verified source materializer, two original asset-free comparison scenes and CPU/GPU image pairs.
- Documented warm/cold timing, negative results, build prerequisites, and which production tools and assets are not included.

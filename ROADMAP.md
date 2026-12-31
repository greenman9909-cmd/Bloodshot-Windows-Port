# Roadmap

| Priority | Next experiment | What counts as a win |
|---|---|---|
| 1 | Run the example films on other RTX cards and generations | Times and pictures from at least three different cards |
| 2 | Get the ray functions into wgpu-native itself | No own library build needed |
| 3 | Faces, crowds and longer acting scenes | A one minute scene that holds up at full size |
| 4 | Keep renderer/device warm across frame batches | Lower cold-to-first-use and repeated wall time; no missing work or fallback |
| 5 | Measure barriers, readback, mixed CPU preparation and GPU work | End-to-end improvement with identical or explicitly reviewed frames |
| 6 | Resolve Earth noise and eye shading differences | Matched scenes and moving comparisons, not only numerical scores |
| 7 | Expand shareable motion fixtures and run on other adapters | Reproducible outputs, public test data and clear unsupported-feature messages |

Ideas are not release claims. Improve one bottleneck at a time; retain a stable CPU reference and report regressions alongside faster results.

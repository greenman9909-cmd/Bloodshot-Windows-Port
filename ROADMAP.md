# Roadmap

| Priority | Next experiment | What counts as a win |
|---|---|---|
| 1 | Keep renderer/device warm across frame batches | Lower cold-to-first-use and repeated wall time; no missing work or fallback |
| 2 | Measure barriers, readback, mixed CPU preparation and GPU work | End-to-end improvement with identical or explicitly reviewed frames |
| 3 | Resolve Earth noise and eye shading differences | Matched scenes and moving comparisons, not only numerical scores |
| 4 | Expand shareable motion fixtures and run on other adapters | Reproducible outputs, public test data and clear unsupported-feature messages |

Ideas are not release claims. Improve one bottleneck at a time; retain a stable CPU reference and report regressions alongside faster results.

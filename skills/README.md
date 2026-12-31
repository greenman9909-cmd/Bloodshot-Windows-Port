# Skills

- `bloodshot/`: Anomaly's original engine manual, unchanged.
- [`bloodshot-short-films/`](bloodshot-short-films/SKILL.md): how to make a whole film, written while making the five example films. Works with any coding model that can edit files, run commands and look at pictures.

To use the film skill outside this repository, copy its folder into `~/.claude/skills/` for Claude Code, or tell another model to read its `SKILL.md`.

## Original Bloodshot skill and Windows port

`bloodshot/` is the original Anomaly Bloodshot skill from [pinned upstream dec5773](https://github.com/anomalyco/bloodshot/tree/dec5773b290b42b55f097c703e7cc4fdd0b55b7e/skills/bloodshot), including runnable examples, reference documents and the shot calculator wrapper. All 23 upstream Git blobs are unchanged; hashes are in `upstream-skill-lock.json`. Original copyright (c) 2026 Anomaly, MIT [license](../LICENSE).

Use the original skill for scene authoring, motion and production QA. For this fork follow [Windows build instructions](../docs/windows.md) and materialize the pinned engine with `python tools/materialize.py` first. Work in that engine root; the materialized checkout already includes upstream documentation and the original skill, `scripts/bloodshot`, and `tools/shot`. Original relative links into `docs/` and `AGENTS.md` refer to that checkout or the `upstream/` submodule. The repository's `.claude/skills/bloodshot` entry points Claude to these instructions. No setup command runs automatically.

For actual GPU benchmarks, request explicit `BLOODSHOT_TRACE=wgpu`, `BLOODSHOT_WGPU_BACKEND=vulkan`, `BLOODSHOT_GPU_INFO=1` and confirm physical adapter. Do not silently fall back to CPU or assume a Metal-only method works on Windows. The original source guidance and the Windows fork are separate layers. Private production assets and unverified renderer experiments are not included.

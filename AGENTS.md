# For AI agents

You are in a Windows port of the Bloodshot 3D engine, with skills for making films as code. This file is for Claude Code, Codex and any other coding model.

## What to read

| Task | Read |
|---|---|
| Set this up | the steps below, then `docs/windows.md` and `docs/fast-path.md` |
| Make or improve a film | `skills/bloodshot-short-films/SKILL.md` |
| Find an engine call | `skills/bloodshot/SKILL.md` (the original manual) |
| Change the engine | `CONTRIBUTING.md`, `docs/maintainers.md` |

## Set up from nothing

Tell the user before each download what it is, where it comes from and how large it is, and wait for a yes. Do not change system settings.

1. Check: Windows x64, Git with Git Bash, Python 3.9 or newer, LLVM 19 or newer, Visual Studio C++ Build Tools, Windows SDK. `nvidia-smi` shows the card. List what is missing and let the user install it.
2. `git submodule update --init --depth 1 upstream`
3. `python tools/materialize.py --check`, then `python tools/materialize.py`. The engine appears in `.work/engine`.
4. In PowerShell, in `.work/engine`: read `scripts/windows-setup.ps1`, then run `.\scripts\windows-setup.ps1 -FfmpegLicense lgpl`.
5. In Git Bash, in `.work/engine`: `source target/win/env.sh && ./scripts/bloodshot build race`
6. First picture, small: `BLOODSHOT_TRACE=wgpu BLOODSHOT_WGPU_BACKEND=vulkan BLOODSHOT_GPU_INFO=1 BLOODSHOT_SPP=8 ./target/race.exe --stills out --at f851 --size 640x360 --scale 1`. **Open the picture and look at it.** The log must name the user's card.
7. Optional, for speed: `docs/fast-path.md`. Render the same picture again and tell the user both times.

When a step fails, show the first error line, fix that one, and go on. Never report a step as done that you did not see working.

## While you work

- Film sources go into `.work/engine/src/examples/flagship/<name>/`. That folder is not under version control here: copy finished films somewhere safe.
- Keep renders, songs, sounds, keys and private files out of this repository.
- Look at every picture you make. Say what you could not check, sound for example.
- Leave `upstream/` and `skills/bloodshot/` unchanged.

# Bloodshot for Windows, with a film kit for AI

![Six pictures from the example films: a red car, a dragon on fire, two samurai, two metal robots, a black hole and an open engine](docs/images/showcase.jpg)

**Every picture on this page is code.** No models were downloaded, no camera was used, and nothing here came out of an image generator. An AI coding model wrote the films in [Blood](https://github.com/anomalyco/bloodshot), and a laptop graphics card rendered them.

This is an independent Windows version of [Anomaly's Bloodshot](https://github.com/anomalyco/bloodshot), the open-source 3D engine for code and AI agents. It adds hardware ray tracing and a denoiser on Windows, five example films with full source, and a skill that teaches your AI how to make films like these.

**[Set it up](#set-it-up) · [Tell an AI to do it](#let-an-ai-set-it-up) · [What is different](#original-and-this-version) · [The film skill](skills/bloodshot-short-films/SKILL.md) · [Measurements](docs/benchmarks.md) · [Roadmap](ROADMAP.md)**

## Original and this version

| | Original Bloodshot | This version |
|---|---|---|
| Where it is at home | macOS with Metal. Windows is experimental | Windows with an NVIDIA RTX card |
| Ray tracing on Windows | On the card, computed in software | On the card's **ray cores**, also for bending bodies and cloth |
| Car film, one 1080p picture, 24 rays | 23.9 s | **3.3 s** |
| Sword film, one 1080p picture, 24 rays | 123.9 s, on the processor | **2.6 s** |
| Denoiser | macOS only | Windows too (Intel Open Image Denoise) |
| Sphere clouds, fog, layered materials on Windows | Fall back to the processor | On the card |
| Fix one part of a picture | Whole frame on the Windows card | Only that region, on the card |
| Live session | Change a value, the scene is built again | Films can keep their meshes. Ask what a pixel shows, list objects by name |
| 10-bit video on Windows | Processor encoder, from 8-bit frames | Card encoder too, from 16-bit frames |
| Moving objects | Rotations blurred along straight lines | Optional true curved blur, planted contact points |
| Example films | Studies and lessons | The same, plus five short films |
| AI skill | The engine manual | The same manual, plus a skill for the whole film |

Timed on one laptop (RTX 5070 Laptop GPU, 8 GB) with the same scenes, the same 24 rays and no denoiser. [How we measured, and where it is not faster](docs/benchmarks.md#original-against-this-version).

![The same picture from both versions with the time each needed](docs/images/original-vs-this.jpg)

The scene language, the camera, the materials, the simulation and most of the engine are Anomaly's work. If you are on a Mac, use the original.

## How the pieces fit

```mermaid
flowchart LR
  A[Your idea<br>and song] --> B[AI model<br>and film skill]
  B --> C[Engine: Anomaly<br>plus this version]
  C --> D[Ray cores<br>and denoiser]
  D --> E[Pictures]
  E --> F[Cut, sound,<br>check]
  E -. look, fix one thing .-> B
```

1. **Engine.** This repository holds only the changed files. `tools/materialize.py` joins them with Anomaly's pinned source and checks the result by its hash.
2. **Ray library.** `tools/build-ray-library.sh` adds ray-core functions to wgpu-native and builds it.
3. **Denoiser.** Intel's library, loaded when present. It lets you use 24 rays where you would need hundreds.
4. **Skills.** The [engine manual](skills/bloodshot/SKILL.md) by Anomaly says what exists. The [film skill](skills/bloodshot-short-films/SKILL.md) says how to work: brief, model, move, light, render, cut, check, repeat.

Parts 2 and 3 are optional. Without them the engine still works, only slower.

## Let an AI set it up

Open Claude Code, Codex or another coding model in an empty folder and paste this:

```text
Set up https://github.com/greenman9909-cmd/Bloodshot-Windows-Port on this PC.

Clone it, then read AGENTS.md and follow "Set up from nothing" step by step.
Before every download tell me what it is, where it comes from and how big it is,
and wait for my OK. Do not change system settings.

You are done when the film "race" has rendered one small picture on my graphics
card and you have opened that picture and looked at it. Then do docs/fast-path.md
and tell me the render time before and after.
```

When it works, ask for a film. The more exact the brief, the better the film:

```text
Read skills/bloodshot-short-films/SKILL.md and follow it.

Make a 15 second film, 1080p, 30 pictures per second.
Night, rain, a narrow street with lit shop windows. A dark green coupe stands with
its engine running. 0-4 s: slow move along the wet body, reflections slide over it.
4-9 s: it pulls away, the rear drops, spray behind the tyres. 9-15 s: camera low
beside the front wheel, then it leaves the picture.
Never: empty background, plastic paint, frozen pictures, floating wheels.

Build the car alone first and show me four sides before you build the street.
```

More about briefs in [prompt.md](skills/bloodshot-short-films/references/prompt.md). The films on this page were made with Claude Code over many rounds of looking and fixing. One prompt gives you a start, not a finished film.

## Set it up

You need Windows 11 or 10 (x64), an NVIDIA RTX card for the fast path, Git, Python 3.9 or newer, LLVM 19 or newer, Visual Studio C++ Build Tools and a Windows SDK. In PowerShell:

```powershell
git clone https://github.com/greenman9909-cmd/Bloodshot-Windows-Port.git
cd Bloodshot-Windows-Port
git submodule update --init --depth 1 upstream
python tools/materialize.py
cd .work/engine
.\scripts\windows-setup.ps1 -FfmpegLicense lgpl
```

Then in Git Bash, in the same folder, render your first picture:

```bash
source target/win/env.sh
./scripts/bloodshot build race
export BLOODSHOT_TRACE=wgpu BLOODSHOT_WGPU_BACKEND=vulkan BLOODSHOT_GPU_INFO=1 BLOODSHOT_SPP=24
./target/race.exe --stills out --at f851 --size 960x540 --scale 1
```

The [Windows guide](docs/windows.md) explains every step. The [fast path guide](docs/fast-path.md) adds the ray cores and the denoiser.

## The example films

| | |
|---|---|
| ![Red car in a tunnel](docs/images/film-race.jpg) **`race`** Two cars, a wet street, an engine that comes apart | ![Dragon with a burning mane](docs/images/film-dragon.jpg) **`fever`** A dragon and a rock giant sculpted as solid fields |
| ![Two samurai fighting](docs/images/film-duel.jpg) **`duel`** Lamellar armour, simulated cloth, a sword held by two hands | ![Two metal robots](docs/images/film-robots.jpg) **`night`** Machine bodies, a cape in flight, electric arcs |
| ![Black hole](docs/images/film-horizon.jpg) **`horizon`** Light bent by a black hole, one custom shader | ![Open engine](docs/images/film-engine.jpg) **`race`**, inside the engine |

The sources are in [src/examples/flagship](src/examples/flagship/). Read them, change them, use parts of them. The sounds and songs from our finished videos are not included.

### New: a walking character from one picture

![Metal robot: walking, face, feet and hand](docs/images/film-figure.jpg)

[BloodLathe](https://github.com/Sstobo/bloodlathe) makes a rigged model from drawings. Our [guide and tools](skills/bloodshot-short-films/references/characters-from-a-picture.md) run it natively on Windows, turn flat drawn grey into metal, and draw it on the ray cores with the film `figure`. On our laptop: 1 min 36 s for a quick model, 6 min 23 s for the finer one in the picture. The drawings need an image maker. Tested on one robot so far.

## What is in the film skill

- **[Modelling](skills/bloodshot-short-films/references/modelling.md)**: cars from section curves, bodies built from the skeleton out, armour, creatures, and why things look like toys.
- **[Motion](skills/bloodshot-short-films/references/motion.md)**: weight, contact, hands that really hold things.
- **[Fast rendering](skills/bloodshot-short-films/references/fast-rendering.md)**: what made pictures cheaper and what only looked like it would.
- **[Edit and sound](skills/bloodshot-short-films/references/edit-and-sound.md)**: finding the real beat of a song and moving a finished cut onto it.
- **[Getting better in rounds](skills/bloodshot-short-films/references/improvement-loop.md)**: the loop with a separate reviewer, including lessons from character work in Blender.
- **Scripts** for the render queue, contact sheets, cutting, mixing and finding frozen or black pictures.

## Honest limits

- Tested on one laptop. Other cards, AMD and Intel included, are not tested.
- A picture takes seconds, not milliseconds. This is not real time.
- 8 GB of card memory is tight for scenes with several full characters.
- Ray cores need the library you build in the fast path guide. The standard download does not have them.
- There is no window with buttons. You work with text, or your AI does.
- We make no speed claim against Blender. We did not run a fair comparison.
- The films still show their limits: faces, crowds and long acting scenes are not solved here.

## Repository

| Folder | Contents |
|---|---|
| `src/` | changed engine files, tests and the example films |
| `overlay/` | changed scripts and setup files, and the ray library patch |
| `upstream/` | Anomaly's original source, pinned, unchanged |
| `skills/` | the original engine manual and the film skill |
| `tools/` | join and verify the source, build the ray library |
| `docs/` | setup, measurements, development log |

Earlier work on this port, with matched picture pairs and test numbers, is in the [benchmark notes](docs/benchmarks.md) and the [development log](docs/development-log.md).

## Join in

[Discussions](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/discussions) for ideas and films you made. [Issues](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/issues/new/choose) for faults and benchmarks, results from other cards most of all. [Pull requests](https://github.com/greenman9909-cmd/Bloodshot-Windows-Port/pulls) with a test or a before and after picture. See [CONTRIBUTING.md](CONTRIBUTING.md).

If this helps your work, you can [support the maintainer on Ko-fi](https://ko-fi.com/maximilian54).

## Credit and license

Bloodshot and the Blood scene interface are © 2026 Anomaly, released under the [MIT license](LICENSE). The changes, films and film skill here are offered under the same terms. [Notices](NOTICES.md) lists third-party parts. This is an independent project, not a release by Anomaly, NVIDIA or Intel.

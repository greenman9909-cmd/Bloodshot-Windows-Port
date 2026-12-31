---
name: bloodshot-short-films
description: Make short 3D films as code with the Bloodshot engine on Windows - model the things, light and animate them, render fast on an NVIDIA RTX card, cut to a real song, add sound, and improve in review rounds. Use for a car film, a fight, creatures, robots, a trailer, a music edit, or when a render is slow, a model looks like a toy, or a cut feels off the beat. Works with any coding model that can run commands and look at pictures.
---

# Short 3D films with Bloodshot

The film is a program. Every picture is a function of time, so any frame can be drawn alone, drawn again, or changed without touching the rest.

You need three abilities: edit files, run commands, and **open pictures and look at them**. Without the third one, stop and tell the user: a build that passes is not a picture that works.

The engine's own manual is `skills/bloodshot/SKILL.md`. Read it for the exact calls. This skill is the way of working around it: what to do in which order, what went wrong, and what fixed it.

## The order

0. **Read `LOG.md`.** It lists what is still weak. Pick at most two open points for this film.
1. **Brief.** Write the film down second by second: place, camera, light, action, sound, and what must never happen. `references/prompt.md`
2. **Song first.** Find tempo, bars and drops with `scripts/song.py`. Plan the cuts on bars. `references/edit-and-sound.md`
3. **Model the hero alone.** One object, neutral light, four sides. Do not build the world until the hero looks right close up. `references/modelling.md`
4. **Block the film.** Rough shapes, final cameras, small pictures. A contact sheet of the whole film: `scripts/sheet.py`.
5. **Move it.** Quarter size, 8 rays. Weight, contact, speed. `references/motion.md`
6. **Dress it.** Surroundings, light, weather, small parts. An empty background is the most common fault.
7. **Improve in rounds.** One change per round, the worst thing first. `references/improvement-loop.md`
8. **Render** full size through `scripts/queue.sh`. `references/fast-rendering.md`
9. **Cut** with `scripts/edit.py`, move the cut to the song with `scripts/retime.py`, mix with `scripts/mixlib.py`.
10. **Check the finished file** with `scripts/cutcheck.py`, look at its sheets, and let a person listen.
11. **Write the log.** Every fault with its cause, fix and new check goes into `LOG.md`, and the lesson into the guide or script it belongs to.

If one shot changes, delete only its pictures and run the queue again. `scripts/stale.py` lists the edit pictures that used them.

## Rules that save a film

- Look at pictures after every change, at full size where the change is.
- Nothing stands still for more than about 0.7 seconds. The camera, the light or the subject moves.
- A hand that holds something is solved from the thing back to the shoulder, on every frame. The same for a foot on the ground.
- Never repair the same place a fourth time. After three rounds without a real gain, change the method.
- Never state a number you did not measure, and say on which machine you measured it.
- Say what you could not check. A language model usually cannot hear the mix.
- One render job on the graphics card at a time. Two are not faster.
- Original designs and songs you have a licence for.

## Files

| Question | Read |
|---|---|
| How do I ask for a film? | `references/prompt.md` |
| How do I build cars, robots, armour, creatures, cloth, a street? | `references/modelling.md` |
| Why does it look like plastic? Light and surfaces | `references/modelling.md`, second half |
| How do I get a walking character from one picture? | `references/characters-from-a-picture.md` |
| How do I make motion believable? | `references/motion.md` |
| How do I render fast? | `references/fast-rendering.md` |
| How do I cut and mix? | `references/edit-and-sound.md` |
| How does it get better instead of only different? | `references/improvement-loop.md` |
| What went wrong before, what is still open? | `LOG.md` |

| Script | Does |
|---|---|
| `scripts/queue.sh JOBS OUT` | renders all jobs, skips finished pictures, survives a stop |
| `scripts/sheet.py` | contact sheet of numbered pictures |
| `scripts/motion.py` | frozen, black and flickering pictures in a folder |
| `scripts/song.py FILE [BPM [BAR]]` | tempo, bars, loud and quiet parts |
| `scripts/edit.py SPEC FRAMES OUT` | the cut, transitions and titles |
| `scripts/retime.py PLAN` | moves a finished cut to another song |
| `scripts/mixlib.py` | places sounds and checks the sound rules |
| `scripts/vertical.py` | upright version for phones that follows the action |
| `scripts/fxlib.py`, `scripts/conform.py` | used by the scripts above: transitions and titles, song timing |
| `scripts/character/` | brings a BloodLathe character into the film `figure`: metal, skeleton, ground speed, pictures, clip |
| `scripts/stale.py` | which edit pictures use a changed range |
| `scripts/cutcheck.py FILE` | freezes, black and sheets of the finished video, any size and rate |
| `scripts/compare.py`, `scripts/loop.py` | score a render against a drawing; KEEP, REVERT, PASS or CHANGE METHOD |

The Python scripts need `numpy scipy opencv-python pillow soundfile` and FFmpeg on the PATH. The shell script needs Git Bash.

## Worked examples in the engine

Five whole films and one character stage, sources only, in `src/examples/flagship/`:

| Film | Look here for |
|---|---|
| `race` | car body from section curves, an engine that comes apart, wet street, two cars |
| `duel` | lamellar armour, cloth simulated once and replayed, two-handed sword solved from the blade |
| `night` | machine bodies built like anatomy, cape in flight, harbour set, electric arcs |
| `fever` | a rock giant and a dragon sculpted as solid fields, burning mane |
| `horizon` | a black hole that bends light, written as one custom shader |
| `figure` | any rigged glTF character on a lit floor, several moves and cameras from one line of text |

Build one: `./scripts/bloodshot build race`, then `./target/race.exe --stills out --at f851 --size 960x540 --scale 1`.

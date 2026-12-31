# A walking character from one picture

[BloodLathe](https://github.com/Sstobo/bloodlathe) (MIT, by the Bloodlathe authors) turns drawings of a figure into a rigged, moving 3D model. It is written in Blood too. This chapter runs it natively on Windows and brings the model into Bloodshot, where the ray cores of an RTX card draw it. BloodLathe is not copied into this repository: you fetch it yourself. Its recorded moves are by Quaternius (CC0).

```
picture -> questions answered -> drawing sheets -> BloodLathe -> NAME.glb -> steel.py + rig2blood.py -> film "figure"
           your AI               an image maker    processor      65 bones    this skill                 ray cores
```

## 1. BloodLathe on Windows, once

Needs Node 22 or newer, and the Blood compiler that the engine setup installed. In Git Bash:

```bash
source .work/engine/target/win/env.sh
git clone https://github.com/Sstobo/bloodlathe.git && cd bloodlathe
blood pkg update && blood pkg fetch     # its lock file asked for packages of a newer Blood than ours
mkdir -p out
for t in spin:spin light:light weigh:weight perform-tool:perform loose:loose arms:arms wear:wear close:close; do
  blood build studio/bloodlathe/${t#*:} -o out/${t%%:*}.exe; done
```

The viewer (`./bloodlathe show NAME`) says a model "isn't there" on Windows, because it compares paths with backslashes. In `stage/show.mjs`, function `behind`, replace `.replace(/^[/\\]+/, '')` with `.replace(/\\/g, '/').replace(/^\/+/, '')`.

We tested commit 8f43871.

## 2. The drawings

Follow BloodLathe's own `AGENTS.md`: `start`, `orders NAME`, draw the sheets it asks for, `build NAME`. An image maker that takes reference pictures is needed, and costs what it costs: **say the price before you draw.** Each sheet is drawn from the one before, never from words alone.

Use a design that is yours. Our image service refused a famous film character. Do not reword the order to get past that.

**Order the hand and foot sheets for anything seen closer than full body.** Without them the hands are mittens, the feet are lumps, and in our test the wrist was found halfway up the forearm. That one mistake also spread both arms wide in the walk.

## 3. Into Bloodshot

Paths below are inside `scripts/character/`. Python needs `numpy pillow opencv-python`.

```bash
python steel.py NAME.glb NAME-steel.glb --lamp 2.5   # machines only: metal, grooves between plates, glowing glass
python rig2blood.py NAME.glb NAME.rig                # skeleton and moves in one flat file, prints the move numbers
python pace.py NAME.rig                              # how fast the ground must pass under each move
python low.py NAME.rig                               # lowest point of each move: in the floor, or floating
```

Build the film with `./scripts/bloodshot build figure`. Put `target/figure.exe` beside your ray library, set the variables from `docs/fast-path.md`, and from that folder:

```bash
draw.sh C:/x/NAME-steel.glb C:/x/NAME.rig C:/x/look f20,f110 "2:3:30:70:1.15:1.0:4.7:0.045:1.08 0:2:-28:18:1.88:1.84:1.75:0.06"
```

A shot is `move:seconds:from angle:to angle:camera height:height looked at:distance:lens:ground speed`. Everything is in metres, the lens too: 0.045 is a 45 mm lens. `50` is a 50 metre lens and gives an empty brown picture.

`clip.sh` takes the number of frames instead of a list and makes a video.

## 4. Look before you believe the checks

- Hands, feet and face close up, then the walk from the front. The tool's checks said "good" while the arms stood out at 25 degrees below level instead of 65.
- Print the joints (`out/figure/NAME/joints.txt`). Elbow in the middle of the arm, hand 11 % of the height. Correct wrong ones in `joints.json`.
- Recorded moves (`Walk_Loop`) looked more natural than the computed `Walk`. One arm still swings out in the computed one.
- The film makes one mesh per picture, so long shots are drawn in batches. A 4096 texture set fills the engine's scene table: `steel.py` halves the two maps that do not need it. For a model without `steel.py`, use the 30,000 triangle version.

## What it took

One robot, one laptop (RTX 5070 Laptop GPU). Your numbers will differ.

| Step | Time |
|---|---|
| Quick build, four drawings | 1 min 36 s, 30,000 triangles |
| Finer build, eight drawings | 6 min 23 s, 30,000 and 120,000 triangles |
| Steel pass, 4096 maps | 19 s |
| One Full HD picture, 48 rays, 120,000 triangles | about 1.1 s to draw, 1.7 s with loading |

Eight sheets cost 6,015 credits at our image service. BloodLathe itself uses only the processor and costs nothing.

## Not solved

- `steel.py` guesses from colour: bright grey is steel, strong colour is paint. It is wrong for people and cloth.
- The finer model stretches its skin a little in the computed walk (1.09 % of it more than double).
- No faces that speak. Only one character tested, a robot. No people, animals or video input tested.

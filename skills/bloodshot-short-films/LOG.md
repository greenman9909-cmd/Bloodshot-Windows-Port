# Improvement log

What went wrong, why, what fixed it, and the check that catches it now. The skill gets better only through this file.

**Before a film:** read "Open" and pick at most two points to work on during this film.
**After a film:** add an entry, move what is solved out of "Open", and put the lesson where it will be read next time (a guide, a script or a check). A lesson that lives only in this log is not finished.

An entry has five parts: fault, cause, fix, check, and what nobody has verified. Numbers come from a measurement or stay out.

## Open, worst first

| # | What is weak | What would count as solved |
|---|---|---|
| 1 | The building model cannot hear its own mixes. It reads levels and places, not sound | A listening pass by a person or a model that can hear, with times, before every delivery |
| 2 | Pictures get approved from stills. Faults in motion are found late | Every shot watched as a clip at full speed, noted in the log, before the full render |
| 3 | Hard surfaces can still look like plastic close up | The hero passes four close views next to a photo of the real material, judged by someone who did not build it |
| 4 | Human faces and hands in close-up are not good enough for a long acting scene | One speaking close-up of 10 seconds that passes the outside reviewer |
| 5 | Upright versions are crops: softer, and two people far apart do not fit | The scene rendered again with an upright camera for the shots that need it |
| 6 | `vertical.py` finds only some cuts by itself in a fast edit (9 of 14 in our test) | 13 of 14 on the same clip, without inventing more than two |
| 7 | All render times come from one laptop | The same five pictures measured on two other cards |
| 8 | Finished pictures fill the disk: about 20 GB for five films | `queue.sh` reports the space it will need before it starts |
| 9 | Characters from a picture: tested on one robot only, skin stretches a little in the computed walk | A person in cloth and a creature, walk and close-up, looked at by someone who did not build them |

## 2026-12-31: a walking robot from one picture (BloodLathe)

| Fault | Cause | Fix | Check now |
|---|---|---|---|
| Robot looked like white plastic | The model file says metal 0 everywhere | `steel.py` reads metal, paint and rubber from the drawing | Close-up next to the original drawing |
| Plate lines looked printed on | They were only colour | `steel.py` cuts them into the surface as grooves | Same close-up, light from the side |
| Arms stood far out in the walk | No hand sheet: wrist found halfway up the forearm | Finer build with hand and foot sheets | Read `joints.txt`: elbow in the middle, hand 11 % of the height |
| Texture scrambled | Bloodshot counts the picture's height from the other end | `1 - v` in the film | First still |
| Empty brown pictures | Lens given as 50 instead of 0.050 | Written into the guide | Look at the first still before a series |
| "Scene3D table exceeds" | Four 4096 textures fill it | Metal and lamp maps at half size | First still of the big model |
| Viewer found no model on Windows | Backslashes in paths | One line in `show.mjs`, in the guide | `show` opens the model |

Not verified: people, cloth, animals, faces.

## 2026-12-31: two music edits, a tutorial, an upright cut

| Fault | Cause | Fix | Check now |
|---|---|---|---|
| Song felt repetitive and off the beat | AI music from a prompt, cuts placed on a plain bar grid | A real, licensed song. Cuts and impacts moved to drum hits that can be heard | `retime.py` prints drum strength at cuts against random moments |
| The dragon's mane turned into flat black strips | Any glow on a material replaced its normal shading | Glow removed from mane, fins and spine, pictures drawn again | "The glow trap" in `references/modelling.md` |
| Three scenes rendered far slower than the car | One small bending cape pushed the whole scene onto the slow ray walk | One ray structure per shutter slot for bending meshes | Read the log line `hardware ray queries on` for every scene |
| The faster version lost a robe behind a neck | Structures built in the wrong order | Order fixed | Old and new picture compared after every engine change |
| A punch was heard before it was seen, a helmet clacked without a cause | Sounds placed from the plan, not from the final pictures | Moved to the picture of the contact, or removed | Go through all sounds again after the last picture change |
| Nearly every tutorial scene opened on the same enlarged car | The first shot used the film's time instead of the scene's time, so it stood at zero | Time taken from the scene, 2,184 pictures drawn again | Look at the first, middle and last picture of **every** scene |
| The narrator named a tool for something it had not made | Script written before the music changed | The words cut out of the recording | Write out the finished sound with speech recognition and compare it with the facts |
| Loudness fine, but the MP3 encoder crashed | Floating point input | 16 bit input with light dither | none, noted here |
| Half empty upright shots | The automatic frame followed bright detail, not the person | Centre set by hand for 21 of 106 shots | Sheet of the **finished** upright file, not only of the plan |
| Upright frame came too late after a burn | The slow glide of the transition pulled the frame back | Frame jumps or glides within 7 pictures | Same sheet, every second picture of long transitions |
| `cutcheck.py` squeezed upright films and assumed 30 pictures a second | Written for one format | Reads size and rate from the file | Tested on an upright and a wide file |
| A clean-up list held 1,019 pictures that existed nowhere else | Folder judged by its name ("prev") | Taken off the list before anything was deleted | Before deleting: which finished film still needs this, and is there another copy? |

Not verified: the mixes by ear, the upright cut in motion, any card other than the RTX 5070 Laptop.

## Entry to copy

```markdown
## YYYY-MM-DD: film

| Fault | Cause | Fix | Check now |
|---|---|---|---|
| | | | |

Not verified:
Changed in the skill:
```

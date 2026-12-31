# Cut and sound

## The song comes first

Use a real song that you may use. AI music from a prompt repeated itself in our film and the cuts never felt right; we replaced it. Free libraries exist, each with its own rules. Read the licence page before you download: who may use it, on which sites, what credit it needs, and whether you may change it. Keep the credit line with the film. Never put a song file into a public repository.

```bash
python scripts/song.py song.mp3              # tempo guesses per 12 seconds
python scripts/song.py song.mp3 130 44.44    # bars at 130 BPM; a bar starts at 44.44 s
```

The list shows loudness and drums per bar. Put the loudest scene on the drop. A quiet break is good for one slow, big picture, but not for long: we cut four bars out of a break of seven.

A song can change tempo in the middle. The first column shows it.

## The cut

A shot list is a Python file:

```python
BPF = 10                       # output pictures per beat: 30 a second at 180 BPM
SHOTS = [
  (0, 'race', 0, 40, {'punch': .1}),                       # beat 0: frames 0 to 40 of folder "race"
  (4, 'race', 60, 20, {'ease': 'ramp'}),                   # backwards: the first number is larger
  (6, 'duel', 10, 80, {'t': ('ash', 4), 'hit': [(1, 1)]}), # burn into this shot, impact picture on beat 7
  (12, (2, 3, 'TITLE', 330, .5)),                          # last line: the end, then titles
]
```

```bash
python scripts/edit.py mycut FRAMES OUT --sheet 20 11    # contact sheet
CLEAN=1 python scripts/edit.py mycut FRAMES OUT          # all pictures, no titles
```

Transitions: `ash` burns the old picture away, `slash` cuts it in two, `smash` breaks it like glass, `cards` throws the last pictures out, `ring` turns one round thing into another, `melt`, `whip`. Use a big one only where the story changes. Between them, hard cuts.

Reverse motion works best as one short pull back right before the same hit lands again.

## Move a cut to another song

A bar grid alone is not enough: drums do not sit on every beat. `retime.py` listens for the strength of each drum hit and moves every cut and every impact to the best one near it. It keeps the order and avoids very short shots.

```bash
python scripts/retime.py plan      # plan.py: see the top of the script
```

It prints the drum strength at your cuts and at random moments. In our film: 2.9 against 1.8. If the two numbers are close, the cut does not follow the song.

It also writes a map from old beat to new second. Send every sound effect through that map, so effects stay on their pictures.

## Sound effects

- Only sounds with a visible cause. No whoosh on text or cuts.
- Put the loudest moment of a sound on the picture of the contact (`Mix.hit`).
- The same file at most twice in ten seconds. `Mix.check()` tests it.
- Machines need many small sounds: servo, bolt, plate, piston. One big "robot sound" is not enough.
- Backwards pictures need no backwards sound.
- The song stays on top. Effects are felt more than heard.

## Upright version for phones

```bash
python scripts/edit.py mycut FRAMES OUT --cuts > work/cuts.txt    # exact cuts, if you have the edit list
python scripts/vertical.py track film.mp4 work                    # guesses the frame for every shot
python scripts/vertical.py make film.mp4 work upright.mp4
```

Make the folder `work` first. The guess follows detail, warm colour and movement, so it often misses a dark figure or picks one of two people. Look at the sheets, correct `keys.json`, run `track` again. In our edit 21 of 106 shots needed a hand. Follow **one** fighter through a shot and switch only at a cut or a big hit.

It is an enlarged crop: a little softer than the wide film. Say so when you hand it over.

## A narrator

Write the words last, when pictures and music are final. Every claim must be true for the finished film. Then turn the finished sound back into text and compare it with the script and with what really happened.

## Finish

`python scripts/cutcheck.py film.mp4 1 out` reads the finished file and prints frozen, nearly still and dark parts, and draws sheets. Then a person or a model that can hear listens to all of it.

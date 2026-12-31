# Getting better, not only different

A model that judges its own pictures approves them too early. These rules come from real rounds that went wrong.

## One round

1. Render the test picture or the short clip.
2. Look at it at full size and write the five worst things, before touching code.
3. Change **one** thing: the worst one.
4. Render the same view again and put both next to each other.
5. Decide: `python scripts/loop.py log.json hero 7.5 "wider rear, bevels 3 mm"` answers KEEP, REVERT, PASS or CHANGE METHOD. Obey it.

If a drawing exists, `python scripts/compare.py drawing.png render.png out` gives overlap, outline error by height and colour error. A number never replaces looking.

**CHANGE METHOD** comes after three rounds without a real gain, or eight rounds in all. Stop patching, write down the cause, choose another way to build it. We spent hours patching generated character shells that tore in every new pose. A clean skeleton and separate sheets for each garment worked on the first day.

## Fixed order for a character

Skeleton, movement, body, clothes, surface, acting. A stage starts only when the one before it passed. The test for movement: walk, reach up, reach forward, fist, turn the head, squat. This order holds in Blender as well.

## The outside reviewer

Use a second model, or a person. The builder never passes its own work.

Make a folder `review/` with two files: `READY.md` (only the builder writes) and `NOTES.md` (only the reviewer writes). Copy `templates/reviewer-prompt.md` into the second model. The builder reads the notes every few minutes, answers each number, and the reviewer closes it. Pick a reviewer that can listen if yours cannot.

A note has a number, a file, a time, a level (must fix, should fix, idea), what is wrong and what it should be. When one is fixed, the answer names the cause, not only "fixed".

## Every fault becomes a check

When a fault gets through, add a test that would have found it. Ours:

| Fault that got through | Check that came from it |
|---|---|
| Frozen pictures in a cut | `cutcheck.py`, line "identical pictures" |
| A sound without a cause, the same sound again and again | `Mix.check()` |
| Cuts beside the beat | drum strength at cuts against random moments, printed by `retime.py` |
| Old pictures left in the edit after a fix | `stale.py` |

## Keep the best version

Copy the approved version before each change. Compare with it, not with your memory. If a change breaks something elsewhere, go back and make the change smaller.

## Tell the truth in the log

The log is `LOG.md`, next to `SKILL.md`. Read its open list before a film and add to it after. A lesson counts as learned when a guide, a script or a check changed because of it.

Write what failed as well. Write what nobody has checked. "It builds" is not "I looked at it", and "I looked at three frames" is not "I watched it".

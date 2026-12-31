# Modelling as code

What worked in the five example films, and where to read it. Paths are inside `src/examples/flagship/`.

## Before the first vertex

- Work in metres. 1.0 is one metre. Lights, lens and shading distances all depend on it.
- Write down the silhouette first: length, height, widest point, where the light should break. If the black shape alone is not good, detail will not save it.
- Give every part its own frame: a wheel turns about its own axis, an armour plate hangs from its upper edge. Build it lying at the origin, place it later.
- Decide what moves before you join anything. A part that moves is its own mesh.

## Pick the method by the kind of form

| Form | Method | Read |
|---|---|---|
| Car body, helmet, boat | **Section curves.** 14 cross sections with 7 points each per half, joined to a quad cage, creased along the shoulder line, subdivided | `race/car.blood`: `body_stations`, `body_cage` |
| Vents, lamps, intakes | **Press them in.** Mark a four-cornered pocket and push the panel inwards with a soft wall, then line the floor | `race/car.blood`: `Pocket`, `press` |
| Shut lines, seams, trim | **Cast onto the surface.** Shoot a path of points at the shell and lay a thin dark ribbon where it lands | `race/car.blood`: `cast`, `seam`, `bead` |
| Wheels, pistons, lamps, bottles | **Turn a profile** (`Mesh3D.lathe_profile`) and add bolts, holes and letters on top | `race/car.blood`: `rim`, `tyre`, `brake` |
| Machine frames, buildings, tools | **Bevelled boxes and tubes** (`push_beveled_box`, `push_tube`), many of them, in sensible places | `race/engine.blood`, `night/harbour.blood` |
| Robot body | **Muscle forms.** Rings with swellings along a bone, cut into thin panels with chamfers, a dark ringed machine underneath showing in the gaps | `night/body.blood` |
| Layered armour | **Rows of small scales**, each row its own strip, laced to the next, over cloth | `duel/armour.blood` |
| Rock, creatures, anything grown | **Distance fields** (`sdf_mesh_field`): capsules between bones melted together, then cut by cracks or scales | `fever/beasts.blood`: `giant_part`, `plates3` |
| Long bodies | **A spine and repeated rings.** The head flies a path, every ring follows the same path later | `fever/beasts.blood`: `spine`, `scale_ring` |
| Capes, flags, robes | **Real cloth simulation**, pinned to the posed body, run once when the film starts, then replayed at any time | `duel/cloak.blood`, `night/cape.blood` |

Do not use one method for everything. A car made of boxes looks like a toy, and so does a gearbox made of clay.

## Why it looks like a toy, in order of how often it was the reason

1. **Sharp edges.** Real edges catch a thin line of light. Bevel every edge: 2 to 5 mm on a car panel, 0.5 mm on a small tool, 2 to 3 steps.
2. **No joins.** Real things are made of pieces. Add gaps, bolts, seams, lips, brackets. Put them where a builder would need them.
3. **One surface everywhere.** Break it up: brushed steel next to rubber next to dull casting. Change roughness inside one part as well.
4. **Smooth where the eye expects structure.** Tyres need tread and side letters. Brake discs need holes. A dashboard needs vents and a screen.
5. **Nothing around it.** Window frames, shopfronts, cables, bins, puddles, a van at the kerb. See `race/street.blood`.
6. **Flat light.** See below.

## Inside and behind

Model what a camera will see through glass or when parts open: seats, wheel, roll hoop, the driver's hands. When a thing comes apart, move the outer parts first, along their real axis, and bring the inner parts home first. Then nothing has to pass through anything. `race/main.blood` holds that timing, `race/engine.blood` the moving engine: pistons on a slider crank, cams at half speed, gears whose teeth meet.

## Surfaces

- Car paint: a dark tinted metal with flake, under hard clear lacquer. Metallic 1.0, roughness 0.30, clearcoat 1.0, coat roughness 0.010, `grain: .Enamel`. A plain coloured gloss looks like plastic.
- Wet ground: a dark rough stone plus thin flat water with its own low roughness. Rain rings only where water lies.
- Skin of stone: place the texture from three sides per triangle, or it smears.
- Scratches, dust, water beads: small, uneven, more of them at edges and low down.

**The glow trap.** Any `emission` above zero on a material replaces its normal shading. A mane, a hot blade edge or a lamp shell with a "little glow" turns into a flat black or flat bright strip. Use separate meshes: one that glows, one that is lit. This cost us 134 pictures of a dragon with a black mane.

## Light

- Start with one big soft light that shapes the hero from the side or behind. Add a weak fill. Then stop and look.
- Shiny things show their surroundings, not your lamp. Give a car long soft strips and dark gaps to reflect. A strip that travels along the body draws its shape.
- Leave part of the picture dark. Let practical lamps (windows, headlights, lanterns, sparks) explain the light.
- Thin haze separates near from far.
- For every shot: is the hero the brightest or the clearest thing in it?

## Camera

- `Camera3D.photograph(eye, target, focus, sensor_height, focal, stop)`. Long lenses (70 to 120 mm) make a car heavy. Wide lenses close to the ground (18 to 28 mm) make it fast.
- Never put two similar framings after each other.
- Check that the lens is not inside a wall, a wheel or smoke.

## Traps of the Blood language

- `f120` is frame 120. A bare `120` means milliseconds.
- Annotate empty lists: `let points: Vec<bloodshot.V3> = []`.
- Write `1.0f32` when the type is not clear from the line.
- In a struct update, `..base` comes last.
- Read the first compiler error only. The others often follow from it.

## Hero check before you go on

Render four sides, one close-up, and one picture in the final light. Then answer in writing: Which five things would a car designer, armourer or engineer laugh at? Fix those five. Then build the world.

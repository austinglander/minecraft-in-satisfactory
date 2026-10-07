# R01: crouch, slide, skin; Phase 3b re-check

**Build:** Minecraft mod from 2026-10-05 (crouch fix, slide, skin); Satisfactory mod already installed
(Phase 3b: glow, lights, noon, signs, pathfinding).
**Install:** nothing. The Minecraft changes apply the next time it starts.
**Start:** Satisfactory as usual (`tools\launch_satisfactory.bat`), then `fabric\gradlew runClient`.
F8 into Minecraft mode, Creative.
**Config:** `fabric\run\config\satiscraftory.properties`. Changes apply within ~2 s while playing.

---

## Crouch and slide

### R01.1 Crouch-walk on Satisfactory ground
Stand on Satisfactory terrain, hold crouch, walk around. Repeat on a foundation.
**Expected:** you move at sneak speed (slow), in every direction. Before: frozen.

Result: PASS
Notes:

### R01.2 Crouch at a foundation edge
On a raised foundation (or a cliff), crouch-walk slowly toward the edge.
**Expected:** you stop at the edge instead of falling, the same as on Minecraft blocks. Placing a Minecraft
block and crouching at its edge still stops you too.

Result: FAIL
Notes: Crouching on the edge of a minecraft block stops me, but crouching on the edge of a cliff still does not work.

### R01.3 Slide on flat ground
Sprint on a flat foundation floor, then press and hold crouch.
**Expected:** a burst of speed (about 11 m/s, faster than sprint) that fades out over ~1.5–2 s on the flat,
then a normal sneak. Steve is in the crouch pose (check in third person). Letting go of crouch mid-slide
ends it at once.

Result: PASS
Notes:

### R01.4 Crouch while walking (no sprint)
Walk (no sprint), then crouch.
**Expected:** no slide; just a sneak.

Result: PASS
Notes:

### R01.5 Steering a slide
Slide, and hold A or D (or turn the mouse while holding W) during it.
**Expected:** the slide bends gently toward that direction; it doesn't turn sharply.

Result:
Notes:

### R01.6 Slide-jump chain
Slide, jump during it, keep crouch held while in the air, land, jump again right away, and so on.
**Expected:** speed carries through the jumps; each landing keeps sliding at about the speed you had.
Faster to cover distance than plain sprinting.

Result: PASS
Notes:

### R01.7 Slopes
Slide down a terrain slope or ramp, then try sliding up one.
**Expected:** downhill the slide keeps or gains speed (long slides on long slopes); uphill it dies quickly.

Result: PASS
Notes:

### R01.8 Sliding off an edge and into walls
Slide off a foundation edge; slide straight into a wall; slide along a wall at an angle.
**Expected:** a slide goes off the edge (no stop); head-on into a wall it stops; at an angle it scrapes along.
No getting stuck, no teleporting back.

Result: PASS
Notes:

### R01.9 Feel
Overall, how does the slide feel compared with Satisfactory's? Tune it live by editing these in the config:
`slideSpeed` (start speed, m/s; 0 = off), `slideDecay` (fraction kept per second; higher = longer slides),
`slideSlope` (how much slopes matter).
**Expected:** your judgement. If you change values, note the ones you like best.

Result: PASS
Notes: Feels pretty good

## Skin

### R01.10 Skin in third person
Press your perspective key (mouse 5) to see Steve.
**Expected:** he wears TreesOne's skin, and so does the first-person hand.

Result: PASS
Notes:

### R01.11 Changing the skin live
While playing, set `skin=` to another username (e.g. `Notch`) and save. Then try an empty `skin=`.
**Expected:** within a few seconds the skin changes; empty gives Minecraft's default skin.

Result: SKIP
Notes:

## Phase 3b re-check (lighting, signs, time, mobs)

### R01.12 Glowstone and torches
Place glowstone and a few torches on Satisfactory ground, in daylight and in a shaded spot.
**Expected:** glowstone itself looks bright (not black); light around it is soft, with no blinding halo.
Torches light nearby blocks and ground warmly.

Result: FAIL
Notes: Light on the block now looks too harsh, and light around the block is still not quite smooth.

### R01.13 Block brightness
Build a few blocks (stone, planks, grass) next to Satisfactory buildings.
**Expected:** blocks are lit like the world around them, not glowing too bright; sides facing away from
the sun are darker. If shading looks uneven or wrong, a screenshot would help a lot.

Result: FAIL
Notes: Blocks look ok on their sunlit side, but way to dark on the other side. My guess would be that satisfactory lighting should just have less of an impact

### R01.14 No night or rain from Minecraft
Run `/time set night` and `/weather rain` in Minecraft chat.
**Expected:** within ~1 s it's back to clear noon on the Minecraft side; Satisfactory's lighting isn't
changed by it at all.

Result: SKIP
Notes:

### R01.15 Signs and banners on Satisfactory surfaces
Place a standing sign and a banner on a foundation and on terrain; a wall sign and a wall banner on a
Satisfactory wall.
**Expected:** all four place and stay. (Sign text not showing is known; it's on the backlog.)

Result: PASS
Notes:

### R01.16 Mobs walking on Satisfactory ground
Spawn a few animals (cow, pig) and a zombie on terrain/foundations near you; walk away a bit.
**Expected:** they wander and follow (the zombie chases you) over Satisfactory ground instead of standing
still. Note anything odd, like walking through walls or getting stuck on edges.

Result: PARTIAL
Notes: Enemies can move over satisfactory terrain if they have a target like the player, but they will not wander around.

---

## Questions

**Q1. Item pickup.** Last time you said picking up dropped items was inconsistent. Which items, where
were they lying (terrain, foundation, Minecraft blocks), and what happened: do they sink into the ground,
vanish, or stay just out of reach?

Answer: Items properly float above the ground, but they are just inconsistent about being picked up on any type of surface. Sometimes I drop an item and can pick it up immediately. Others I have to walk away and come back

**Q2. D13 slide design.** OK as described in R01.3–R01.8 (and DESIGN.md D13), or change anything?

Answer:

## Anything else


## Outcome

Written by Claude, 2026-10-07.

- **Passed:** R01.1, .3, .4, .6, .7, .8, .9 (slide "feels pretty good"), .10, .15.
- **R01.2 FAIL (cliff edges):** the edge check counted any surface within a step below as ground, so on a
  steep cliff face, each small sneak step found ground just below and the player crept down. Now only
  walkable triangles (≤ ~45°) count. Re-test: R02.1.
- **R01.12 / R01.13 FAIL (glowstone harsh, dark sides black):** retuned in the Satisfactory ini (no rebuild):
  BlockAlbedo 0.6 → 0.45, BlockAmbient 0 → 0.3, BlockGlow 1 → 0.5, BlockLightBrightness 2 → 1.2.
  Re-test: R02.4–R02.6.
- **R01.16 PARTIAL (mobs don't wander):** wandering picks random spots and keeps only those with a solid
  block below; Satisfactory ground is air to Minecraft, so all were rejected. Now Satisfactory ground
  counts (WanderMixin, GoalSolidMixin). Re-test: R02.7.
- **Q1 item pickup:** reproduced with the fake host and found: on the integrated server, the player had no
  Satisfactory ground (the triangle collider ran only on the client), so during every server tick it
  fell ~4 blocks before being put back; pickup is checked mid-tick, from the fallen position. This also
  explains the player's server-side fall damage (health 5.5 in the test world). Fixed: the server's copy
  of the player now uses the same triangle collider. Fake host: item at the feet picked up at once; 5/5
  diamonds picked up on a walk (was 0/5). Re-test: R02.2–R02.3.
- **R01.5 (steering)** had no result; **R01.11, R01.14** skipped. Moved to R02 as optional cases.
- **Q2 (D13 slide)** unanswered; given R01.9, D13 will be marked approved unless the owner objects (R02 Q1).

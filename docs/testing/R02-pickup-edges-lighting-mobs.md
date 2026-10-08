# R02: item pickup, cliff edges, block lighting, wandering mobs

**Build:** Minecraft mod from 2026-10-07. Satisfactory mod unchanged; its lighting ini was retuned.
**Install:** nothing. Minecraft changes apply the next time it starts; the ini is read each time you F8
into Minecraft mode.
**Start:** Satisfactory (`tools\launch_satisfactory.bat`), then `fabric\gradlew runClient`. F8, Creative.
**Lighting ini:** `%LOCALAPPDATA%\FactoryGame\Saved\SatisCraftory.ini`. Edit, save, then F8 out and back in
to see the change. The old values are in R01's Outcome if you want to go back.

---

## Edges and item pickup (was R01.2, Q1)

### R02.1 Cliff edges (was R01.2)
Crouch-walk slowly toward the edge of a terrain cliff, then toward the edge of a raised foundation; also
crouch-walk onto a gentle slope.
**Expected:** you stop at the cliff and foundation edges, but can still crouch-walk down gentle slopes and
ramps.

Result: FAIL
Notes: Works sometimes, but is very finnicky. I would rather have this feature removed for now and notes as something to revisit later.

### R02.2 Picking up dropped items
Drop items (Q) on terrain, on a foundation, and on Minecraft blocks; walk over them, and also stand on
them.
**Expected:** each is picked up as soon as it can be (a dropped item can't be picked up for its first ~2 s,
as in Minecraft), every time, without walking away and back.

Result: PASS
Notes:

### R02.3 Items from broken blocks
In Survival (`/gamemode survival`), break a few blocks placed on Satisfactory ground; walk to the drops.
Also jump off something ~4 blocks high.
**Expected:** drops are picked up at once. A fall does as much damage as in Minecraft, and standing still
does none. Then `/gamemode creative`.

Result: PASS
Notes: Fall damage needs to be scaled to satisfactory levels. We should only take fall damage at distances that the pioneer would.

## Block lighting (was R01.12, R01.13)

### R02.4 Shadowed sides of blocks
Build blocks next to a Satisfactory building, and look at the sides facing away from the sun.
**Expected:** darker than the sunlit side, but not black: textures readable. The sunlit side should look
about as before.
To tune: `BlockAmbient` (higher = brighter shadowed sides), `BlockAlbedo` (lower = less sun/shadow
contrast). Note the values you like.

Result: PASS
Notes: 

### R02.5 Glowstone and torches
Place glowstone and torches in daylight and in a shaded spot.
**Expected:** glowstone bright but not washed out; light on nearby blocks and ground soft, not harsh.
To tune: `BlockGlow` (the glowing block itself), `BlockLightBrightness` (light it casts).
If the light around it still looks "not smooth", a screenshot of a torch or glowstone on a shaded
foundation would help: name it `R02.5.png`.

Result: PASS
Notes:

### R02.6 Blocks at night
At night in Satisfactory (or in a dark cave/building), look at your blocks.
**Expected:** dim, not glowing. (BlockAmbient is what makes blocks visible without light; too high and they
glow at night.)

Result: SKIP
Notes:

## Mobs (was R01.16)

### R02.7 Mobs wander
Spawn cows, pigs and sheep on terrain and on a foundation; watch them for a minute without going near.
**Expected:** they wander about on Satisfactory ground, as they would on grass. Note any walking off
foundation edges, into walls, or getting stuck.

Result: PASS
Notes:

## Optional (from R01)

### R02.8 Steering a slide (was R01.5)
Slide and hold A or D (or turn while holding W).
**Expected:** the slide bends gently toward that direction.

Result: PASS
Notes:

### R02.9 Changing the skin live (was R01.11)
While playing, set `skin=Notch` in `fabric\run\config\satiscraftory.properties`; then an empty `skin=`; then
back to `skin=TreesOne`.
**Expected:** each change shows within a few seconds; empty gives Minecraft's default skin.

Result: PASS
Notes:

### R02.10 No night or rain from Minecraft (was R01.14)
`/time set night`, `/weather rain` in Minecraft chat.
**Expected:** Minecraft is back to clear noon within ~1 s; Satisfactory's lighting doesn't change.

Result: PASS
Notes: Make a note for later that undead mobs will need to not burn in satisfactory night

---

## Questions

**Q1. D13 slide.** I'll mark the slide design (DESIGN.md D13) approved as it is, given R01.9. Object here
if you want anything changed.

Answer:

## Anything else


## Outcome

Written by Claude, 2026-10-07.

- **Passed:** R02.2 and R02.3 (item pickup), R02.4 and R02.5 (lighting; the R02 ini values stay), R02.7
  (wandering), R02.8–R02.10.
- **R02.1 (cliff edges):** "finicky; remove for now". Crouch no longer stops at edges near Satisfactory
  geometry (nothing there counts as a drop, so no freeze either); Minecraft blocks keep vanilla edge-stopping.
  Real edge detection on triangle ground → backlog (DESIGN §14b).
- **R02.3 note (fall damage):** should only happen at heights that would hurt the pioneer. The pioneer's
  damage comes from a curve in game data (`AFGCharacterBase::mFallDamageCurve`, landing speed → damage;
  stilts override it). Proposal sent to the owner: the Satisfactory mod sends that curve, and Minecraft applies
  it (÷5, D5) instead of vanilla's. Needs a protocol change and a Satisfactory rebuild.
- **R02.10 note:** undead mobs must not burn because Minecraft is held at noon; tie burning to Satisfactory's
  day and sky → backlog.
- **R02.6** skipped (blocks at night); carry to the next round that touches lighting.
- **Q1 (D13 slide):** no objection → D13 approved.
- Next: HostConfig defaults to the R02 ini values at the next Satisfactory rebuild.

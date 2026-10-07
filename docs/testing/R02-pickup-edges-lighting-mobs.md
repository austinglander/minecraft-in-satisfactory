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

Result:
Notes:

### R02.2 Picking up dropped items
Drop items (Q) on terrain, on a foundation, and on Minecraft blocks; walk over them, and also stand on
them.
**Expected:** each is picked up as soon as it can be (a dropped item can't be picked up for its first ~2 s,
as in Minecraft), every time, without walking away and back.

Result:
Notes:

### R02.3 Items from broken blocks
In Survival (`/gamemode survival`), break a few blocks placed on Satisfactory ground; walk to the drops.
Also jump off something ~4 blocks high.
**Expected:** drops are picked up at once. A fall does as much damage as in Minecraft, and standing still
does none. Then `/gamemode creative`.

Result:
Notes:

## Block lighting (was R01.12, R01.13)

### R02.4 Shadowed sides of blocks
Build blocks next to a Satisfactory building, and look at the sides facing away from the sun.
**Expected:** darker than the sunlit side, but not black: textures readable. The sunlit side should look
about as before.
To tune: `BlockAmbient` (higher = brighter shadowed sides), `BlockAlbedo` (lower = less sun/shadow
contrast). Note the values you like.

Result:
Notes:

### R02.5 Glowstone and torches
Place glowstone and torches in daylight and in a shaded spot.
**Expected:** glowstone bright but not washed out; light on nearby blocks and ground soft, not harsh.
To tune: `BlockGlow` (the glowing block itself), `BlockLightBrightness` (light it casts).
If the light around it still looks "not smooth", a screenshot of a torch or glowstone on a shaded
foundation would help: name it `R02.5.png`.

Result:
Notes:

### R02.6 Blocks at night
At night in Satisfactory (or in a dark cave/building), look at your blocks.
**Expected:** dim, not glowing. (BlockAmbient is what makes blocks visible without light; too high and they
glow at night.)

Result:
Notes:

## Mobs (was R01.16)

### R02.7 Mobs wander
Spawn cows, pigs and sheep on terrain and on a foundation; watch them for a minute without going near.
**Expected:** they wander about on Satisfactory ground, as they would on grass. Note any walking off
foundation edges, into walls, or getting stuck.

Result:
Notes:

## Optional (from R01)

### R02.8 Steering a slide (was R01.5)
Slide and hold A or D (or turn while holding W).
**Expected:** the slide bends gently toward that direction.

Result:
Notes:

### R02.9 Changing the skin live (was R01.11)
While playing, set `skin=Notch` in `fabric\run\config\satiscraftory.properties`; then an empty `skin=`; then
back to `skin=TreesOne`.
**Expected:** each change shows within a few seconds; empty gives Minecraft's default skin.

Result:
Notes:

### R02.10 No night or rain from Minecraft (was R01.14)
`/time set night`, `/weather rain` in Minecraft chat.
**Expected:** Minecraft is back to clear noon within ~1 s; Satisfactory's lighting doesn't change.

Result:
Notes:

---

## Questions

**Q1. D13 slide.** I'll mark the slide design (DESIGN.md D13) approved as it is, given R01.9. Object here
if you want anything changed.

Answer:

## Anything else


# R04: skate camera, Steve on a board, tricks

**Build:** Minecraft mod from 2026-10-07 (S3); **Satisfactory mod rebuilt and installed** (protocol v8: skate camera,
raw mouse while skating; lighting defaults = your R02 values). Both must be this build: an older Minecraft
side won't link to the new Satisfactory side (and vice versa).
**Install:** nothing more; it's in place.
**Start:** Satisfactory, then `fabric\gradlew runClient`, F8, Creative, skateboard in hand.

**Known gaps (not bugs):**
- No grind rails yet (S4).
- While skating, worn armor/elytra and your cape are hidden (they'd stay in the standing pose).
- Trick names are made from Skate 3's text IDs (e.g. "Flip Ollie"), not its real display names yet.

---

### R04.1 Skate camera
Step on and skate around, turning both ways.
**Expected:** the view switches to Skate 3's camera: behind and a little above the skater, following the board's
direction. Moving the mouse does **not** turn the camera while skating.

Result:
Notes:

### R04.2 Steve on a board
Look at Steve while you ride, push, turn and ollie. A screenshot would help (`R04.2.png`).
**Expected:** Steve stands sideways on a skateboard (dark grip tape, wooden edge, wheels); his legs and arms move
with the skater (push with one foot, crouch for an ollie); the board pops and tilts in an ollie. Nothing held in his
hands while skating.

Result:
Notes:

### R04.3 Flick-It with the mouse
While rolling, pull the mouse back (toward you) then push it forward quickly: an ollie. Then try diagonal flicks
(back, then forward-left or forward-right) for kickflips/heelflips, and sideways flicks.
**Expected:** the trick name and points show on the action bar (e.g. "Flip Ollie +10"). Tune
`skateMouseSensitivity` until flicks feel right; note the value.

Result:
Notes:

### R04.4 Grabs
Ollie or launch off a ramp, hold the left or right mouse button in the air.
**Expected:** a grab: Steve's hand goes to the board, and a grab trick name shows on landing.

Result:
Notes:

### R04.5 Stepping off
Press F while rolling, then look around.
**Expected:** you're on foot, facing about where the camera faced; the normal camera and mouse look are back.

Result:
Notes:

### R04.6 Minecraft blocks (was R03.9)
Skate over a few placed blocks, slabs, stairs and a small ramp of blocks, as in R03.9.
**Expected:** solid, no "skate error". If one does happen: "Skate 3 is reloading", and a few seconds later the
skateboard works again.

Result:
Notes:

### R04.7 Crashing and bailing (was R03.10)
Ride into a wall at speed; land an ollie badly or off a big drop.
**Expected:** Skate 3's response (a bail: Steve tumbles), then you can carry on or press F.

Result:
Notes:

### R04.8 Leaving Minecraft mode while skating (was R03.12)
While skating, press F8; then F8 again.
**Expected:** skating stops and the pioneer takes over normally; back in Minecraft mode you're on foot with the
usual camera.

Result:
Notes:

### R04.9 Nothing else changed
Outside skate mode: walk around, F5 (mouse 5), place blocks.
**Expected:** mouse look and the F5 camera work exactly as before; block lighting looks as you tuned it in R02.

Result:
Notes:

### R04.10 Skating in Survival (owner report: flicker, lag, "moved wrongly")
In Survival (`/gamemode survival`), skate for a minute over terrain, foundations, ramps and some placed blocks,
then step off and walk around.
**Expected:** Steve doesn't flicker, the game doesn't stutter, and Minecraft's log (`fabric\run\logs\latest.log`)
has no "moved wrongly" lines, during or after skating.
(The cause: Minecraft's server re-checked every skating move with its own collision, disagreed on slopes and
blocks, and pulled the player back about 68 m every tick; each pull rebuilt the skate world twice. Fixed: the
server takes a skater's moves as they are, and the world only follows the skater.)

Result:
Notes:

---

## Questions

**Q1.** Anything about the camera you'd want different (closer, higher, a choice of cameras)?

Answer:

## Anything else


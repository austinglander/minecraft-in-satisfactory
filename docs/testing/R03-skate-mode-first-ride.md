# R03: Skate 3 mode, first ride

**Build:** Minecraft mod from 2026-10-07 (skateboard item, Skate 3 simulation via `skate/`); R02 crouch-edge
removal. Satisfactory mod unchanged.
**Install:** nothing. The skate library is already built (`skate\target\release\satis_skate.dll`) and your
Skate 3 data is converted (`C:\SatisDev\skate3`). Minecraft changes apply the next time it starts.
**Start:** Satisfactory, then `fabric\gradlew runClient`. F8 into Minecraft mode, Creative. A big flat
foundation area and a hill nearby make good test ground.
**Config:** `fabric\run\config\satiscraftory.properties` now has `skateLibrary`, `skateData` and
`skateMouseSensitivity` (they are added automatically).

**Known gaps in this build (not bugs, coming in S3/S4):**
- Steve isn't posed as a skater yet, and there's no board under him: he glides along standing up.
- The camera still follows the mouse, so it swings when you flick for tricks. (S3 makes the camera Skate 3's
  own and needs a Satisfactory rebuild.)
- No grind rails yet.
- No fall damage while skating.

**Controls (D15, proposed):** W push, S brake/powerslide, A/D steer, mouse movement or arrow keys = Flick-It
(right stick), Space = ollie, left/right mouse button = left/right hand grab, F = step off.

---

## Getting on and off

### R03.1 The skateboard item
Open the creative inventory, Tools & Utilities tab.
**Expected:** a Skateboard is there with a small board icon. Put it in your hotbar.

Result: PASS
Notes:

### R03.2 First use loads Skate 3
Hold the skateboard and right-click.
**Expected:** "Loading Skate 3... (about 15 s the first time)", then about 15 s later "Skate 3 is ready". The
game keeps running normally meanwhile (no freeze).

Result: PASS
Notes:

### R03.3 Stepping on and off
Right-click again to step on, roll a little, then press F.
**Expected:** a "Skating: ..." message with the controls; you move like a skater. F stops skating
("Stepped off") and you walk normally again. F does not swap your off-hand item.

Result: PASS
Notes:

## Riding

### R03.4 Push, brake, steer
On flat foundations: tap or hold W to push, S to slow down, A/D to turn.
**Expected:** each push adds speed (top speed around 8–9 m/s on the flat); you keep rolling when you stop
pushing; S slows you down (a powerslide at speed); A/D carve smoothly.

Result: PASS
Notes:

### R03.5 Ollie with Space
While rolling, press Space.
**Expected:** an ollie: about 0.8 m up, landing and rolling on. Try ollieing onto a low step or off a
foundation edge.

Result: PASS
Notes:

### R03.6 Flick-It with the mouse
While rolling, pull the mouse back (toward you) then quickly push it forward: an ollie. Then try Skate 3's
other flicks: back then forward-left or forward-right (kickflip / heelflip), and so on. The arrow keys
work as a digital stick too.
**Expected:** tricks come out like in Skate 3. Tune `skateMouseSensitivity` (higher = smaller mouse
movements count) and note the value you like. (The camera swinging is the known gap above.)

Result: FAIL
Notes: Mouse still directly controls camera. Unclear if tricks are working.

### R03.7 Grabs
Ollie (or launch off a ramp) and hold the left or right mouse button in the air.
**Expected:** a grab. No blocks get broken or placed while skating.

Result: UNKNOWN
Notes: Without visuals, I can't tell if a grab happened.

### R03.8 Terrain, slopes and ramps
Skate down a hill, up a slope, onto and off foundations, over Satisfactory ramps.
**Expected:** you roll downhill faster, slow uphill, ride ramps and launch off their tops. Note anywhere you
fall through the ground, stick, or jitter.

Result: PASS
Notes:

### R03.9 Minecraft blocks
Place a few blocks (a stone floor, a step, a ramp of slabs or stairs) and skate on and over them.
**Expected:** they're solid to the skater like Satisfactory's ground.

Result: PARTIAL
Notes: Seems to work fine until this started printing: [01:28:47] [Render thread/INFO] (satiscraftory) SatisCraftory: skate world 47892 triangles, 0 rails around (-91.4050997893775, -18.636370213052807, 2558.84916090624) (69 ms)
[01:28:47] [Render thread/WARN] (satiscraftory) SatisCraftory: skate activate failed: Non-finite position before shared solve; reaction_body=8; body=BodySnapshot { state_flags: 4, rates: RetailBodyRates { orientation: RetailQuaternion { x: NaN, y: NaN, z: NaN, w: NaN }, basis: Basis3 { columns: [[NaN, NaN, NaN], [NaN, NaN, NaN], [NaN, NaN, NaN]] }, world_inverse_inertia: Basis3 { columns: [[NaN, NaN, NaN], [NaN, NaN, NaN], [NaN, NaN, NaN]] }, position: Vector3 { x: NaN, y: NaN, z: NaN }, linear_velocity: Vector3 { x: 0.0, y: 0.0, z: 0.0 }, angular_velocity: Vector3 { x: 0.0, y: 0.0, z: 0.0 }, force_acceleration: Vector3 { x: 0.0, y: 71.86666, z: 0.0 }, torque_acceleration: Vector3 { x: 0.0, y: 0.0, z: 0.0 }, kinetic_energy: 45.360474, cool_down: 0 }, inertia: RetailInertiaDynamics { inverse_tensor: Vector3 { x: 2333.4954, y: 2333.4954, z: 2469.136 }, inverse_mass: 999.99994, spherical: 0.00042854168, maximum_linear_velocity: 3.4028235e38, maximum_angular_velocity: 3.4028235e38, linear_drag: 0.0, angular_drag: 0.0 } }; com_frame=[[NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN], [0.5949002, 1.4636297, 0.8491609, 0.0]]; lifted_com_frame=[[NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN]]; animation_root=[[NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN], [NaN, NaN, NaN, NaN]]; biped_position=[0.0, 0.0, 0.0, 0.0]; biped_surface=State { surface_normal: [0.0, 1.0, 0.0, 0.0], source_normal: [0.0, 1.0, 0.0, 0.0], spring_normal: [0.0, 1.0, 0.0, 0.0], spring_delta: [0.0, 0.0, 0.0, 0.0], final_up: [0.0, 1.0, 0.0, 0.0], lean: [0.0, 0.0, 0.0, 0.0] }

### R03.10 Crashing and bailing
Ride into a wall at speed; land an ollie badly (or off a big drop).
**Expected:** Skate 3 behaviour (a bail or a stop). Note what you see, since bails aren't shown properly yet.
You can keep skating afterwards, or step off with F.

Result: SKIP
Notes: Will wait for more visual data

### R03.11 Long rides
Skate in one direction for a minute or so (across the map if you like).
**Expected:** the ground keeps coming (it is rebuilt around you every ~20 m), with no hitch when it does.

Result: PASS
Notes:

### R03.12 Leaving Minecraft mode while skating
While skating, press F8.
**Expected:** skating stops; the pioneer takes over as usual. Back in Minecraft mode you're on foot.

Result: SKIP
Notes: 

---

## Questions

**Q1. Controls (D15).** Keep the mapping above, or change anything (e.g. Space for push instead of ollie)?

Answer: Controls are good

**Q2. Feel.** Compared with Skate 3, what feels most off?

Answer: NA. I've never played skate 3

## Anything else


## Outcome

Written by Claude, 2026-10-07.

- **Passed:** R03.1–R03.5 (item, loading, on/off, push/brake/steer, Space ollie), R03.8 (terrain), R03.11 (long
  rides). Controls (D15) approved.
- **R03.6 / R03.7 (Flick-It, grabs): no way to tell without visuals.** Done in S3 (R04): Steve is posed from the
  skater with a board under him; Skate 3's own camera (the mouse no longer turns it); the mouse goes to the
  skater raw (protocol v8, Satisfactory rebuilt and installed); trick names and points on the action bar.
- **R03.9 (Minecraft blocks): the simulation hit NaN and then every step-on failed.** Two fixes: degenerate
  (zero-area) triangles are filtered out before they reach the skater (the likely source); and a failed
  simulation is now thrown away and reloaded (~6 s) instead of staying broken. Re-test: R04.6.
- **R03.10, R03.12** skipped → R04.

# R05: one-click launcher, smoother Minecraft frames

**Build:** Minecraft mod from 2026-10-07 (frame fixes, background skate-world builds); skate library rebuilt;
Satisfactory mod unchanged (protocol v8, already installed).
**Start:** double-click **`Play SatisCraftory.bat`** in the repository root (or `py -3.13 tools\satiscraftory.py play`).
It rebuilds the Minecraft mod only if its sources changed, starts Steam if needed, then Satisfactory, then
Minecraft in the background. No more two terminals.

**What changed for smoothness (why):** I profiled your real session (Java Flight Recorder, 20 s while you
skated). Minecraft ran at **33 fps** (frames 25 ms apart, 1 in 10 over 55 ms, worst 148 ms), and that is how
often Satisfactory got a new overlay, Steve pose and skate camera. Where the time went:
- **75%** of Minecraft's render thread was spent presenting frames to its own hidden window (`SDL_GL_SwapWindow`,
  vsync / Windows throttling a hidden window). That present is now skipped while the window is hidden; frames
  are paced by Satisfactory's, as before.
- **12%** re-copying animated block textures every frame though they only change once per game tick: now once
  per tick.
- **Skating:** the skate world was rebuilt on the render thread every ~20 m (40–100 ms hitches every 2–3 s at
  speed): now built on its own thread, and the render thread only spends ~1 ms gathering it.
Nothing was added that delays what you see (no interpolation buffer).

---

### R05.1 Starting
Double-click `Play SatisCraftory.bat` (with Satisfactory and Minecraft closed).
**Expected:** a console window; Steam (if it wasn't running) and Satisfactory start; "Minecraft is linked to
Satisfactory." appears; load your save and F8 as usual. Note how long until you can play.

Result:
Notes:

### R05.2 Minecraft's frame rate
While playing, the launcher window shows "Minecraft: NN fps" every 5 s. Note the values in Minecraft mode
walking, skating, and with the inventory open.
**Expected:** close to Satisfactory's own frame rate (it was 33 fps before). A screenshot of Satisfactory's FPS
(if you have it shown) next to the launcher's number would help.

Result: PASS
Notes:

### R05.3 Minecraft UI responsiveness
Open the inventory, chat, the pause menu (O); move items around.
**Expected:** noticeably less lag than before.

Result: PASS
Notes:

### R05.4 Steve's smoothness
F5 (mouse 5) while walking and running, then skate (third person is automatic).
**Expected:** Steve moves smoothly, no visible stepping; while skating, no hitch every couple of seconds, and no
vibrating when you move (owner report after R05 was written: Steve vibrated with any movement while skating; the
skate camera and Steve were placed on different clocks; the camera is now locked to Steve, protocol v9).

Result: PASS
Notes:

### R05.5 Closing
Try each:
1. Quit Satisfactory normally (its menu). **Expected:** Minecraft saves and closes by itself; the launcher
   window says so and closes.
2. Start again; press **Q** in the launcher window. **Expected:** Satisfactory closes as if you clicked its X
   (so save first), Minecraft follows.
3. Start again; press **M** in the launcher window. **Expected:** Minecraft restarts and links again; Satisfactory
   keeps running (F8 out first).

Result: PASS
Notes:

### R05.6 Everything else still works
Overlay, hand and HUD, blocks, skating (camera, tricks), Survival skating (R04.10).
**Expected:** as in R04.

Result: pass
Notes:

---

## Questions

**Q1.** Does the launcher do what you wanted, or would you like it different (e.g. a window instead of a
console, not starting Steam, closing Satisfactory without asking you to save)?

Answer:

## Anything else


## Outcome

Written by Claude, 2026-10-08.

- **All passed:** launcher (start, Q, M, closing via Satisfactory), Minecraft frame rate, UI responsiveness, Steve's
  smoothness, everything else. Q1 unanswered → launcher kept as it is.
- **Found during R05 and fixed before it closed:** Steve vibrating while skating (camera and Steve on different
  clocks; camera locked to Steve, protocol v9), then the world jittering while skating (tick positions published
  before skate mode moved the player).
- **From the session log** (R04 wasn't filled in; R05.6 covered it): 12 rides, no skate errors; tricks seen: ollies,
  nollies, kickflip, heelflips, late flips/shuvit, underflip, nose manual, boneless, **nose grab**; one ride ended
  by F8 (R04.8 works). But **54 "moved wrongly"** remained, all in Survival right after skating, while walking: the
  server's re-check of normal moves also disagreed now and then. Fixed: while linked to Satisfactory, the
  integrated server takes the client's move packets as made (PlayerMoveTrustMixin, replacing SkateMoveMixin);
  the server's own moves still collide. Fake host: pickup 5/5, Survival skating 0 warnings.
- **Not yet confirmed** from R04: Minecraft blocks under the board (R04.6), bails (R04.7). Carried to R06.

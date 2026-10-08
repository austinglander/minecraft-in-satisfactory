# SatisCraftory — Design Doc

> Play Satisfactory as a Minecraft player: real Minecraft movement physics, inventory, HUD, block placing
> and block breaking, and Minecraft combat, inside the real Satisfactory world, fighting Satisfactory's
> creatures.

Status: **v0.2 · 2026-10-04 · decisions in §14 approved**

Modelled on SkyCraft (`SkyCraft/docs/DESIGN.md`, MIT). Where this doc says "as SkyCraft", the SkyCraft
design and code apply with only naming/coordinate changes.

---

## 1. Core principle

**Neither game is rewritten.** Minecraft runs its own game logic: movement and collision resolution,
combat math, inventory, crafting, block logic, item/hand rendering. Satisfactory runs its world: terrain,
buildings, factories, creatures, saves.

The two mods only **translate**:

- Satisfactory tells Minecraft *what the world is shaped like* and *where the creatures are*.
- Minecraft tells Satisfactory *where the player is*, *what the player hit*, and *what to draw*.

If we find ourselves re-implementing a Minecraft mechanic in C++ or a Satisfactory mechanic in Java, the
design has gone wrong.

**Satisfactory draws everything.** Minecraft runs hidden in the background (no window, no sound).

## 2. Target environment

| Thing | Value | Notes |
|---|---|---|
| Satisfactory | **1.2.4.0**, CL **502094**, Steam public branch | UE **5.6.1** (Coffee Stain fork). Ships PDBs |
| Mod loader | **SML** (Satisfactory Mod Loader), `dev` branch | `dev` has headers for CL502094; last tagged release 3.12.0 targets CL491125 |
| SML toolchain | CSS UE 5.6.1 editor fork, VS 2022 + MSVC v14.38, Wwise (version per SML docs at install time) | Engine fork is private: needs Epic↔GitHub account link. ~30+ GB |
| Minecraft | **26.3 + Fabric** (latest release, 2026-09-15) | Same as SkyCraft; unobfuscated, Mixins use Mojang names |
| Java | 25 | Installed |
| Hardware (dev) | RTX 2080, 32 GB RAM | Both games at once must be measured early (§15) |

## 3. Components

```
┌───────────── FactoryGameSteam.exe (Satisfactory) ─────────────┐      ┌────────── javaw.exe (Minecraft 26.3) ──────────┐
│  SatisCraftory  (SML C++ mod, UE plugin)                       │      │  satiscraftory (Fabric mod)                     │
│                                                                │      │                                                 │
│  CollisionExporter ─ Chaos geometry near player ───────────────┼────▶ │  collision injected into MC collision queries   │
│  CreatureMirror    ─ nearby creatures (pos, box, hp) ──────────┼────▶ │  invisible hittable proxy entities              │
│  InputBridge       ─ raw keyboard/mouse (Slate preprocessor) ──┼────▶ │  MC keyboard/mouse handlers                     │
│  HurtBridge        ─ "creature/hazard hurt player for X" ──────┼────▶ │  player.hurt(satiscraftory:* damage types)      │
│                                                                │      │                                                 │
│  PlayerPuppet      ◀─ player pos / look / pose ────────────────┼───── │  real MC LocalPlayer physics                    │
│  CameraDriver      ◀─ camera pose + FOV ───────────────────────┼───── │  MC camera                                      │
│  DamageApplier     ◀─ "you hit creature 17 for X" ─────────────┼───── │  proxy hurt hook                                │
│  BlockRenderer     ◀─ block section meshes + atlas ────────────┼───── │  MC's own block mesher (as SkyCraft)            │
│  EntityRenderer    ◀─ items, arrows, particles, avatar ────────┼───── │  MC's entity renderers (as SkyCraft)            │
│  OverlayHUD        ◀─ hand + GUI pixels (CPU) ─────────────────┼───── │  offscreen hand/GUI render                      │
└────────────────────────────────────────────────────────────────┘      └─────────────────────────────────────────────────┘
                              shared memory (Local\SatisCraftory_v1), same layout style as SkyCraft
```

## 4. Coordinate mapping

UE is Z-up, left-handed, centimetres. Minecraft is Y-up, right-handed, blocks. **1 block = 100 UE units
= 1 m** (proposed, D1). Swapping the Y and Z axes converts handedness, so no sign flip is needed:

```
mc.x     = ue.x / 100
mc.y     = ue.z / 100
mc.z     = ue.y / 100
mc.yaw   = ue.yaw - 90        (derived; pinned down with a unit test in Phase 0)
mc.pitch = -ue.pitch
```

- Nice fits at this scale: a foundation (800×800 cm) is exactly 8×8 blocks; foundation heights of
  1/2/4 m are 1/2/4 blocks; a wall is 4 blocks tall. The pioneer (~1.8 m) matches Steve (1.8 blocks).
- **Range:** the map is roughly ±4,000 blocks horizontally, which is fine. Vertically we use a custom
  `dimension_type` with an extended range, as SkyCraft does (min_y −2032, height 4064).
- **One worldspace:** Satisfactory has a single persistent map, so there is one MC mirror dimension.
  There are no interior cells and no load doors, which is simpler than SkyCraft.
- **UE world origin rebasing:** Satisfactory doesn't use it as far as we know. Verify in Phase 0.

## 5. The mirror world (Minecraft side): as SkyCraft

- A void world (only player-placed blocks), mob spawning, weather and daylight cycles off; time of day
  is driven from Satisfactory's day/night cycle.
- The integrated server runs normally; collision injection lives in common code so server movement
  validation agrees with the client.

### 5.1 Collision: how Satisfactory's shape reaches MC physics

The MC side is reused from SkyCraft (`SkyCollision`, `TriCollider`, `BlockCollisionsMixin`). It accepts
both 1/8-block occupancy masks (`ColBlock`) and exact triangles (`ColTri`). MC's own collision, step-up,
gravity and sneak-edge logic run unchanged against them.

Satisfactory side (**CollisionExporter**):

| Stage | Method | Covers | Cost |
|---|---|---|---|
| A: MVP | Chaos line traces on a grid around the player (multi-hit columns for overhangs), amortized over frames | Terrain, most buildings | Cheap; misses thin geometry |
| B: final | Overlap query for components near the player, then read their Chaos implicit geometry (heightfield, trimesh, convex, box/sphere/capsule) into triangles on a worker thread | Everything, including mod content | Moderate. Much easier than SkyCraft's Havok decoding: UE exposes Chaos geometry types directly |

- **Lightweight buildables** (foundations, walls etc. have no per-building actor; they're instanced)
  still have physics bodies, so both stages should see them. **Phase 1 proves this first.**
- Collision changes when the factory changes (build, dismantle, doors, moving trains/vehicles). Stage B
  re-exports touched regions; moving vehicles are a later problem (§12).
- Steep-slope → wall rule as SkyCraft (a data decision, not a physics change).

### 5.2 Water

Satisfactory water volumes report as MC water inside them, so MC swimming applies (as SkyCraft's
`WaterGrid`).

## 6. The player

**Minecraft is authoritative for player position and physics.**

1. Each MC frame and tick, MC publishes `McState` (as SkyCraft: interpolated pose, raw 20 Hz ticks for
   Satisfactory-side interpolation, eye position, bob, FOV, camera mode).
2. **PlayerPuppet** keeps the pioneer (`AFGCharacterPlayer`) in the world as a puppet: its own movement
   is disabled and it's teleported to MC's position each frame. That keeps creature aggro, hazard
   volumes, radiation, and Satisfactory systems that look at the player working.
3. **CameraDriver** drives the view through a camera we control (a view-target override), converting
   MC's vertical FOV to UE's horizontal FOV. The pioneer's first-person arms/body are hidden.
4. **Mode toggle (D3): a fallback/debugging tool only.** A key swaps between *Minecraft mode* and plain
   *Pioneer mode*. Pioneer mode freezes MC input and hands the pioneer back; switching back teleports
   MC's player to the pioneer. Normal play never needs it: everything a pioneer can do is reachable
   from Minecraft mode (§6.1).

### 6.1 Pioneer tools in Minecraft mode

Satisfactory's player functions are exposed as **Minecraft items** (`satiscraftory:*`) that sit in the
MC hotbar. Selecting or using one hands the matching function to Satisfactory, which runs it with its
own code and UI (it isn't reimplemented in Java). While a Satisfactory tool or UI owns input, routing
switches to "Satisfactory UI" mode (§7); MC movement keeps running where the tool allows it.

| MC item | Satisfactory function | Notes |
|---|---|---|
| Build Gun | The pioneer's build gun: build menu, hologram placement, dismantle, customizer | The pioneer's control rotation and camera match MC's look and eye, so Satisfactory's own build-gun traces aim where the player looks |
| Pioneer Inventory | Satisfactory's inventory/equipment screen | |
| (G key) | Interact with machines, storage, HUB, Space Elevator, MAM, AWESOME Sink | Satisfactory's own interaction UIs |
| Map, Codex, To-do | Their Satisfactory screens | Could also be keys |
| Equipment (chainsaw, scanner, weapons, ...) | Equip and use the pioneer's equipment | Hand tools first. **Movement equipment** (jetpack, hover pack, blade runners, parachute, zipline) conflicts with MC physics being authoritative: open question, designed later |
| Hand-harvesting | Picking up items, foliage, slugs, ...: Satisfactory's pickup on the targeted actor | Through the interact/use arbitration (§7) |

Satisfactory items stay in Satisfactory's inventory. They aren't converted into MC items (no factory/
item exchange, per scope).

## 7. Input

- Satisfactory has OS focus. **InputBridge** reads raw input with a Slate `IInputProcessor` (sees
  everything before the game), swallows it from the game's Enhanced Input, and forwards it to MC as SDL
  scancodes over the input ring (as SkyCraft).
- The MC window is hidden but told it's focused (SkyCraft's window mixins).
- Routing modes as SkyCraft: gameplay → MC; MC screen open → MC with the cursor in the overlay;
  Satisfactory UI open (pause menu, machine/storage UI, map) → Satisfactory, MC frozen.
- Keys that still go to Satisfactory (D4): **Esc** (pause menu), an **interact** key for machines,
  storage and the HUB, and the **mode toggle** key.

## 8. Combat

### 8.1 Creatures inside Minecraft

For every Satisfactory creature (`AFGCreature`: hogs, spitters, stingers, ...) within ~64 blocks, the MC
server spawns an invisible, hittable proxy entity (as SkyCraft's actor proxies, including the GTA V
note's fixes: a hidden infinite invisibility effect, vulnerable but with damage cancelled in a mixin).

### 8.2 You hit a creature
Vanilla MC computes the damage on the proxy, then `HitActor{id, damage, knockback, flags, weapon}`.
**DamageApplier** calls Satisfactory's own damage path (`TakeDamage` with a FactoryGame damage type) so
hit reactions, aggro and death drops work. Knockback becomes an impulse/launch.

### 8.3 Something hurts you
Satisfactory damage to the pioneer (creature attacks, spit, gas, radiation, falling into the void,
etc.) is caught on the pioneer's health component, cancelled there, and sent as `Hurt{kind, amount,
source}`. MC applies it with custom damage types; armor, shields, totems and i-frames are vanilla MC.
**MC health is authoritative** (D5). MC death kills the pioneer so Satisfactory's death and respawn flow
runs; Satisfactory's health bar mirrors MC's as a fraction.

## 9. Rendering

Unlike SkyCraft, which wrote its own D3D11 renderer inside Skyrim, we spawn **real UE mesh components**.
That makes rendering independent of the graphics API (DX12/DX11/Vulkan) and gives blocks Satisfactory's
own lighting, shadows, fog and occlusion.

| Layer | Contents | How |
|---|---|---|
| **Blocks** | Placed blocks and block entities, built by MC's own block mesher (as SkyCraft's `WorldExporter`) | One dynamic mesh component per 16³ section; materials (opaque / cutout / translucent) sample a runtime MC atlas texture with nearest filtering |
| **Entities** | Dropped items, arrows, particles, other mobs, the player avatar in F5 (as SkyCraft's `AvatarExporter`) | Per-frame dynamic mesh, relative to an origin |
| **Hand + GUI** | First-person hand/held item, hotbar, hearts, crosshair, every open MC screen | MC renders offscreen at Satisfactory's resolution, CPU readback into a triple buffer (as SkyCraft), uploaded to a texture and drawn full screen by the HUD |

- **Lighting (D8):** blocks are lit by UE (Lumen). MC light-emitting blocks (torches, lava, glowstone)
  become UE point lights, capped and nearest-first.
- **Materials need the UE editor:** the block materials are cooked assets in the SML mod.
- **GPU interop** (shared textures instead of CPU readback for the hand/GUI layer) is an optimization
  for later, not a requirement.

## 10. Protocol / IPC: as SkyCraft

`protocol/satiscraftory_protocol.h` (C++) mirrored by `Proto.java`, with a version bump on every change.
Shared memory `Local\SatisCraftory_v1`:

- a header (magic, version, PIDs, heartbeats);
- seqlock state slots: `HostState` (Satisfactory → MC), `McState`, `WaterGrid`, `CreatureTable`,
  `WorldEntities`;
- rings: input (S→M), collision (S→M), events (M→S), render (M→S);
- an overlay triple buffer.

The mechanisms carry over unchanged. The message contents are rewritten for Satisfactory (no Skyrim dig
materials, hurt kinds or skills). A watchdog on heartbeats: if MC dies, Satisfactory returns to Pioneer
mode; if Satisfactory dies, MC pauses.

## 11. Destruction (D2)

"Block destruction" has four levels, in increasing difficulty:

| Level | What breaks | How | Difficulty |
|---|---|---|---|
| 1 | MC blocks | Vanilla MC | Free |
| 2 | Satisfactory buildings | Breaking one runs Satisfactory's own **dismantle** (refund goes to the pioneer's inventory) | Low/medium |
| 3 | Foliage, boulders | Satisfactory's own removal systems (as the chainsaw/explosives do) | Medium |
| 4 | Terrain (digging holes like SkyCraft) | Runtime landscape collision and visual edits aren't supported in a cooked UE game; it needs a research spike (local landscape hiding plus replacement geometry) | **High risk** |

## 12. Other systems

- **Creatures vs placed blocks:** blocks get UE collision (box collision per section from MC's solid
  bitset, as SkyCraft's `kRenSolids`) so creatures, vehicles and items collide with builds. Creature
  pathing around blocks depends on Satisfactory's navmesh; to be checked.
- **Save/load (D9):** one MC mirror world per Satisfactory session, so each save has its own builds.
- **Launching:** reuse SkyCraft's bundled portable Prism Launcher and auto-start (`Launcher.cpp`).
- **Vehicles, trains, hypertubes, jump pads, ziplines:** these move the pioneer through Satisfactory
  systems. Hand them to Satisfactory (MC frozen, like SkyCraft's furniture handoff) in a later phase.
- **Multiplayer:** out of scope.

## 13. Phased plan

Each phase ends in something you can play.

| # | Phase | "Done" when |
|---|---|---|
| 0 | **Toolchain + Link** | The SML dev environment builds; an empty SatisCraftory mod loads in the game; both mods handshake over shared memory; coordinate mapping is unit-tested; walking in MC (on a temporary flat floor) moves the pioneer |
| 1 | **Walk Satisfactory in MC physics** | Collision stage A, CameraDriver, InputBridge, mode toggle. Sprint-jump across the grass fields and onto your own foundations |
| 2 | **Overlay + Steve** | The MC hand, hotbar and inventory screen show in Satisfactory. Pressing F5 in Satisfactory switches MC's camera, and Satisfactory's camera follows it and draws Steve (MC's posed, skinned player model with armor and held item, as SkyCraft's `AvatarExporter`), including his sneaking pose (sneak movement itself already works from Phase 1) |
| 3 | **Blocks** | Place and break blocks on Satisfactory terrain and buildings, lit by Satisfactory; creatures collide with them; dropped items and particles drawn |
| 4 | **Combat** | Creature proxies, both damage directions, health mirroring, death and respawn |
| 5 | **Pioneer tools** | Build gun item (build, dismantle), interact key (machines, storage, HUB), pioneer inventory item, hand equipment. A factory can be built without leaving Minecraft mode |
| 6 | **Full world** | Collision stage B (exact geometry, factory changes), water, destruction levels 2–3 |
| 7 | **Polish** | Death ragdoll, time-of-day sync, per-session worlds, auto-launch, vehicle/transport handoff, movement equipment; destruction level 4 spike |

## 14. Decisions (2026-10-04, approved by owner)

| # | Decision | Approved |
|---|---|---|
| D1 | Scale | 1 block = 1 m = 100 UE units |
| D2 | Destruction scope | Levels 1–3 committed; level 4 (terrain) is a research spike, not a promise |
| D3 | Mode toggle MC ↔ Pioneer | Yes, from Phase 1, **as a fallback/debug tool only**. All pioneer functionality must work from Minecraft mode (§6.1) |
| D4 | Keys kept by Satisfactory | Esc = pause menu, G = interact (unused in vanilla MC), toggle key; MC pause menu on O (as SkyCraft) |
| D5 | Health authority | MC authoritative; Satisfactory damage ÷ 5 into MC (100 HP pioneer vs 20 HP Steve); MC damage × 5 into Satisfactory (config values) |
| D6 | MC game mode | Creative first; the Survival block source is decided later |
| D7 | Satisfactory HUD | Keep compass and notifications; hide Satisfactory hotbar/health in MC mode |
| D8 | Block lighting | UE lighting; MC emitters → UE point lights |
| D9 | MC world per save | One MC world per Satisfactory session |
| D11 | Jump height (2026-10-05) | MC `jump_strength` attribute 0.60 (~2.4 blocks; vanilla 0.42 = 1.25) so Steve clears 2 m foundations; step height stays vanilla 0.6. Config: `config/satiscraftory.properties` |
| D12 | Sprint speed (2026-10-05) | While sprinting, an extra +50% movement-speed modifier on top of MC's +30% (sprint ~1.95x walk), closer to Satisfactory's sprint. Config `sprintBoost` |
| D13 | Slide (2026-10-05; approved 2026-10-07 after R01/R02) | Crouch while running on the ground slides like Satisfactory: starts at max(current speed, 11 m/s), keeps 50% per second on flat, speeds up downhill / slows uphill, light steering; jump carries the speed, landing with crouch held keeps sliding (chain). Crouch while walking stays a normal sneak. Config `slideSpeed`, `slideDecay`, `slideSlope` |
| D14 | Skate 3 mode (2026-10-07) | Next project; Phase 4 paused. Skate 3's simulation (SkateGM's skate-host, from SK8-ENGINE/skate-3-rust-engine) runs in the Minecraft client as a Rust library (Java FFM) and drives the MC player; entered with a Minecraft skateboard item. Needs the owner's Skate 3 (Xbox 360) data, converted locally. See §16 |
| D15 | Skate controls: keyboard + mouse only (2026-10-07; approved in R03) | No gamepad. Mapping in §16.2 |
| D10 | Repo layout | `docs/ protocol/ sml/ fabric/ tools/` at the repo root; the SkyCraft/universal-modder clones git-ignored (reference only) |

## 14b. Optimization backlog (noted 2026-10-05, deferred by owner)

| Issue | Seen | Likely cause | Options |
|---|---|---|---|
| Minecraft UIs lag a little (2026-10-07: profiled, see MODLOG; hidden-window present skipped, atlas animation per tick, skate world built off-thread; owner test R05) | Phase 2a test | The overlay is a full-viewport CPU copy every frame (2560×1440 = ~15 MB: GPU readback on MC, memcpy into shared memory, memcpy + texture upload in Satisfactory) | Skip unchanged frames (hash or dirty flag), copy only the bounding box of non-transparent pixels, lower overlay resolution for the HUD, GPU sharing (D3D shared textures / GL interop) |
| Steve's motion steps | Phase 2b test | Steve arrives at MC's frame rate (~45–50 fps, held back by the overlay copy) and is shown as-is. Blending poses on a delay was smoother but the owner found the delay worse (reverted) | Raise MC's frame rate (fix the overlay cost first), or a much shorter blend window |
| Sign text isn't drawn | Phase 3b test | Text goes through Minecraft's font renderer (`submitText`), which the capture skips; glyphs live in GPU font textures, not readable like other textures | Capture font quads with a buffer source that maps font render types to the capture, and read glyph atlases back from the GPU (or rasterize the glyphs from the font's bitmap providers) |
| Animated atlas sprites | Phase 2b | ~400 small atlas-region messages per second | Only send sprites that are on screen, or throttle to a few Hz |

### Gameplay backlog (from test rounds)

- Crouch edge-stopping on Satisfactory ground: removed in R02 (too unreliable); revisit with a better
  edge finder (e.g. SkateGM-style lip probes).
- Fall damage at Satisfactory's levels: use the pioneer's mFallDamageCurve (sent by the Satisfactory mod)
  instead of Minecraft's (proposed 2026-10-07).
- Undead burning: Minecraft is held at noon, so tie burning to Satisfactory's day/night and sky exposure.
- Lighting defaults: bake the R02 ini values (BlockAlbedo 0.45, BlockAmbient 0.3, BlockGlow 0.5,
  BlockLightBrightness 1.2) into HostConfig at the next Satisfactory rebuild.

## 15. Risks

| Risk | Mitigation |
|---|---|
| SML `dev` (CL502094) unstable, or the game updates mid-project | Pin the game build; turn off Steam auto-update for Satisfactory during development |
| Toolchain setup (private engine fork, Wwise, exact MSVC version) | Follow docs.ficsit.app exactly; Phase 0 exists to retire this |
| Lightweight buildables invisible to queries | Prove in Phase 1, first task; fallback reads the lightweight buildable subsystem's instance data |
| Satisfactory (UE5/Lumen) + MC together on an RTX 2080 | MC renders almost nothing (void world, hidden); measure in Phase 0 |
| Terrain digging impractical in cooked UE | Scoped as a spike (D2), not a dependency |
| Enhanced Input swallowing is incomplete | Slate preprocessor runs before Enhanced Input; mode toggle is the escape hatch |
| Mixin targets shift | Pin MC 26.3 (same as SkyCraft) |

## 16. Skate 3 mode (D14)

### 16.1 Architecture
- **Simulation:** `skate/` (crate `satis-skate`): SkateGM's `skate-host` (Bevy ECS without rendering) behind a C
  interface (`sk_create`, `sk_activate`, `sk_step`, `sk_set_world`, pose with root, named bone matrices,
  camera, state). Built with Rust 1.91.1 (MSVC) and SkateGM's nightly-gate rustc wrapper (`skate/build.sh`).
  `skate-probe` runs it headless on a test world.
- **Data:** the owner's Skate 3 ISO → SkateGM's exporter (`SkateGM/exporter/convert.py --xex <iso> --out
  C:/SatisDev/skate3`) → animation banks, state graphs, input/physics settings, skater skeleton. Never committed.
- **Why the Minecraft side:** Minecraft owns the player (position, collision, health D5, pickup, damage); it
  already has Satisfactory's triangles plus its own blocks; Steve already reaches Satisfactory through the
  avatar capture; Fabric builds in about a minute and tests with the fake host, while Satisfactory builds take 30–60 minutes.
- **World:** Satisfactory triangles near the player (SatisCollision) + Minecraft blocks as triangles, rebuilt
  as the player moves. Rails: lip finder (SkateGM `rails.rs`) on those triangles; later Satisfactory exports
  conveyor belt / railway / pipe splines as rails (protocol + SML change).
- **Player:** skate mode sets the MC player's position and velocity from the skater root every tick (like
  the slide). Steve's parts are posed from the skater's bones; a Minecraft-style board model. The skate
  camera drives MC's camera.

### 16.2 Controls (D15, proposed)
| Skate 3 pad | Keyboard / mouse |
|---|---|
| Left stick X: steer, lean | A / D |
| Left stick Y (on foot only) | W / S |
| A: push | W |
| B: brake, powerslide | S |
| Right stick: Flick-It tricks (ollie = back then forward) | Mouse movement as a spring-back virtual stick (sensitivity in config); arrow keys too |
| Ollie shortcut | Space (a back-then-forward flick) |
| LT / RT: grabs | Left / right mouse button |
| Y: get off the board | F (leaves skate mode, board back to the inventory) |
| Enter skate mode | Use (right-click) the skateboard item |

### 16.3 Steps
1. S0 (done 2026-10-07): skate-host builds; data converted from the ISO (6 s, 185 MB); `skate-probe` passes (push to
   8.5 m/s, 0.9 m ollie, steering; heading 0 = +Z and steering match Minecraft; board bones in the skeleton).
2. S1 (done, fake host): Java FFM binding (SkateNative); SkateMode drives the MC player; SkateWorld (Satisfactory
   triangles + MC block boxes, rebuilt every 20 m).
3. S2 (done, fake host; mouse flicks untested): skateboard item, KBM controls (mouse = host look deltas until S3),
   enter/leave. Owner test: R03.
4. S3 (done 2026-10-07, fake host + avatar plots): SkatePose (joint-position retarget, limbs fitted by yScale),
   SkateboardLayer + 3D board item model, skate camera (protocol v8: McState cameraMode 3 + cam pos/yaw/pitch;
   Satisfactory sends raw mouse kInMouseMove while skating), trick names on the action bar, simulation restart
   after errors, degenerate triangles filtered. Owner test: R04.
5. S4: rails from geometry (lip finder) on Satisfactory and Minecraft blocks.
6. S5: belt/railway/pipe splines from Satisfactory as rails.

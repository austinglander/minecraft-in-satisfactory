# SatisCraftory MODLOG

Journal for the project (paths, versions, findings, failures, next steps).

## 2026-10-04 — Intake and recon
- Goal (owner): Satisfactory draws everything; a Minecraft player with Minecraft capabilities (block
  placing and breaking, physics, combat) in the Satisfactory world. Scope: SkyCraft-style only, no
  factory/item exchange.
- Satisfactory: Steam, `C:\Program Files (x86)\Steam\steamapps\common\Satisfactory`, game 1.2.4.0,
  CL 502094, UE 5.6.1 (CSS fork, branch `++FactoryGame+rel-main-anniversary-2026`), public branch.
  Ships PDBs in `FactoryGame\Binaries\Win64`. No mods installed. Paks signed (`.sig`); IoStore.
- Saves: `%LOCALAPPDATA%\FactoryGame\Saved\SaveGames\76561198298807455`. Back up before first modded launch.
- Minecraft: latest release 26.3 (2026-09-15); snapshots at 26.4-snapshot-2. SkyCraft targets 26.3 +
  Fabric Loader 0.19.5 + Fabric API 0.161.0+26.3.
- SML: release 3.12.0 (2026-06-06) targets CL491125 (`GameVersion >=491125`). `dev` branch: "Update headers
  to CL502094" (2026-08-11), Wwise patches for CL503514 (2026-08-20). Plan: build against `dev`.
- Toolchain per docs.ficsit.app: CSS UE 5.6.1 editor (private GitHub release; needs Epic↔GitHub link),
  VS 2022 + MSVC v14.38 + .NET 4.8.1 SDK, Wwise 2023.1.14.8770 (docs) vs 2025.1.6 (dev CI): confirm.
- Machine: JDK 25, VS Community 2022, RTX 2080, 32 GB RAM. CMake not on PATH.
- Design draft: `docs/DESIGN.md` v0.1 (decisions D1–D10 pending owner approval).

- Owner decisions (DESIGN §14, v0.2): destruction levels 1–3 + terrain spike; mode toggle only as a
  fallback, with ALL pioneer functions usable from MC mode via MC items (build gun item etc., DESIGN §6.1);
  Creative first; other defaults approved.
- SML `dev` note: headers are at CL502094 (our build); the later commit only touches Wwise patches
  "for CL503514". Pin to the dev commit that matches our build if the headers move on.
- Machine toolchain: git 2.47, winget, no `gh`. VS 2022 Community has MSVC 14.44 only (SML wants the
  v14.38 component added). No Wwise. Disk: C: 93 GB free, D: 1.5 TB free. **Owner: install everything on C:** (owner frees
  space if needed).
- GitHub CLI 2.102.0 installed (winget). Engine access needs (owner): Epic account + GitHub link at
  unrealengine.com/ue-on-github → accept EpicGames org invite → check github.com/EpicGames/UnrealEngine →
  linker.ficsit.app/link for the satisfactorymodding engine fork.

- Engine access verified (gh as austinglander sees satisfactorymodding/UnrealEngine). Latest engine
  release: `5.6.1-css-83` (2026-06-02). Windows installer = `UnrealEngine-CSS-Editor-Win64.exe` +
  `-1/-2/-3.bin` (~5.1 GB), downloaded to `C:\SatisDev\downloads`.
- **Wwise: the installed game ships Wwise 2025.1.6** (strings in WwiseSoundEngine dll:
  `wwise_v2025.1.6`), matching SML dev CI: SDK `2025.1.6.9117`, UE integration `2025.1.6.4248`. The
  docs page (2023.1.14) is stale.
- VS 2022 17.14: added NativeGame workload, MSVC 14.38.33130, .NET 4.8.1 SDK (exit 0).
- SML dev cloned to `C:\SatisDev\SML` (HEAD ae723cffe7). `Mods/WwisePatches` applies its patches
  automatically as a pre-build step (`applyPatches.ps1`).
- Saves backed up: `C:\SatisDev\backups\SaveGames-20261004-230727.zip` (33 files). Restore = unzip into
  `%LOCALAPPDATA%\FactoryGame\Saved\SaveGames`.

- Engine files sha256-verified against the release digests; installer running into
  `C:\Program Files\Unreal Engine - CSS`.
- Protocol v1 written: `protocol/satiscraftory_protocol.h` (magic "SATC", mapping
  `Local\SatisCraftory_v1`). Keeps SkyCraft's offsets/mechanisms; HostState = SkyState with
  sessionId/dayHour/kHostMcMode; McState identical to SkyCraft. Coordinate helpers: mc = (ue.x, ue.z,
  ue.y)/100, mcYaw = ueYaw − 90, mcPitch = −uePitch.
- Fabric mod `fabric/` (MC 26.3, Loader 0.19.5, Fabric API 0.161.0+26.3, Loom 1.18.2, Gradle 9.7.1):
  SatisLink (port of SkyLink), MirrorWorld (Creative void world, custom dim −1024..1023), SatisClient
  (teleport to pioneer, McState per frame + per tick), TempFloor (barrier platform, Phase 0 only),
  mixins MinecraftMixin / WindowMixin / WorldOpenFlowsMixin. `gradlew build` OK.
- **Verified with `tools/fake_satisfactory.py` + `gradlew runClient`:** link up, mirror world created,
  teleported to (−1000.5, 120, 2000.5), floor at y=120, McState flags 0x5 (in world + on ground), eye
  1.62, FOV 70, frames counting, hello event delivered. (Dev client 401/Realms errors are expected:
  offline account.)

- Engine installed: `C:\Program Files\Unreal Engine - CSS` (Build.version 5.6.1, CL 83), registered as
  `5.6.1-CSS` in HKCU\SOFTWARE\Epic Games\Unreal Engine\Builds.
- SML mod `sml/SatisCraftory` (from Alpakit's CPPAndBlueprintBlank template, library style, no game
  feature), junctioned to `C:\SatisDev\SML\Mods\SatisCraftory`. Build.cs resolves the junction to add
  `<repo>/protocol` to the include path. Code: FLink (port of SkyCraft Link: CreateFileMapping with
  this-user SDDL, seqlocks, rings), FPioneerPuppet (HostState each frame; F8 toggles MC mode: pioneer
  DisableMovement + SetActorLocation from McState after teleportAck), FSatisInputProcessor (Slate
  pre-processor, F8 only for now), FTSTicker in the module. Not compiled yet (waiting on Wwise).

- Wwise integrated by owner via Launcher (project `SML_WwiseProject`). Integration left
  `RootOutputPath` pointing at the old `SatisfactoryModLoader_WwiseProject`; fixed to
  `../SML_WwiseProject/GeneratedSoundBanks`. Soundbanks generated headless:
  `C:\Audiokinetic\Wwise_2025.1.6.9117\Authoring\x64\Release\bin\WwiseConsole.exe generate-soundbank <wproj>`.
- First FactoryEditor build: UBT picked MSVC 14.38.33130 + Win SDK 10.0.26100; 397 actions, 506 s;
  only SatisCraftory failed (forward decl of AFGCharacterPlayer inside our namespace; `FALSE` after
  HideWindowsPlatformTypes). Fixed; rebuild OK (336 s).
  Build: `Build.bat FactoryEditor Win64 Development -project=C:\SatisDev\SML\FactoryGame.uproject`.
- **Gotcha: don't edit files with PowerShell Get-Content/Set-Content** (5.1 reads UTF-8 as ANSI and
  writes a BOM: garbled a `§` and added a BOM to DefaultGame.ini). Use the Edit tool or Python.
- Packaging (client only): `RunUAT PackagePlugin -Project=... -dlcname=<Mod> -merge -build
  -clientconfig=Shipping -platform=Win64 -nocompileeditor -installed` (from SML's CI, minus server).

- SML packaged (15 min first time; builds Shipping for both EGS + Steam targets) →
  `C:\SatisDev\SML\Saved\ArchivedPlugins\SML\SML-Windows.zip`. SatisCraftory packaged in ~1 min.
  Both extracted into `<game>\FactoryGame\Mods\{SML,SatisCraftory}`. UE cook may trigger Windows
  Firewall prompts for UnrealEditor (harmless).
- `tools\launch_satisfactory.bat`: runs FactoryGameSteam.exe directly, windowed 1600x900.

## 2026-10-05 — Phase 0 tested; Phase 1 started
- Owner test of Phase 0: works; F8 toggles; collision poor (only the temp floor) → expected.
- Owner clarified the goal: play tabbed into Satisfactory and see Steve in Satisfactory. F5 pressed in
  Satisfactory must show Steve (third person) → moved into Phase 2 with the hand/HUD overlay.
- Phase 1a, collision: protocol v2 adds the collision ring (SkyCraft's ColTri/ColRegion/ColBlock).
  `FCollision` (C++): per 8-block region, `OverlapMultiByChannel(ECC_Pawn)` box query, keeps blocking
  hits (skips pawns and physics-simulating parts), reads each FBodyInstance's Chaos geometry via
  `GetPhysicsActor()->GetGameThreadAPI().GetGeometry()` + `VisitLeafObjects`; leaf types unwrapped
  with `Chaos::UnwrapImplicit<T>`; trimesh/heightfield via their public `VisitTriangles(localBounds,
  xf, visitor)` (trimesh bounds unscaled local, xf may carry scale; heightfield points already
  scaled). Box/sphere/capsule → boxes; convex → plane fans. Worker thread ports SkyCraft's
  SendTriangles + Voxelize (tris only). Compiled first try (90 s incremental).
- Java: SatisTri / TriCollider (+12 ported tests, pass) / SatisCollision / BlockCollisionsMixin /
  EntityCollideMixin / SatisCollider; holdUntilReady replaces TempFloor (deleted).
- Verified with fake_satisfactory.py (now streams a floor + ramp): 196 regions, 110 tris received,
  player released onto the floor (flags 0x05).
- **Gotchas:** a running Satisfactory and the fake host share `Local\SatisCraftory_v1` (close the game
  before fake-host tests). Killing the MC dev client while it creates its world corrupts it
  (RecoverWorldDataScreen) → delete `fabric/run/saves/SatisCraftory`.

- Owner test of collision: "remarkably well", consistent, fast, thin things OK. Notes: slight camera
  clip into walls (pioneer's own camera; camera driver should fix), jump too low → D11 jump_strength
  0.60 (~2.4 blocks), step height stays 0.6; `config/satiscraftory.properties`.
- Phase 1b: `FInputBridge` (Slate IInputProcessor; VK→SDL table; Esc/F8/G/O handling; ToUnicode for
  text while an MC screen is open; cursor in viewport px when an MC screen is open, else look deltas),
  look integrated host-side with MC's formula (s=sens*0.6+0.2; s^3*8*0.15), `FCameraDriver` (port of
  SkyCraft tick-history interpolation + walk bob; ACameraActor as view target; hfov from vertical;
  hides pioneer + active equipment), Satisfactory UI detection = PC->ShouldShowMouseCursor() ||
  IsPaused(). MC: InputBridge/InputConstants/Screen/FramerateLimitTracker/Window mixins, window hidden
  by default, sized to viewport, paceFrame, parks the player while not in MC mode.
- **Gotcha:** UE unity builds merge .cpp files: file-scope names in anonymous namespaces can clash
  (C4459 as error). Prefix file-level globals.
- Fake-host W test: 0.216 blocks/tick (= vanilla walk 4.32 b/s), stops on release. One earlier run
  moved ~31 blocks in 1.5 s — not reproduced; watch for stuck keys.

- Owner test of Phase 1b: very smooth view/bob, no stuck keys, Satisfactory never retakes the camera.
  Asked: faster sprint → D12 `SprintBoost` (+50% ADD_MULTIPLIED_TOTAL modifier while sprinting,
  client + server ticks; config `sprintBoost`). Verified with the fake host: walk 0.216, sprint 0.421
  blocks/tick (8.4 b/s). Sneak movement already works; Steve's sneak pose goes with Phase 2.
- Note: the owner rebound sprint to R in `fabric/run/options.txt`; fake host takes
  `SATISCRAFTORY_SPRINT=1 SATISCRAFTORY_SPRINT_KEY=<SDL scancode>`.
- **Process hygiene slip:** a cleanup matched `*gradle*` and stopped Java processes I hadn't started.
  Now: launch with `Start-Process -PassThru`, record the PID, stop only that process tree.

## 2026-10-05 — Phase 1 committed; Phase 2a (overlay)
- Commit on branch `phase-1` (main unborn). `fabric/run/` and `fabric/bin/` (VS Code Java output) ignored.
- Protocol v3: OverlayCtl/OverlaySlotHdr (SkyCraft's triple buffer). MC: FrameExporter (SkyCraft port,
  async GPU readback of the main target), LevelRendererMixin (skip level render),
  WaitingForPlayerChunkMixin (without it MC sits on "Loading terrain…" forever once the level isn't
  rendered). Satisfactory: FOverlay = transient PF_R8G8B8A8 sRGB texture updated via
  UpdateTextureRegions (rows flipped, copy freed on the render thread) + SSatisOverlay leaf widget on
  the game viewport (ZOrder 1000, HitTestInvisible) drawing with ESlateDrawEffect::PreMultipliedAlpha,
  plus our own crosshair (MC's invert-blend crosshair vanishes on a transparent target) and a cursor
  while an MC screen is open. D7: AFGHUD::SetShowCrossHair(false) + UFGGameUI::SetPawnHUDVisibility
  (Collapsed) in MC mode, restored after.
- Fake host now saves the overlay as PNG (`%TEMP%\overlay.png`): verified hand + hotbar on transparent.

## 2026-10-05 — Phase 2b (Steve)
- Protocol v4: render ring (RenAtlas/RenAtlasRegion/RenTexture/RenAvatar/RenBatch/RenVertex, SkyCraft
  layout). MC: SatisAtlas (SkyAtlas port, 2048x2576 block+item atlas, 56 animated sprites),
  AvatarExporter (avatar capture only; scene/ragdoll left for later), RenderSync, 6 accessor mixins.
  Fake host verified: skin 64x64 (texture 1), avatar 432 verts, ~1.0x1.92x0.53 blocks.
- Satisfactory: FMcRender (rooted transient textures, MIDs of /SatisCraftory/Materials/M_McCutout|
  M_McTranslucent with param "Tex"; UProceduralMeshComponent on a transient actor at the interpolated
  feet; Y/Z swap mirrors geometry → indices reversed, normal = (C-A)x(B-A)). Camera: MC F5 modes with
  SkyCraft's zoom easing. Materials made headless: `UnrealEditor-Cmd FactoryGame.uproject
  -run=pythonscript -script=tools/make_materials.py -unattended` (saved into sml/SatisCraftory/Content).
  ProceduralMeshComponent ships with the game (Engine/Plugins/Runtime/ProceduralMeshComponent).
- **Gotcha:** the dev client ran with quitWithHost=false, so a client I'd started for the owner kept
  running and shared `fabric/run` with my test client → corrupt world. runClient now quits with the host.
- Animated sprites: ~400 atlas-region messages/s; fine now, revisit for Phase 3.

- Owner test of Steve: visible in F5, but (1) lighting inverted, (2) F5 camera ignores Satisfactory
  walls, (3) motion steps. Fixes: (1) normals were outward but the reversed index order made the
  outside a back face (two-sided material flips back-face normals) → keep MC's index order with
  normal (C-A)x(B-A). (2) CameraZoomMixin + SatisClip/SatisRay (SkyCraft ports; also needed for
  Phase 3 placement; +9 ray tests). (3) Steve arrived at ~45-50 fps vs Satisfactory's own rate →
  protocol v5 stamps each pose (RenAvatar.poseQpc); FMcRender keeps ~6 poses and draws at
  now − adaptive delay (max recent gap + 4 ms), lerping vertices when topology matches.
  Verified DeltaTracker.getGameTimeDeltaPartialTick(false) returns the live partial tick (javap).

- Owner: lighting too harsh (dark away from the sun, washed out facing it); **the pose delay was more
  jarring than the steps → reverted** (newest pose at once; poseQpc kept in the protocol, unused).
  Lighting: materials get scalar params Albedo (base × 0.7) and Ambient (emissive = colour × 0.35),
  values from `%LOCALAPPDATA%\FactoryGame\Saved\SatisCraftory.ini` (FHostConfig, read on F8 enter).
- **Gotcha (make_materials.py):** headless, `does_asset_exist` is false for plugin assets (registry not
  scanned) and re-creating fails ("already exists… unattended"); `unreal.load_asset` works → rebuild in
  place with `delete_all_material_expressions`.

## 2026-10-05 — Phase 3a (blocks)
- Owner: Phase 2 "pretty good"; optimization noted for later (DESIGN §14b: MC UI lag, Steve steps).
- Protocol v6: kRenSection/RenSection, WorldEntities table (SkyCraft layout; outline + kWeCrack used).
  MC: SectionExporter (WorldExporter meshing port: dirty queue via LevelExtractorMixin, MC block +
  fluid renderers, unshade), EntityPickMixin (crosshair hits Satisfactory triangles, PICK placement
  cell), ClientLevelAccessor (cracks). Satisfactory: FMcBlocks (one ProceduralMesh per section under a
  transient actor; solid + translucent parts; CPU copy kept so a world reload rebuilds; outline = 12
  black bars with a 1x1 white texture material; cracks = atlas crack UVs on a box).
- Fake host can type MC commands (T, kInText…, Enter): `SATISCRAFTORY_SETBLOCK=1` → stone 36, +glass
  30, +leaves 36 vertices, section re-meshed at once.

## 2026-10-05 — Phase 3b
- Owner test of 3a: works; outline too thick (0.012 → 0.005), no particles / pistons (scene capture),
  water won't sit on Satisfactory ground, no block collision in pioneer mode, blocks too bright (the
  entity Ambient glow applied to blocks).
- Fixes: separate block lighting (BlockAlbedo 0.6, BlockAmbient 0; materials keyed texture<<2|translucent<<1|block),
  ini gains keys automatically. Ported SkyCraft's ItemMixin, FlowingFluidMixin, BlockStateBaseMixin,
  FallingBlockMixin, ProjectileUtilMixin, ProjectileMixin, AbstractArrowMixin (clip only) + SatisCollision
  FILL info + fluid ground squeeze in SectionExporter.
- Protocol v7: kRenLights (+BlockLightColors port), kRenSolids, kRenScene. MC: scene capture restored
  (all entities but the player, block entities incl. moving pistons, particles). Satisfactory: scene
  procedural mesh; nearest 32 block lights as UPointLightComponents (candelas = BlockLightCandelas ×
  level/15, radius = level blocks, no shadows); per-section collision = greedy-merged boxes as convex
  hulls on a hidden ProceduralMesh (BlockAll); all our actors tagged "SatisCraftory" and skipped by
  FCollision (so Minecraft doesn't get its own blocks back as Satisfactory geometry).
- Fake host verified: section/solids/lights messages per block change; scene messages incl. the
  summoned pig's texture.

- Owner removed the need for our crosshair: MC's own crosshair does come through the overlay → removed.
- Owner test of 3b: lighting uneven; glowstone black with a blinding halo; signs only on MC blocks + no
  sign text; MC /time changes "all lighting"; item pickup inconsistent; mobs can't pathfind on terrain.
  Fixes: emission in RenVertex flags bits 8-11 → UV1.x → material "Glow" (BlockGlow); point lights use
  bUseInverseSquaredFalloff=false, exponent 2 (BlockLightBrightness, unitless); MC world held at clear
  noon (time set noon / weather clear when off, every second); SignSupportMixin / WallSignSupportMixin
  (signs + banners on Satisfactory surfaces); PathTypeMixin (cells with enough Satisfactory geometry are
  BLOCKED for WalkNodeEvaluator). Verified (javap) MC 26.3 does bake directional face shade into block
  colours (BlockModelLighter.getDirectionalBrightness → QuadInstance colour), so unshade() stays.
  Sign text → backlog (DESIGN §14b). Item pickup: asked owner for details.

## 2026-10-05 — Skin config; crouch fix; slide
- Skin: `skin=<username>` in `fabric/run/config/satiscraftory.properties` (default TreesOne, live reload
  every 2 s). SkinOverride resolves it with MC's profile resolver + SkinManager; AbstractClientPlayerMixin
  returns it for the local player. Downloaded skins are DynamicTextures, which AvatarExporter can read.
  Fake host: "skin of 'TreesOne' (minecraft:skins/4aea…)".
- Crouch froze on Satisfactory ground: Player.canFallAtLeast only sees block collision, and the player
  skips Satisfactory voxels (smooth collider), so every direction looked like a drop. PlayerEdgeMixin also
  samples triangles under the moved feet (centre + corners, TriCollider.groundAt). Edge protection is kept
  on both kinds of ground. Fake host: crouch walk 0.065 blocks/tick on the triangle floor (was 0).
- Slide (client Slide.java; config slideSpeed 11 m/s, slideDecay 0.5/s, slideSlope 1.0): crouch while
  running (≥0.25 b/t) on the ground → horizontal velocity max(current, slideSpeed), set before each tick;
  measured displacement carries it (walls), decays per second, gains/loses 0.08·slope·sine on slopes;
  3 coyote ticks; steering 6%/tick toward input. Jumping carries the speed through the air (0.995/tick);
  landing with crouch held slides on (chaining). Slides go off edges (SlideState read by PlayerEdgeMixin).
  Fake host: sprint 0.42 → slide 0.59 b/t, ~1.8 s to crouch-walk speed.
- Fake host: SATISCRAFTORY_SNEAK=<s> (hold Left Shift from then), SATISCRAFTORY_WALK=<s>. Its F5 no
  longer detaches the camera because the owner bound perspective to mouse 5 (not a regression).

## 2026-10-06/07 — Test rounds; R01 results; pickup root cause
- Owner asked for a formal test loop → `docs/testing/` (README: round files `R<nn>-topic.md`, cases with
  Result/Notes, Questions; Claude adds `## Outcome`). R01 = crouch/slide/skin + 3b re-check.
- R01: slide, crouch-walk, skin, signs pass. Failures fixed:
  - Cliff edges: PlayerEdgeMixin counts only walkable triangles (TriCollider.walkableGroundAt).
  - Mobs don't wander: PathNavigation.isStableDestination wants a solid block below → WanderMixin
    (supportsFromBelow), GoalSolidMixin (GoalUtils.isSolid by PathTypeMixin's rule, for LandRandomPos).
  - Item pickup: server-side ServerPlayer had no Satisfactory ground (EntityCollideMixin was client-only,
    BlockCollisionsMixin skips voxels for players) → in aiStep it fell to terminal velocity (~4 blocks per
    tick) before tickPlayer snapped it back to firstGood; Player.aiStep's touch box was 4 blocks under the
    items. Found with temporary server logging (removed). SatisCollider moved to main (world/), applied to
    any smooth-collider Player by PlayerCollideMixin (replaces client EntityCollideMixin). Fake host:
    0/5 → 5/5 diamonds; item at feet picked up immediately; server y stays 120.
  - Lighting (ini only, no rebuild): BlockAlbedo 0.45, BlockAmbient 0.3, BlockGlow 0.5,
    BlockLightBrightness 1.2. HostConfig defaults to follow once the owner settles values.
- Incident: a fake-host run went ahead while Satisfactory was running (the check printed but didn't
  gate); the test client linked to the live game and the fake host at once (alternating teleports) and the
  fake reset the live mapping header. Owner told. fake_satisfactory.py now refuses if the mapping exists;
  test commands gate on tasklist.
- Fake host: SATISCRAFTORY_PICKUP=1 (diamonds on the path + emerald at feet, /clear counts in MC's log
  [CHAT]), SATISCRAFTORY_PICKUP_STONE=1 (stone floor under the path, for comparison).
- R02 written: edges, pickup, lighting tuning, wandering, optional leftovers.

## 2026-10-07 — R02 results; Skate 3 mode evaluation
- R02: pickup, lighting (R02 ini values kept), wandering, slide steering, live skin, time lock pass. D13
  approved. Cliff-edge crouch stop "finicky" → removed near Satisfactory geometry (canFallAtLeast false
  when triangles are near; MC blocks keep vanilla). Backlog: edge finder, fall damage via the pioneer's
  mFallDamageCurve (proposed), undead burning vs held noon, HostConfig defaults.
- Owner asked to evaluate a "Skate 3 mode" on SK8-ENGINE/skate-3-rust-engine (GPL-3.0-only, Rust/Bevy,
  needs the owner's Skate 3 Xbox 360 dump; physics tuning + animation graphs come from retail data).
  Shallow clones in the scratchpad (not the repo). Findings: skate-core is engine-free (91k lines);
  the tick loop lives in Bevy skate-game; SkateGM (Garry's Mod) embeds the sim in-process through
  skate-host (Bevy-free host crate, ~56k lines, from the IW4L "2010 rust rewrite mashup", Apache-2.0)
  with `Session::new(root, triangles, rails, spawn, heading)`, `tick(Controls)`, `pose()` (root + named
  bone matrices + camera), and a lip-probe rail finder for non-Skate maps (rails.rs). Evaluation and
  questions sent to the owner.

## 2026-10-07 — Skate mode S0 started
- Owner: pursue the Skate 3 mode now (Phase 4 paused); owns Skate 3 (X360), making an ISO; no gamepad →
  KBM; skateboard item. Asked why Minecraft side: answered (player authority, world already there, Steve
  pipeline, build speed). DESIGN D14, D15 (controls proposed), §16.
- Installed Rust 1.91.1 (rustup, MSVC, minimal) under %USERPROFILE%\.cargo; numpy + Pillow for Python 3.13.
- SkateGM cloned to /SkateGM (ignored). skate-host builds with MSVC + RUSTC_BOOTSTRAP + SkateGM's gate
  wrapper in 1m44s (no -Zbuild-std needed). Native refpack.dll built for the exporter.
- `skate/` crate satis-skate: C ABI (sk_preload/create/activate/step/tick/set_world/bone_name/last_error,
  panics caught) + skate-probe (floor, 15° ramp, 0.5 m ledge with rail; push/ollie/steer script). Builds.
  Waiting on the ISO to convert data and run the probe. Pose has no separate board transform: check bone
  names in the probe.

## 2026-10-07 — Skate mode S0–S2
- ISO in the repo root (ignored: `*.iso`, `*.xex`). SkateGM exporter → C:/SatisDev/skate3/assets in 6 s.
- skate-probe: loads in 11.6 s (skater animations 6.5 s); push 3.3→5.6→8.5 m/s; ollie 0.9 m / 0.6 s
  (GroundAnimation → KnownAir → PhysicsGround); heading 0 = +Z, left stick left turns to +X (= Minecraft);
  36 bones incl. SKATEBOARD_ROOT, trucks and wheels.
- Minecraft side: SkateNative (FFM; SkControls 12 B, SkPose 208 B), SkateMode (loader thread, enter/tick/leave,
  three skate ticks per client tick, player pos/yaw from the root, KBM → pad), SkateWorld (Satisfactory tris with
  downward floors flipped up + MC block faces culled between full blocks), SkateItems/SkateboardItem
  (satiscraftory:skateboard, Tools & Utilities, generated 16x16 icon), SkateFallMixin (no fall damage),
  SkateTravelMixin (no MC movement), SkateActionsMixin (no attack/use), config skateLibrary/skateData/
  skateMouseSensitivity (SatisConfig.addMissing). MC 26.3 key codes are SDL scancodes (InputConstants.KEY_*).
- Mouse in MC mode is integrated into look angles on the Satisfactory side, so Flick-It reads host yaw/pitch
  deltas for now; S3 (Satisfactory rebuild) will send raw deltas and take the skate camera from Minecraft.
- Fake host SATISCRAFTORY_SKATE=1 (+ SATISCRAFTORY_FLOOR_RADIUS): load 12–14 s; pushes to 8.8 m/s; ollie 0.8 m and
  landing; D steers right (−X); F steps off onto the floor; world rebuilds 12–19 ms; no server movement warnings.
- R03 written (first ride). Known gaps: no skater pose/board, camera follows mouse, no rails.

## 2026-10-07 — R03 results; skate S3 (camera, pose, board)
- R03: on/off, push/brake/steer, Space ollie, terrain, long rides pass; controls OK. Flick-It and grabs
  untestable without visuals. R03.9: tick failed with NaN ("Non-finite torque_acceleration") near MC blocks,
  then every activate failed (NaN state survives recover_after_error).
- Fixes: satis-skate filters degenerate/non-finite triangles; SkateMode.restart() drops a broken Sim and
  reloads (preload cache makes it ~6 s); NaN root → restart; error text cut to 160 chars.
- sk_score (ScoreView) → action bar ("trick +points (line xN)"); IDs → words until the language table is
  extracted (upstream HUD tool is heavy).
- Protocol v8: McState cameraMode 3 (kCameraSkate) + camX/Y/Z, camYaw/camPitch (0xE8). Satisfactory: InputBridge
  SetRawMouse → kInMouseMove (sub-count remainders kept); PioneerPuppet sets LookYaw/Pitch from the skate camera
  while skating; CameraDriver.SetSkateCamera + mode-3 branch. HostConfig defaults = R02 values. Built (editor +
  package ~3 min incremental) and installed.
- Minecraft: raw mouse → Flick-It (90 counts/tick full, spring 0.35); skate camera from the sim (forward = basis z,
  as SkateGM) interpolated per frame into McState; third person while skating. SkatePose: joints per tick in the
  player frame (root-relative skeleton, decided as SkateGM), parts pivoted at joints and aimed at the next
  joint (Matrix3f → Euler ZYX), side axis from the shoulders (stance), legs to the soles, yScale fits limb length;
  SkateboardLayer draws satiscraftory:skateboard_3d (item model with 9 boxes) at the trucks/wheels; held items,
  cape, parrots, worn equipment hidden while skating (equipment/cape stay in the standing pose otherwise).
- Fake host: avatar dumps + tools/plot_avatar.py (side/front/top renders) used as the pose oracle; skeleton joint
  log (SATISCRAFTORY_SKATE_DEBUG). Found and removed: the held 2D skateboard item, the elytra (owner's test
  player wears one), the cape.
- R04 written.

## 2026-10-07 — Survival skating: flicker, lag, "moved wrongly"
- Owner: flickering Steve and lag while skating; many "moved wrongly" warnings. Log: 515 warnings, all in
  Survival (401 while skating, 114 after stepping off until F8); skate world rebuilt ~7/s alternating between
  the skater (-233,-8,1538) and (-301,-3,1529). Cause: ServerGamePacketListenerImpl re-runs each move with
  server collision (now triangles, since the pickup fix); on real terrain it disagreed, rejected and pulled the
  player back to its last good position each tick; SkateMode then rebuilt around both positions (~50 ms each)
  and Steve was drawn at both. Creative skips the check (why R03/fake host never showed it).
- Fixes: SkateMoveMixin (ServerPlayer MoverType.PLAYER moves are taken as-is while skating); SkateMode rebuilds
  by the skater's position and treats an unexplained jump > 8 m as a teleport (re-activates there).
- Fake host: SATISCRAFTORY_SURVIVAL=1 (+ playerGameType check), SATISCRAFTORY_YAW (pioneer facing; -90 rides the
  ramp). Survival ramp run: 0 warnings, 1 rebuild. Control without the fix on the fake ramp: 2 server-side
  disagreements of ~0.3 m vertical (mechanism shown; the fake world is too simple to reach the snap-back).
  Temporary MoveDebugMixin removed. R04.10 added.
- Not yet addressed: the skate camera (Minecraft clock) vs Steve's position (Satisfactory's tick interpolation)
  run on different clocks; revisit if lag remains after this fix.

## 2026-10-07 — Launcher, Minecraft frame rate, faster tests
- Owner: one way to launch/close both; Minecraft UI lag and choppy Steve ("not updated enough"; no added
  latency); faster tests.
- Measured the owner's live session read-only (McState.frameCounter): 32.8 fps, frame gaps median 25 ms,
  p90 55 ms, max 148 ms. JFR (jcmd JFR.start 20 s, profile) on the running client: render thread 75% of native
  samples in SDL_GL_SwapWindow (GlSurface.present on the hidden window); Java samples: 68% unmapping the
  overlay readback (fenced, so the cost is the unmap itself), 12% SatisAtlas.animate (every frame), skate
  sim step ~15% of native samples, SkateWorld rebuild 40-100 ms on the render thread.
- Fixes: GlSurfacePresentMixin (no swap while hidden; glFlush instead; SATISCRAFTORY_PRESENT=1 restores it for
  A/B), SatisAtlas.animate once per game tick (unless a region failed to send), skate world built on a
  "SatisCraftory skate world" thread (sk_builder/sk_world_build/sk_world_install/sk_world_free; restart closes
  the old Sim on that thread after any build), SkateWorld skips all-air chunk sections. Fake host 144 Hz:
  ~185 fps either way (the fake can't reproduce the hidden 2560x1440 window sharing the GPU); owner test R05.
- tools/satiscraftory.py: play / stop / build / test. Minecraft starts from fabric/build/run-client.args
  (Gradle task writeRunClient; Gradle runs only when sources changed), cwd fabric/run, --username added.
  Satisfactory watched by image name with a 5 s grace (it replaces its own process once while starting: the
  first version took that for closing and force-killed Minecraft; Minecraft's world survived). Minecraft is
  always asked to close (WM_CLOSE: saves) before any force. Live "Minecraft: NN fps" in the console.
  `Play SatisCraftory.bat` at the root. Lifecycle tested: play -> linked, 60 fps at Satisfactory's menu ->
  stop -> Satisfactory closed, Minecraft "Stopping! ... Saving worlds", launcher exits.
- Tests: `satiscraftory.py test skate|pickup|walk|fps [--survival] [--yaw] [--env K=V]`; refuses while
  Satisfactory or a client runs; fake host waits for "in world + arrived" instead of 15 s, watches the log for
  "Skate 3 loaded" instead of 25 s, ends when the scenario ends (was ~90 s idle); SATISCRAFTORY_SKATE_PRELOAD
  loads Skate 3 during startup. Skate test ~3 min -> ~50 s (5 s of it a rebuild).
- R05 written.

## 2026-10-07 — Skate vibration
- Owner: Steve vibrates with any movement in skate mode only. Cause: Satisfactory placed Steve at its own
  interpolation of Minecraft's ticks (its clock) but the skate camera at the absolute position Minecraft
  computed (Minecraft's clock); the clocks beat, so at skating speed Steve shifted against the camera every
  frame. F5 and walking use Satisfactory's interpolation for both, hence smooth.
- Protocol v9: McState cam* is the camera's offset from the feet (same partial tick in Minecraft); CameraDriver
  adds it to the interpolated feet it draws Steve at. Satisfactory rebuilt (editor 83 s + package) and installed;
  fake host: links, camera offset (-0.12, 1.83, -2.58), skating unchanged.

## 2026-10-08 — Skate world jitter
- Owner after v9: Steve smooth, the world jitters. Cause: END_CLIENT_TICK order: SatisClient.clientTick
  (publishTick: prev = xo, cur = getX) ran before SkateMode.tick moved the player, so while skating every
  tick snapshot had prev == cur; Satisfactory's interpolation held still within ticks and jumped between them
  (the camera, now locked to the feet, stepped at 20 Hz). The fake host showed it all along ("step 0.000"
  while the position advanced), misread as a measuring artifact.
- Fix: SkateMode.tick registered before SatisClient.clientTick. Fake host: per-tick step 0.2/0.35/0.42 m
  (4/7/8.5 m/s) instead of 0. Minecraft side only.

## 2026-10-08 — R05 results; server trusts linked player moves
- R05: all pass. R04 left blank; the owner's log covers it (12 rides, 0 skate errors, many tricks incl. a grab,
  F8 mid-ride OK) except blocks under the board and bails (→ R06).
- 54 "moved wrongly" remained, all in ~5 s of Survival walking after skating. PlayerMoveTrustMixin replaces
  SkateMoveMixin: ServerPlayer MoverType.PLAYER moves are taken as-is while linked (or skating). Fall damage is
  checked separately (doCheckFallDamage), and the server's SELF moves (aiStep, pickup) still collide.
  Fake host: pickup 5/5 + emerald, Survival skate 0 warnings.

## 2026-11-30 — Project paused; installs archived to D:
- Owner paused the project to reclaim disk space. Moved to `D:\SatisCraftory-archive` (verified copies, then
  removed from C:): C:\SatisDev, Unreal Engine 5.6.1-CSS, Wwise 2025.1.6 + Wwise Launcher, Unreal/Wwise app data,
  this repo. Left installed: Satisfactory + mods, Rust, Gradle cache, VS 2022 (+MSVC 14.38), JDK 25, Python, gh.
  Branch phase-1 pushed to GitHub (first push). Restore guide: docs/RESTORE.md (also at the archive root).
  tools/build_sml.bat added (the Satisfactory build had only lived in a temp script).

## Next: Phase 0 (toolchain + link)
- Owner: link Epic↔GitHub and accept the UE org invite; Audiokinetic account for the Wwise Launcher.
- Install: VS 2022 MSVC v14.38 + .NET 4.8.1 SDK components, Wwise (confirm version), CSS UE editor, SML dev.
- Disable Steam auto-update for Satisfactory; `um backup` the saves before the first modded launch.
- Empty SatisCraftory SML mod loads in game; Fabric scaffold from SkyCraft; shared-memory handshake.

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

## Next: Phase 0 (toolchain + link)
- Owner: link Epic↔GitHub and accept the UE org invite; Audiokinetic account for the Wwise Launcher.
- Install: VS 2022 MSVC v14.38 + .NET 4.8.1 SDK components, Wwise (confirm version), CSS UE editor, SML dev.
- Disable Steam auto-update for Satisfactory; `um backup` the saves before the first modded launch.
- Empty SatisCraftory SML mod loads in game; Fabric scaffold from SkyCraft; shared-memory handshake.

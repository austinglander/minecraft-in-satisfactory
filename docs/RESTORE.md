# SatisCraftory: paused project, and how to restore it

The project was paused on 2026-11-30 and its installs moved off C: to reclaim ~77 GB. Everything is in
**`D:\SatisCraftory-archive`**; the code is also on GitHub (`origin`, branch `phase-1`,
github.com/austinglander/minecraft-in-satisfactory). This file is for whoever (person or agent) picks it up.

Read next: `docs/DESIGN.md` (architecture, decisions D1–D15, skate mode §16), `MODLOG.md` (day-by-day journal,
newest entries at the bottom before "Next: Phase 0"), `docs/testing/` (test rounds R01–R05 and how the owner
reports results). The owner wants every design decision run by them, tests proposed as round files, and
fake-host tests never run while Satisfactory is open.

## Where things were, and where they are now

All of these paths matter: configs, a junction, the Unreal project and the Claude memory folder refer to them.
**Restore everything to exactly the original path.**

| Original location | In the archive (`D:\SatisCraftory-archive\…`) | What it is |
|---|---|---|
| `C:\Users\austi\Git\minecraft-in-satisfactory` | `minecraft-in-satisfactory` | The repo, plus git-ignored local content: Skate 3 ISO (root, 7.8 GB), `SkyCraft/`, `universal-modder/`, `SkateGM/` clones, `fabric/run/` (Minecraft dev world, config), `skate/target/` (built skate library) |
| `C:\SatisDev` | `SatisDev` | Satisfactory modding workspace: `SML\` (SatisfactoryModLoader dev project, `FactoryGame.uproject`, Wwise integration, build output), `skate3\assets` (Skate 3 data converted from the ISO), `downloads\` (the Unreal Engine CSS installer), `backups\SaveGames-20261004-230727.zip` (Satisfactory saves from before the first modded launch), build logs |
| `C:\Program Files\Unreal Engine - CSS` | `UnrealEngine-CSS` | Unreal Engine 5.6.1-CSS (Coffee Stain's engine), as installed |
| `C:\Audiokinetic` | `Audiokinetic` | Wwise 2025.1.6.9117 (`Wwise_2025.1.6.9117`) |
| `C:\Program Files\Wwise Launcher` | `WwiseLauncher` | Audiokinetic's Wwise Launcher |
| `%APPDATA%\Audiokinetic`, `%APPDATA%\Unreal Engine`, `%LOCALAPPDATA%\UnrealEngine`, `%LOCALAPPDATA%\UnrealBuildTool` | `AppData\Roaming\…`, `AppData\Local\…` | Settings and caches (rebuildable, but restore them anyway) |
| `%LOCALAPPDATA%\FactoryGame\Saved\SatisCraftory.ini` | `AppData\Local\FactoryGame-Saved-SatisCraftory.ini` | The Satisfactory mod's lighting settings (also left in place) |
| `C:\Users\austi\.claude\projects\C--Users-austi-Git-minecraft-in-satisfactory\memory` | `claude-memory` | Claude Code's notes for this project (also left in place) |
| registry / environment | `registry\` | `UnrealEngine-Builds.reg` (engine registration `5.6.1-CSS` → `C:/Program Files/Unreal Engine - CSS`), `environment.txt` (`WWISEROOT`, `WWISESDK`) |

`_copy-log.txt` in the archive has the copy log and, per folder, a file-count and byte check against the original.

## What was left on C: (still installed)

- **Satisfactory** with **SML and the SatisCraftory mod** in `…\Satisfactory\FactoryGame\Mods` (the mod just idles
  without Minecraft). Steam auto-updates for Satisfactory were turned off during development so a game patch
  couldn't break SML: re-enable them in Steam if the game should update.
- **Rust** (rustup, toolchain 1.91.1 MSVC) in `~\.cargo`, `~\.rustup` (on PATH).
- **Gradle cache** `~\.gradle` (includes Fabric Loom's Minecraft 26.3 files; rebuildable).
- **Visual Studio 2022** with the **MSVC v14.38** toolset and **.NET Framework 4.8.1 SDK** added for Unreal.
- **JDK 25** (`C:\Program Files\Java\jdk-25`), **Python 3.13** with `numpy` and `Pillow`, **GitHub CLI**.

## Restore, step by step

Close Satisfactory and anything Java first. Steps 1–4 are required; do them in order.

1. **Repo.** Copy it back to the same path:
   `robocopy "D:\SatisCraftory-archive\minecraft-in-satisfactory" "C:\Users\austi\Git\minecraft-in-satisfactory" /E /COPY:DAT /DCOPY:DAT /MT:16`
   (A fresh `git clone` would lack the git-ignored local content listed above; copy it from the archive.)
2. **Satisfactory workspace.** `robocopy "D:\SatisCraftory-archive\SatisDev" "C:\SatisDev" /E /COPY:DAT /DCOPY:DAT /MT:16`,
   then recreate the junction that puts the mod's source into the SML project (it was not copied, by design):
   `cmd /c mklink /J C:\SatisDev\SML\Mods\SatisCraftory C:\Users\austi\Git\minecraft-in-satisfactory\sml\SatisCraftory`
3. **Unreal Engine 5.6.1-CSS.** Either
   - reinstall (preferred: it also restores the uninstaller): run `C:\SatisDev\downloads\UnrealEngine-CSS-Editor-Win64.exe`
     (keep its three `.bin` parts beside it) and install to `C:\Program Files\Unreal Engine - CSS`; or
   - copy back from the archive into `C:\Program Files\Unreal Engine - CSS` (needs an elevated prompt) and import
     `registry\UnrealEngine-Builds.reg`.
   Check: `HKCU\Software\Epic Games\Unreal Engine\Builds` has `5.6.1-CSS = C:/Program Files/Unreal Engine - CSS`.
4. **Wwise.** Copy `Audiokinetic` back to `C:\Audiokinetic`, then set the user variables (values in
   `registry\environment.txt`):
   `setx WWISEROOT "C:\Audiokinetic\Wwise_2025.1.6.9117"` and `setx WWISESDK "C:\Audiokinetic\Wwise_2025.1.6.9117\SDK"`.
   The Wwise Launcher is only needed to change Wwise versions: copy `WwiseLauncher` back to `C:\Program Files\Wwise Launcher`
   (elevated) or reinstall it from audiokinetic.com. The SML project already contains the Wwise integration (2025.1.6.4248).
5. **App data** (optional, rebuildable): copy `AppData\Roaming\*` to `%APPDATA%\` and `AppData\Local\*` to `%LOCALAPPDATA%\`.
6. **Missing tools** (only if they were removed since the pause): Visual Studio 2022 with MSVC v14.38 and the .NET Framework
   4.8.1 SDK; JDK 25; Python 3.13 + `py -3.13 -m pip install --user numpy Pillow`; Rust:
   `rustup-init.exe -y --default-toolchain 1.91.1 --profile minimal --default-host x86_64-pc-windows-msvc`.

## Check it works

From the repo root, with Satisfactory **closed**:

1. `py -3.13 tools\satiscraftory.py build`: Minecraft mod (Gradle) and the skate library (Rust) build.
2. `py -3.13 tools\satiscraftory.py test skate`: fake-host test, ~50 s; expect "Skate 3 ready", the skate steps,
   "0 'moved wrongly', 0 errors".
3. `tools\build_sml.bat`: Satisfactory mod editor build + package (a few minutes incremental, up to an hour clean).
   Install the zip it names into the game's `Mods\SatisCraftory` (Satisfactory closed). Protocol is v9 on both sides.
4. `Play SatisCraftory.bat`: starts Steam, Satisfactory and Minecraft; F8 in a loaded save switches to Minecraft mode.

## Where the project stood

- Phases 0–3b done (Minecraft player, blocks and Steve in Satisfactory). Phase 4 (combat) paused by the owner in favour
  of the **Skate 3 mode** (DESIGN §16): S0–S3 done and owner-tested (R03–R05 passed): skateboard item, Skate 3 simulation
  (SkateGM's skate-host via `skate/`), keyboard/mouse controls, Skate 3 camera, Steve posed on a 3D board, tricks.
- **Next: S4, grind rails.** Proposed to the owner, not yet chosen: (1) rails detected from geometry edges (port SkateGM's
  lip finder; Minecraft side only), then (2) Satisfactory's conveyor belts, railways and pipes as rails (needs a
  Satisfactory change).
- Backlog: DESIGN §14b (optimization, sign text, crouch edges, fall damage via the pioneer's curve, undead burning).

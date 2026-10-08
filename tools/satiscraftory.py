"""SatisCraftory launcher: one command to start, watch and close both games (and to run fake-host tests).

    py -3.13 tools/satiscraftory.py play            start Satisfactory (and Steam) and Minecraft; Q quits both
    py -3.13 tools/satiscraftory.py stop            close both from anywhere
    py -3.13 tools/satiscraftory.py test skate      a fake-host scenario (Satisfactory must be closed)
    py -3.13 tools/satiscraftory.py build           rebuild what changed (Minecraft mod, skate library)

`Play SatisCraftory.bat` in the repository root runs `play`.

Minecraft starts straight from its launch command (fabric/build/run-client.args, written by Gradle's
writeRunClient task), not through `gradlew runClient`: Gradle only runs when sources changed since the
last build, which saves its startup on every launch. Closing Satisfactory makes Minecraft save and quit on
its own (it follows the link); Q in this window closes Satisfactory the same way its window's X would, so
save your Satisfactory game first.
"""

import argparse
import ctypes
import mmap
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FABRIC = ROOT / "fabric"
RUN_DIR = FABRIC / "run"
ARGS_FILE = FABRIC / "build" / "run-client.args"
LATEST_LOG = RUN_DIR / "logs" / "latest.log"
MC_STDOUT = RUN_DIR / "logs" / "launcher-minecraft.txt"
SKATE = ROOT / "skate"
SKATE_DLL = SKATE / "target" / "release" / "satis_skate.dll"
STEAM = Path(r"C:\Program Files (x86)\Steam\steam.exe")
SATISFACTORY = Path(r"C:\Program Files (x86)\Steam\steamapps\common\Satisfactory\FactoryGameSteam.exe")
SATISFACTORY_GAME = "FactoryGameSteam-Win64-Shipping.exe"
LINK = "Local\\SatisCraftory_v1"
NO_WINDOW = 0x08000000  # CREATE_NO_WINDOW


# ---- processes ------------------------------------------------------------------------------------

def pids(image):
    out = subprocess.run(["tasklist", "/FO", "CSV", "/NH", "/FI", f"IMAGENAME eq {image}"], capture_output=True, text=True).stdout
    return [int(m.group(1)) for m in re.finditer(r'^"[^"]+","(\d+)"', out, re.M)]


def satisfactory_pid():
    found = pids(SATISFACTORY_GAME)
    return found[0] if found else None


class SatisfactoryWatch:
    """Satisfactory is "closed" only after its game process has been gone for a few seconds: while
    starting it replaces its own process once (a new pid), which must not count as closing."""

    def __init__(self, grace=5.0):
        self.grace = grace
        self.gone_since = None

    def closed(self):
        if satisfactory_pid():
            self.gone_since = None
            return False
        if self.gone_since is None:
            self.gone_since = time.time()
        return time.time() - self.gone_since >= self.grace


def minecraft_pids():
    """Minecraft clients of this repository (java processes started from fabric/)."""
    ps = ("Get-CimInstance Win32_Process -Filter \"Name='java.exe' or Name='javaw.exe'\" | "
          "Where-Object { $_.CommandLine -match 'devlaunchinjector' -and $_.CommandLine -match 'minecraft-in-satisfactory' } | "
          "ForEach-Object { $_.ProcessId }")
    out = subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True).stdout
    return [int(x) for x in out.split() if x.isdigit()]


def alive(pid):
    return pid is not None and pid in pids_any(pid)


def pids_any(pid):
    out = subprocess.run(["tasklist", "/FO", "CSV", "/NH", "/FI", f"PID eq {pid}"], capture_output=True, text=True).stdout
    return [int(m.group(1)) for m in re.finditer(r'^"[^"]+","(\d+)"', out, re.M)]


def close_window(pid):
    """Asks a process to close (WM_CLOSE to its windows, like clicking X); no force."""
    subprocess.run(["taskkill", "/PID", str(pid)], capture_output=True)


def kill_tree(pid):
    subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)


def minecraft_frame_counter():
    """Minecraft's frame counter from the link (McState.frameCounter), or None."""
    k32 = ctypes.windll.kernel32
    k32.OpenFileMappingW.restype = ctypes.c_void_p
    h = k32.OpenFileMappingW(4, False, LINK)
    if not h:
        return None
    k32.CloseHandle(ctypes.c_void_p(h))
    try:
        m = mmap.mmap(-1, 0x300, tagname=LINK, access=mmap.ACCESS_READ)
        value = int.from_bytes(m[0x238:0x240], "little")
        m.close()
        return value
    except OSError:
        return None


def linked_minecraft_pid():
    """The Minecraft pid written into the link's header, if the link exists and Minecraft joined it."""
    k32 = ctypes.windll.kernel32
    k32.OpenFileMappingW.restype = ctypes.c_void_p
    h = k32.OpenFileMappingW(4, False, LINK)
    if not h:
        return None
    k32.CloseHandle(ctypes.c_void_p(h))
    try:
        m = mmap.mmap(-1, 0x100, tagname=LINK, access=mmap.ACCESS_READ)
        pid = int.from_bytes(m[0x0C:0x10], "little")
        m.close()
        return pid or None
    except OSError:
        return None


# ---- building -------------------------------------------------------------------------------------

def newest(paths):
    t = 0.0
    for base in paths:
        if base.is_file():
            t = max(t, base.stat().st_mtime)
        elif base.is_dir():
            for f in base.rglob("*"):
                if f.is_file():
                    t = max(t, f.stat().st_mtime)
    return t


def build(force=False):
    """Rebuilds the Minecraft mod (and its launch command) and the skate library if their sources changed."""
    mod_sources = [FABRIC / "src", FABRIC / "build.gradle", FABRIC / "gradle.properties", FABRIC / "settings.gradle"]
    if force or not ARGS_FILE.exists() or newest(mod_sources) > ARGS_FILE.stat().st_mtime:
        print("Building the Minecraft mod (sources changed)...", flush=True)
        t0 = time.time()
        r = subprocess.run([str(FABRIC / "gradlew.bat"), "writeRunClient", "-q"], cwd=FABRIC, capture_output=True, text=True)
        if r.returncode != 0:
            print(r.stdout[-4000:], r.stderr[-4000:])
            sys.exit("Minecraft mod build failed")
        print(f"  built in {time.time() - t0:.0f} s")
    skate_sources = [SKATE / "src", SKATE / "Cargo.toml"]
    if (SKATE / "Cargo.toml").exists() and (force or not SKATE_DLL.exists() or newest(skate_sources) > SKATE_DLL.stat().st_mtime):
        if minecraft_pids():
            print("Skate library changed, but Minecraft is running (it holds the library); not rebuilding it now.")
        else:
            print("Building the skate library (sources changed)...", flush=True)
            wrap = ROOT / "SkateGM" / "gm_skategm" / "build" / "rwrap.exe"
            cargo = Path.home() / ".cargo" / "bin" / "cargo.exe"
            env = dict(os.environ, RUSTC_BOOTSTRAP="1", RUSTC_WRAPPER=str(wrap))
            r = subprocess.run([str(cargo), "build", "--release", "--ignore-rust-version", "--manifest-path", str(SKATE / "Cargo.toml")],
                               env=env, capture_output=True, text=True)
            if r.returncode != 0:
                print(r.stderr[-4000:])
                sys.exit("skate library build failed")


# ---- starting -------------------------------------------------------------------------------------

def start_minecraft(extra_env=None):
    args = ARGS_FILE.read_text(encoding="utf-8").splitlines()
    args += ["--username", os.environ.get("SATISCRAFTORY_USERNAME", "Pioneer")]
    env = dict(os.environ, **(extra_env or {}))
    MC_STDOUT.parent.mkdir(parents=True, exist_ok=True)
    out = open(MC_STDOUT, "w", encoding="utf-8", errors="replace")
    return subprocess.Popen(args, cwd=RUN_DIR, env=env, stdout=out, stderr=subprocess.STDOUT, creationflags=NO_WINDOW)


def start_satisfactory():
    if not pids("steam.exe"):
        print("Starting Steam...", flush=True)
        subprocess.Popen([str(STEAM), "-silent"])
        for _ in range(60):
            time.sleep(1)
            if pids("steamwebhelper.exe"):
                break
        time.sleep(3)
    print("Starting Satisfactory...", flush=True)
    subprocess.Popen([str(SATISFACTORY), "-windowed", "-ResX=1600", "-ResY=900", "-log"])
    for _ in range(60):
        time.sleep(1)
        pid = satisfactory_pid()
        if pid:
            return pid
    sys.exit("Satisfactory didn't start")


def tail(path, lines=15):
    try:
        return "\n".join(Path(path).read_text(encoding="utf-8", errors="replace").splitlines()[-lines:])
    except OSError:
        return ""


# ---- play -----------------------------------------------------------------------------------------

def play(_args):
    build()
    if minecraft_pids():
        sys.exit("Minecraft (SatisCraftory) is already running; use `stop` first.")
    sat = satisfactory_pid() or start_satisfactory()
    watch = SatisfactoryWatch()
    print("Starting Minecraft (in the background)...", flush=True)
    mc = start_minecraft()
    print("\nSatisCraftory is running. F8 in Satisfactory switches to Minecraft mode.\n"
          "  Q  quit both (save your Satisfactory game first)\n"
          "  M  restart Minecraft\n"
          "Closing Satisfactory closes Minecraft too.\n", flush=True)
    import msvcrt
    linked_said = False
    fps_at, fps_frames = time.time(), None
    try:
        while True:
            time.sleep(0.25)
            if watch.closed():
                print("\nSatisfactory closed; Minecraft is saving and closing...", flush=True)
                wait_minecraft(mc, 40)
                break
            code = mc.poll()
            if code is not None:
                print(f"\nMinecraft exited (code {code}). Last lines of its log:\n{tail(LATEST_LOG)}\n")
                print("  M  start Minecraft again    Q  quit Satisfactory too    (any other key: keep Satisfactory only)", flush=True)
                key = msvcrt.getwch().lower()
                if key == "m":
                    mc = start_minecraft()
                    linked_said = False
                    continue
                if key == "q" and satisfactory_pid():
                    close_window(satisfactory_pid())
                break
            if not linked_said and linked_minecraft_pid() == mc.pid:
                print("Minecraft is linked to Satisfactory.", flush=True)
                linked_said = True
            if linked_said and time.time() - fps_at >= 5:
                frames = minecraft_frame_counter()
                if frames is not None and fps_frames is not None and frames > fps_frames:
                    print(f"\r  Minecraft: {(frames - fps_frames) / (time.time() - fps_at):5.1f} fps  ", end="", flush=True)
                fps_at, fps_frames = time.time(), frames
            if msvcrt.kbhit():
                key = msvcrt.getwch().lower()
                if key == "q":
                    stop_both(sat, mc)
                    break
                if key == "m":
                    print("Restarting Minecraft...", flush=True)
                    stop_minecraft(mc)
                    mc = start_minecraft()
                    linked_said = False
    except KeyboardInterrupt:
        stop_both(sat, mc)


def wait_minecraft(mc, seconds):
    """Waits for Minecraft to quit; if it doesn't, asks it to (closing its window saves the world first),
    and only forces it after that."""
    try:
        mc.wait(timeout=seconds)
        return
    except subprocess.TimeoutExpired:
        pass
    print("Minecraft is still running; asking it to close...", flush=True)
    close_window(mc.pid)
    try:
        mc.wait(timeout=30)
    except subprocess.TimeoutExpired:
        print("Minecraft didn't close; stopping it.", flush=True)
        kill_tree(mc.pid)


def stop_minecraft(mc):
    """Minecraft saves and quits when its window is closed."""
    close_window(mc.pid)
    wait_minecraft(mc, 30)


def stop_both(_sat, mc):
    print("\nClosing Satisfactory (Minecraft follows)...", flush=True)
    watch = SatisfactoryWatch(grace=2.0)
    deadline = time.time() + 60
    while not watch.closed() and time.time() < deadline:
        pid = satisfactory_pid()
        if pid:
            close_window(pid)
        time.sleep(1.0)
    if mc is not None:
        wait_minecraft(mc, 40)
    print("Closed.", flush=True)


def stop(_args):
    if not satisfactory_pid() and not minecraft_pids():
        print("Nothing running.")
        return
    watch = SatisfactoryWatch(grace=2.0)
    deadline = time.time() + 60
    while not watch.closed() and time.time() < deadline:
        pid = satisfactory_pid()
        if pid:
            close_window(pid)
        time.sleep(1.0)
    print("Satisfactory closed." if watch.closed() else "Satisfactory didn't close.")
    deadline = time.time() + 40
    while minecraft_pids() and time.time() < deadline:
        time.sleep(0.5)
    for pid in minecraft_pids():
        print(f"Minecraft {pid} is still running; asking it to close...")
        close_window(pid)
    deadline = time.time() + 30
    while minecraft_pids() and time.time() < deadline:
        time.sleep(0.5)
    for pid in minecraft_pids():
        print(f"Minecraft {pid} didn't close; stopping it.")
        kill_tree(pid)
    print("Closed.")


# ---- tests ----------------------------------------------------------------------------------------

SCENARIOS = {
    "skate": {"SATISCRAFTORY_SKATE": "1", "SATISCRAFTORY_FLOOR_RADIUS": "10"},
    "pickup": {"SATISCRAFTORY_PICKUP": "1", "SATISCRAFTORY_SPRINT": "1", "SATISCRAFTORY_SPRINT_KEY": "21", "SATISCRAFTORY_WALK": "3.0"},
    "walk": {},
    "fps": {"SATISCRAFTORY_FPS": "1"},
}


def test(args):
    if satisfactory_pid():
        sys.exit("Satisfactory is running: the fake host would take over its link. Close it first.")
    if minecraft_pids():
        sys.exit("A Minecraft client is running; close it first.")
    build()
    env = dict(SCENARIOS[args.scenario])
    if args.survival:
        env["SATISCRAFTORY_SURVIVAL"] = "1"
    if args.yaw is not None:
        env["SATISCRAFTORY_YAW"] = str(args.yaw)
    if args.scenario == "skate" and not args.no_preload:
        env["SATISCRAFTORY_SKATE_PRELOAD"] = "1"
    for kv in args.env or []:
        k, _, v = kv.partition("=")
        env[k] = v
    out_path = Path(os.environ.get("TEMP", ".")) / f"satiscraftory-test-{args.scenario}.txt"
    t0 = time.time()
    with open(out_path, "w", encoding="utf-8") as out:
        fake = subprocess.Popen([sys.executable, "-u", str(ROOT / "tools" / "fake_satisfactory.py"), str(args.seconds)],
                                env=dict(os.environ, **env), stdout=out, stderr=subprocess.STDOUT)
        time.sleep(0.5)
        mc = start_minecraft(env)
        fake.wait()
    wait_minecraft(mc, 40)
    took = time.time() - t0
    log = LATEST_LOG.read_text(encoding="utf-8", errors="replace") if LATEST_LOG.exists() else ""
    noise = re.compile(r"authlib|[Rr]ealms|user properties|profile properties|sessionserver|SocketTimeout|MinecraftClientHttpException")
    errors = [l for l in log.splitlines() if re.search(r"/ERROR\]|Exception", l) and not noise.search(l)]
    print(f"test {args.scenario}: {took:.0f} s; fake host output: {out_path}")
    for line in Path(out_path).read_text(encoding="utf-8", errors="replace").splitlines():
        if re.match(r"\s+(skate:|fps:|avatar|Minecraft in|Minecraft not|McState|asked|summoning|render messages)", line):
            print(line)
    print(f"Minecraft log: {log.count('moved wrongly')} 'moved wrongly', {len(errors)} errors")
    for l in errors[:8]:
        print("  " + l[:200])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("play").set_defaults(fn=play)
    sub.add_parser("stop").set_defaults(fn=stop)
    b = sub.add_parser("build")
    b.add_argument("--force", action="store_true")
    b.set_defaults(fn=lambda a: build(a.force))
    t = sub.add_parser("test")
    t.add_argument("scenario", choices=sorted(SCENARIOS))
    t.add_argument("--survival", action="store_true")
    t.add_argument("--yaw", type=float)
    t.add_argument("--seconds", type=float, default=240)
    t.add_argument("--no-preload", action="store_true", help="skate: load Skate 3 on first use, as in play")
    t.add_argument("--env", action="append", help="extra NAME=VALUE for both processes")
    t.set_defaults(fn=test)
    a = p.parse_args()
    a.fn(a)


if __name__ == "__main__":
    main()

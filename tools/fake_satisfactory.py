"""Stand-in for the Satisfactory SML mod, for testing the Minecraft mod without Satisfactory.

Creates the shared mapping (protocol v1), says "in game" with the pioneer at a fixed spot, asks
Minecraft to teleport there, then prints Minecraft's reported player state (in Minecraft and
Unreal coordinates) and any events it sends.

    python tools/fake_satisfactory.py [seconds]

Start it before or after `fabric\\gradlew runClient`; Minecraft links within a second.
"""

import ctypes
import mmap
import os
import struct
import sys
import time

MAGIC = 0x43544153  # "SATC"
VERSION = 9
NAME = os.environ.get("SATISCRAFTORY_LINK", "Local\\SatisCraftory_v1")
OFF_HOST = 0x100
OFF_MC = 0x200
OFF_IN = 0x1000
OFF_EVENTS = 0x17000
OFF_COL = 0x20000
COL_BYTES = 32 << 20
OFF_PIX = OFF_COL + COL_BYTES
SLOT = 3840 * 2160 * 4
OFF_RENDER = OFF_PIX + SLOT * 3
SIZE = OFF_RENDER + (64 << 20)

HOST_IN_GAME = 1
HOST_MC_MODE = 1 << 3
UNITS_PER_BLOCK = 100.0

# Pioneer spawn-ish spot (MC coords): any point works for Phase 0.
PIONEER = (-1000.5, 120.0, 2000.5)

k32 = ctypes.windll.kernel32
k32.GetTickCount64.restype = ctypes.c_uint64


def mc_to_ue(x, y, z):
    return x * UNITS_PER_BLOCK, z * UNITS_PER_BLOCK, y * UNITS_PER_BLOCK


class Link:
    def __init__(self):
        # Never take over a live link: if the mapping exists, the real Satisfactory (or another fake) owns it.
        k32.OpenFileMappingW.restype = ctypes.c_void_p
        existing = k32.OpenFileMappingW(4, False, NAME)  # FILE_MAP_READ
        if existing:
            k32.CloseHandle(ctypes.c_void_p(existing))
            sys.exit(f"fake Satisfactory: {NAME} already exists (Satisfactory running?); refusing to start")
        self.m = mmap.mmap(-1, SIZE, tagname=NAME)
        for off, n in ((0, 0x100), (OFF_HOST, 0x40), (OFF_MC, 0x100), (OFF_IN, 0x80), (OFF_EVENTS, 0x80)):
            self.m[off:off + n] = bytes(n)
        struct.pack_into("<IIII", self.m, 0, MAGIC, VERSION, os.getpid(), 0)
        self.seq = 0
        self.teleport_seq = 1
        self.front = 2
        self.render_counts = {}
        self.last_avatar = None
        self.last_scene = None
        self.summary_at = None
        self.m[OFF_RENDER:OFF_RENDER + 0x80] = bytes(0x80)
        self.m[0x300:0x400] = bytes(0x100)

    def heartbeat(self):
        struct.pack_into("<Q", self.m, 0x10, k32.GetTickCount64())

    def write_host(self, x, y, z, yaw=float(os.environ.get("SATISCRAFTORY_YAW", "0")), pitch=0.0):
        self.seq += 1  # odd: writing
        struct.pack_into("<I", self.m, OFF_HOST, self.seq)
        struct.pack_into("<IIIdddffIIIf", self.m, OFF_HOST + 4,
                         HOST_IN_GAME | HOST_MC_MODE, 0x5A71, 1, x, y, z, yaw, pitch,
                         self.teleport_seq, 1280, 720, 12.0)
        self.seq += 1  # even: done
        struct.pack_into("<I", self.m, OFF_HOST, self.seq)

    def read_mc(self):
        for _ in range(100):
            s1 = struct.unpack_from("<I", self.m, OFF_MC)[0]
            if s1 & 1:
                continue
            flags, x, y, z, yaw, pitch, eye = struct.unpack_from("<IdddfffI", self.m, OFF_MC + 4)[:7]
            ack = struct.unpack_from("<I", self.m, OFF_MC + 0x30)[0]
            frame = struct.unpack_from("<Q", self.m, OFF_MC + 0x38)[0]
            if struct.unpack_from("<I", self.m, OFF_MC)[0] == s1:
                return flags, x, y, z, yaw, pitch, eye, ack, frame
        return None

    # ---- collision ring: a flat floor at the pioneer's feet plus a 30-degree ramp to the east ----
    COL_DATA = COL_BYTES - 0x80

    def write_col(self, typ, payload):
        msg = (8 + len(payload) + 7) & ~7
        head = struct.unpack_from("<Q", self.m, OFF_COL)[0]
        while True:
            tail = struct.unpack_from("<Q", self.m, OFF_COL + 0x40)[0]
            pos = head % self.COL_DATA
            pad = self.COL_DATA - pos if pos + msg > self.COL_DATA else 0
            if self.COL_DATA - (head - tail) >= msg + pad:
                break
            time.sleep(0.001)
        if pad:
            struct.pack_into("<II", self.m, OFF_COL + 0x80 + pos, 0, 0)
            head += pad
            pos = 0
        struct.pack_into("<II", self.m, OFF_COL + 0x80 + pos, typ, len(payload))
        self.m[OFF_COL + 0x80 + pos + 8:OFF_COL + 0x80 + pos + 8 + len(payload)] = payload
        struct.pack_into("<Q", self.m, OFF_COL, head + msg)

    def send_world(self, px, py, pz, radius=int(os.environ.get("SATISCRAFTORY_FLOOR_RADIUS", "3"))):
        """Regions of 8 blocks: floor at py, plus a ramp rising +X from px+4."""
        import math
        self.write_col(1, struct.pack("<I", 1))  # clear, epoch 1
        r0x, r0y, r0z = math.floor(px / 8), math.floor(py / 8), math.floor(pz / 8)
        slope = math.tan(math.radians(30))
        for rx in range(r0x - radius, r0x + radius + 1):
            for rz in range(r0z - radius, r0z + radius + 1):
                for ry in range(r0y - 2, r0y + 2):
                    x0, y0, z0 = rx * 8, ry * 8, rz * 8
                    tris = []
                    if y0 <= py < y0 + 8:
                        a, b, c, d = (x0, py, z0), (x0 + 8, py, z0), (x0 + 8, py, z0 + 8), (x0, py, z0 + 8)
                        tris += [a + b + c, a + c + d]
                    # ramp: y = py + (x - (px+4)) * slope for x in [px+4, px+12], z in [pz-2, pz+2]
                    rs, re = px + 4, px + 12
                    lo, hi = max(x0, rs), min(x0 + 8, re)
                    if lo < hi and z0 < pz + 2 and z0 + 8 > pz - 2:
                        ya, yb = py + (lo - rs) * slope, py + (hi - rs) * slope
                        if y0 - 1 <= max(ya, yb) and min(ya, yb) < y0 + 9:
                            za, zb = max(z0, pz - 2), min(z0 + 8, pz + 2)
                            a, b, c, d = (lo, ya, za), (hi, yb, za), (hi, yb, zb), (lo, ya, zb)
                            tris += [a + b + c, a + c + d]
                    hdr = struct.pack("<iiiiiiII", x0, y0, z0, x0 + 7, y0 + 7, z0 + 7, 1, len(tris))
                    self.write_col(3, hdr + b"".join(struct.pack("<9fI", *t, 0) for t in tris))
                    blocks = []
                    if y0 <= py < y0 + 8:
                        by = math.floor(py)
                        sub = min(7, int((py - by) * 8))
                        layer = (1 << 64) - 1
                        for bx in range(x0, x0 + 8):
                            for bz in range(z0, z0 + 8):
                                bits = [0] * 8
                                bits[sub] = layer
                                blocks.append(struct.pack("<iiiI8Q", bx, by, bz, 0, *bits))
                    self.write_col(2, struct.pack("<iiiiiiII", x0, y0, z0, x0 + 7, y0 + 7, z0 + 7, 1, len(blocks)) + b"".join(blocks))

    def push_input(self, typ, code, a=0, b=0, c=0):
        head = struct.unpack_from("<Q", self.m, OFF_IN)[0]
        struct.pack_into("<HHiii", self.m, OFF_IN + 0x80 + (head % 4096) * 16, typ, code, a, b, c)
        struct.pack_into("<Q", self.m, OFF_IN, head + 1)

    def save_overlay(self, path):
        """Takes the newest overlay frame (triple buffer, as the C++ side) and writes it as a PNG."""
        import zlib
        OFF_OVL, OFF_OVL_HDR = 0x300, 0x340
        state = struct.unpack_from("<I", self.m, OFF_OVL)[0]
        if not state & 4:
            return False
        struct.pack_into("<I", self.m, OFF_OVL, self.front)
        self.front = state & 3
        w, h, flags = struct.unpack_from("<III", self.m, OFF_OVL_HDR + 0x40 * self.front)
        base = OFF_PIX + SLOT * self.front
        raw = bytearray()
        rows = range(h - 1, -1, -1) if flags & 1 else range(h)
        alpha_px = 0
        for y in rows:
            row = self.m[base + y * w * 4: base + (y + 1) * w * 4]
            alpha_px += sum(1 for i in range(3, len(row), 4 * 16) if row[i])
            raw += b"\x00" + row
        def chunk(tag, data):
            return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b"")
        open(path, "wb").write(png)
        print(f"  saved overlay {w}x{h} to {path} (~{alpha_px * 16} non-transparent pixels)")
        return True

    def drain_render(self):
        """Consumes the render ring; reports what arrived (counts per type, the latest avatar)."""
        RR_DATA = (64 << 20) - 0x80
        head = struct.unpack_from("<Q", self.m, OFF_RENDER)[0]
        tail = struct.unpack_from("<Q", self.m, OFF_RENDER + 0x40)[0]
        while tail < head:
            pos = tail % RR_DATA
            typ, size = struct.unpack_from("<II", self.m, OFF_RENDER + 0x80 + pos)
            if typ == 0:
                tail += RR_DATA - pos
                continue
            body = OFF_RENDER + 0x80 + pos + 8
            self.render_counts[typ] = self.render_counts.get(typ, 0) + 1
            if typ == 1:
                w, h = struct.unpack_from("<II", self.m, body)
                print(f"  render: atlas {w}x{h}")
            elif typ == 4:
                tid, w, h = struct.unpack_from("<III", self.m, body)
                print(f"  render: texture {tid} {w}x{h}")
            elif typ == 2:
                sx, sy, sz, nv = struct.unpack_from("<iiiI", self.m, body)
                glow = max((struct.unpack_from("<I", self.m, body + 16 + i * 32 + 28)[0] >> 8) & 0xF for i in range(nv)) if nv else 0
                print(f"  render: section {sx} {sy} {sz}: {nv} vertices, brightest emitter {glow}")
            elif typ == 8:
                sx, sy, sz, n = struct.unpack_from("<iiiI", self.m, body)
                print(f"  render: lights {sx} {sy} {sz}: {n}")
            elif typ == 10:
                sx, sy, sz, n = struct.unpack_from("<iiiI", self.m, body)
                print(f"  render: solids {sx} {sy} {sz}: {n} blocks")
            elif typ == 6:
                nb, nv = struct.unpack_from("<II", self.m, body + 24)
                self.last_scene = (nb, nv)
            elif typ == 5:
                nb, nv = struct.unpack_from("<II", self.m, body)
                if nb and nv:
                    vs = body + 16 + nb * 16
                    xs, ys, zs = [], [], []
                    for i in range(nv):
                        x, y, z = struct.unpack_from("<3f", self.m, vs + i * 32)
                        xs.append(x); ys.append(y); zs.append(z)
                    self.last_avatar = (nb, nv, max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs), min(ys))
                    batches = [struct.unpack_from("<IIII", self.m, body + 16 + i * 16) for i in range(nb)]
                    tris = []
                    for tex, first, count, _flags in batches:
                        for i in range(first, first + count):
                            x, y, z, u, v, color = struct.unpack_from("<5fI", self.m, vs + i * 32)
                            tris.append((x, y, z, tex))
                    self.last_avatar_raw = tris
            tail += (8 + size + 7) & ~7
        struct.pack_into("<Q", self.m, OFF_RENDER + 0x40, tail)

    def type_command(self, text):
        """Opens Minecraft's chat (T), types text through the input ring, presses Enter."""
        def pump(frames):
            for _ in range(frames):
                self.heartbeat()
                self.write_host(*PIONEER)
                self.drain_render()
                time.sleep(1 / 60)
        self.push_input(1, 23, 1); self.push_input(1, 23, 0)  # T
        pump(20)
        for ch in text:
            self.push_input(5, 0, ord(ch))
        pump(10)
        self.push_input(1, 40, 1); self.push_input(1, 40, 0)  # Enter
        pump(30)

    def drain_events(self):
        head = struct.unpack_from("<Q", self.m, OFF_EVENTS)[0]
        tail = struct.unpack_from("<Q", self.m, OFF_EVENTS + 0x40)[0]
        while tail < head:
            typ, ident, a, b, c, d, flags = struct.unpack_from("<IIffffI", self.m, OFF_EVENTS + 0x80 + (tail % 512) * 32)
            print(f"  event from Minecraft: type={typ} id={ident} a={a:.2f} b={b:.2f} c={c:.2f} d={d:.2f} flags={flags:#x}")
            tail += 1
        struct.pack_into("<Q", self.m, OFF_EVENTS + 0x40, tail)


LATEST_LOG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fabric", "run", "logs", "latest.log")


def wait_log(link, text, timeout):
    """Pumps until Minecraft's log contains `text` (written after this run started) or `timeout` passes."""
    start = time.time()
    while time.time() - start < timeout:
        try:
            if os.path.getmtime(LATEST_LOG) >= RUN_STARTED and text in open(LATEST_LOG, encoding="utf-8", errors="replace").read():
                return time.time() - start
        except OSError:
            pass
        pump(link, 0.25)
    return None


def pump(link, seconds):
    end = time.time() + seconds
    while time.time() < end:
        link.heartbeat(); link.write_host(*PIONEER); link.drain_render(); time.sleep(1 / 60)


def watch(link, seconds, label, last=[None]):
    """Pumps for `seconds`, printing Minecraft's player position each new tick."""
    end = time.time() + seconds
    while time.time() < end:
        link.heartbeat(); link.write_host(*PIONEER); link.drain_render()
        q = struct.unpack_from("<q", link.m, OFF_MC + 0x68)[0]
        if q != last[0]:
            last[0] = q
            px_, py_, pz_, cx_, cy_, cz_ = struct.unpack_from("<6d", link.m, OFF_MC + 0x70)
            step = ((cx_ - px_) ** 2 + (cz_ - pz_) ** 2) ** 0.5
            print(f"    {label:>8} pos ({cx_:9.2f} {cy_:7.2f} {cz_:9.2f}) step {step:5.3f} ({step * 20:5.2f} m/s)")
        time.sleep(1 / 240)


def dump_avatar(link, name):
    """Writes the latest avatar's vertices (x y z texture, three per triangle) to %TEMP%/<name>.json."""
    import json
    raw = getattr(link, "last_avatar_raw", None)
    out = os.path.join(os.environ.get("TEMP", "."), name + ".json")
    with open(out, "w") as f:
        json.dump(raw or [], f)
    print(f"  avatar dump {out}: {len(raw or []) // 3} triangles; {link.last_avatar}")


def fps_scenario(link, seconds=10.0, host_hz=144.0):
    """SATISCRAFTORY_FPS=1: Satisfactory frames at host_hz for `seconds`; reports Minecraft's frame rate and gaps."""
    print(f"  fps: host at {host_hz:.0f} Hz for {seconds:.0f} s")
    gaps, last_frame, last_t = [], None, None
    t_end = time.time() + seconds
    next_frame = time.perf_counter()
    first = None
    while time.time() < t_end:
        link.heartbeat(); link.write_host(*PIONEER); link.drain_render()
        f = struct.unpack_from("<Q", link.m, OFF_MC + 0x38)[0]
        now = time.perf_counter()
        if first is None:
            first = (f, now)
        if f != last_frame:
            if last_t is not None:
                gaps.append((now - last_t) * 1000)
            last_frame, last_t = f, now
        next_frame += 1.0 / host_hz
        while time.perf_counter() < next_frame:
            pass
    frames = last_frame - first[0]
    gaps.sort()
    print(f"  fps: Minecraft {frames / (last_t - first[1]):.1f} fps; frame gap ms median {gaps[len(gaps)//2]:.1f} p90 {gaps[int(len(gaps)*0.9)]:.1f} max {gaps[-1]:.1f}")


def skate_scenario(link):
    """SATISCRAFTORY_SKATE=1: skateboard in hand, use it (loads Skate 3), use again (step on), push, ollie, step off."""
    if os.environ.get("SATISCRAFTORY_SURVIVAL") == "1":
        print("  skate: survival")
        link.type_command("/gamemode survival")
        link.type_command("/data get entity @s playerGameType")
    print("  skate: skateboard into the main hand")
    link.type_command("/item replace entity @s weapon.mainhand with satiscraftory:skateboard")
    pump(link, 1.0)
    if os.environ.get("SATISCRAFTORY_SKATE_PRELOAD") is None:
        print("  skate: right-click (starts loading Skate 3)")
        link.push_input(2, 3, 1); pump(link, 0.1); link.push_input(2, 3, 0)
    waited = wait_log(link, "Skate 3 loaded", 60)
    print(f"  skate: Skate 3 ready after {waited:.1f} s" if waited is not None else "  skate: Skate 3 didn't load in 60 s")
    pump(link, 0.3)
    print("  skate: right-click (step on)")
    link.push_input(2, 3, 1); pump(link, 0.1); link.push_input(2, 3, 0)
    watch(link, 1.0, "on")
    dump_avatar(link, "avatar_standing")
    for k in range(4):
        link.push_input(1, 26, 1); watch(link, 0.25, "push"); link.push_input(1, 26, 0); watch(link, 0.75, "roll")
    dump_avatar(link, "avatar_rolling")
    print("  skate: Space (ollie)")
    link.push_input(1, 44, 1); watch(link, 0.1, "ollie"); link.push_input(1, 44, 0); watch(link, 0.35, "ollie")
    dump_avatar(link, "avatar_air")
    watch(link, 1.05, "ollie")
    cam = struct.unpack_from("<If3d2f", link.m, OFF_MC + 0xC0)
    print(f"  McState camera: mode {cam[0]} pos ({cam[2]:.2f} {cam[3]:.2f} {cam[4]:.2f}) yaw {cam[5]:.1f} pitch {cam[6]:.1f}")
    print("  skate: D (steer right) for 1 s")
    link.push_input(1, 7, 1); watch(link, 1.0, "steer"); link.push_input(1, 7, 0)
    print("  skate: F (step off)")
    link.push_input(1, 9, 1); watch(link, 0.1, "off"); link.push_input(1, 9, 0); watch(link, 3.0, "off")


RUN_STARTED = time.time()


def main():
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 120.0
    link = Link()
    print(f"fake Satisfactory: mapping {NAME} ({SIZE >> 20} MB) up, pid {os.getpid()}; pioneer at MC {PIONEER}")
    end = time.time() + seconds
    last_print = 0.0
    sent_world = False
    walk_at = None
    shot_at = None
    avatar_at = None
    settle_from = None
    while time.time() < end:
        if settle_from is not None:
            st = link.read_mc()
            arrived = st is not None and (st[0] & 1) and st[7] == link.teleport_seq
            if arrived or time.time() - settle_from > 40:
                print(f"  Minecraft {'in its world' if arrived else 'not ready (timeout)'} after {time.time() - settle_from:.1f} s")
                settle_from = None
                walk_at = time.time() + float(os.environ.get("SATISCRAFTORY_SETTLE", "2"))
        if not sent_world and struct.unpack_from("<I", link.m, 0x0C)[0]:
            link.heartbeat()
            link.send_world(*PIONEER)
            sent_world = True
            print("  sent collision: floor at y=%.1f and a ramp rising east" % PIONEER[1])
            walk_at = None
            settle_from = time.time()  # wait until Minecraft is in its world, at the pioneer
        if sent_world and walk_at and time.time() >= walk_at and os.environ.get("SATISCRAFTORY_FPS") == "1":
            walk_at = None
            fps_scenario(link)
            end = time.time() + 1
        if sent_world and walk_at and time.time() >= walk_at and os.environ.get("SATISCRAFTORY_SKATE") == "1":
            walk_at = None
            skate_scenario(link)
            end = time.time() + 2  # done: let Minecraft go
        if sent_world and walk_at and time.time() >= walk_at:
            if os.environ.get("SATISCRAFTORY_PICKUP") == "1":
                # Diamonds on the path ahead (no pickup delay); walking over them should collect all.
                if os.environ.get("SATISCRAFTORY_PICKUP_STONE") == "1":
                    link.type_command("/fill ~-2 ~-1 ~1 ~2 ~-1 ~14 minecraft:stone")
                link.type_command('/summon minecraft:item ~ ~0.5 ~ {Item:{id:"minecraft:emerald",count:1},PickupDelay:0}')
                print("  summoning 5 diamonds ahead (and an emerald at the feet)")
                for k in range(5):
                    link.type_command('/summon minecraft:item ~%.1f ~0.5 ~%d {Item:{id:"minecraft:diamond",count:1},PickupDelay:0}' % ((k % 3 - 1) * 0.6, 2 + 2 * k))
                link.type_command("/clear @s minecraft:diamond")
                for _ in range(180):
                    link.heartbeat(); link.write_host(*PIONEER); link.drain_render(); time.sleep(1 / 60)
            print("  holding W (forward, +Z at yaw 0)")
            sprint = os.environ.get("SATISCRAFTORY_SPRINT") == "1"
            sprint_key = int(os.environ.get("SATISCRAFTORY_SPRINT_KEY", "224"))
            if sprint:
                link.push_input(1, sprint_key, 1)  # sprint key (SDL scancode; Left Ctrl 224, R 21)
                for _ in range(12):  # let Minecraft see Ctrl down for a few frames first
                    link.heartbeat()
                    link.write_host(*PIONEER)
                    time.sleep(1 / 60)
            link.push_input(1, 26, 1)
            # SATISCRAFTORY_SNEAK=<seconds>: hold Left Shift (crouch; a slide if sprinting) from then on.
            sneak = os.environ.get("SATISCRAFTORY_SNEAK")
            sneak_at = time.time() + float(sneak) if sneak else None
            t_end = time.time() + float(os.environ.get("SATISCRAFTORY_WALK", "1.5"))
            t0 = time.time()
            last_q = None
            while time.time() < t_end:
                if sneak_at and time.time() >= sneak_at:
                    print("    crouch (Left Shift) down")
                    link.push_input(1, 225, 1)
                    sneak_at = None
                link.heartbeat()
                link.write_host(*PIONEER)
                q = struct.unpack_from("<q", link.m, OFF_MC + 0x68)[0]
                if q != last_q:
                    last_q = q
                    px_, py_, pz_, cx_, cy_, cz_ = struct.unpack_from("<6d", link.m, OFF_MC + 0x70)
                    print(f"    t={time.time() - t0:5.2f}s tick: z {pz_:.3f} -> {cz_:.3f} (step {cz_ - pz_:.3f}) y {cy_:.2f}")
                time.sleep(1 / 240)
            link.push_input(1, 26, 0)
            if sneak:
                link.push_input(1, 225, 0)
            if sprint:
                link.push_input(1, sprint_key, 0)
            walk_at = None
            print("  released W")
            if os.environ.get("SATISCRAFTORY_PICKUP") == "1":
                for _ in range(60):
                    link.heartbeat(); link.write_host(*PIONEER); link.drain_render(); time.sleep(1 / 60)
                link.type_command("/clear @s minecraft:diamond 0")
                link.type_command("/clear @s minecraft:emerald 0")
                link.type_command("/data get entity @s Pos")
                link.type_command("/execute as @e[type=minecraft:item] run data get entity @s Pos")
                link.type_command("/execute as @e[type=minecraft:item] run data get entity @s PickupDelay")
                print("  asked how many diamonds the player has (see Minecraft's log: [CHAT])")
                end = time.time() + 3  # done
            shot_at = time.time() + 2.0
        if sent_world and shot_at and time.time() >= shot_at:
            out = os.environ.get("SATISCRAFTORY_OVERLAY_PNG", os.path.join(os.environ.get("TEMP", "."), "overlay.png"))
            if link.save_overlay(out):
                shot_at = None
                if os.environ.get("SATISCRAFTORY_F5") == "1":
                    print("  pressing F5 (third person)")
                    link.push_input(1, 62, 1)
                    link.push_input(1, 62, 0)
                    avatar_at = time.time() + 3.0
        if os.environ.get("SATISCRAFTORY_SETBLOCK") == "1" and shot_at is None and sent_world and not getattr(link, "placed", False) and walk_at is None and link.render_counts.get(1):
            link.placed = True
            print("  typing /setblock commands")
            link.type_command("/setblock ~2 ~ ~ minecraft:stone")
            link.type_command("/setblock ~2 ~1 ~ minecraft:glass")
            link.type_command("/setblock ~2 ~2 ~ minecraft:oak_leaves")
            link.type_command("/setblock ~2 ~3 ~ minecraft:torch")
            link.type_command("/summon minecraft:pig ~3 ~ ~2")
            link.summary_at = time.time() + 4.0
        if link.summary_at and time.time() >= link.summary_at:
            link.summary_at = None
            print(f"  render messages so far: {link.render_counts}; last scene: {link.last_scene}")
        if avatar_at and time.time() >= avatar_at:
            avatar_at = None
            print(f"  render messages so far: {link.render_counts}")
            if link.last_avatar:
                nb, nv, dx, dy, dz, y0 = link.last_avatar
                print(f"  avatar: {nb} batches, {nv} vertices, size {dx:.2f} x {dy:.2f} x {dz:.2f} blocks, lowest y {y0:.2f}")
            else:
                print("  avatar: none received")
        link.heartbeat()
        link.write_host(*PIONEER)
        link.drain_events()
        link.drain_render()
        now = time.time()
        if now - last_print > 1.0:
            last_print = now
            mc_pid = struct.unpack_from("<I", link.m, 0x0C)[0]
            st = link.read_mc()
            if not mc_pid:
                print("  waiting for Minecraft...")
            elif st:
                flags, x, y, z, yaw, pitch, eye, ack, frame = st
                ux, uy, uz = mc_to_ue(x, y, z)
                print(f"  MC pid {mc_pid} frame {frame} flags {flags:#04x} ack {ack}: "
                      f"MC ({x:.2f}, {y:.2f}, {z:.2f}) yaw {yaw:.1f} pitch {pitch:.1f} eye {eye:.2f} "
                      f"-> UE ({ux:.0f}, {uy:.0f}, {uz:.0f}) yaw {yaw + 90:.1f}")
        time.sleep(1 / 60)


if __name__ == "__main__":
    main()

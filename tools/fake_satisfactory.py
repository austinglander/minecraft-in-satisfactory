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
VERSION = 2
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
        self.m = mmap.mmap(-1, SIZE, tagname=NAME)
        for off, n in ((0, 0x100), (OFF_HOST, 0x40), (OFF_MC, 0x100), (OFF_IN, 0x80), (OFF_EVENTS, 0x80)):
            self.m[off:off + n] = bytes(n)
        struct.pack_into("<IIII", self.m, 0, MAGIC, VERSION, os.getpid(), 0)
        self.seq = 0
        self.teleport_seq = 1

    def heartbeat(self):
        struct.pack_into("<Q", self.m, 0x10, k32.GetTickCount64())

    def write_host(self, x, y, z, yaw=0.0, pitch=0.0):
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

    def send_world(self, px, py, pz, radius=3):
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

    def drain_events(self):
        head = struct.unpack_from("<Q", self.m, OFF_EVENTS)[0]
        tail = struct.unpack_from("<Q", self.m, OFF_EVENTS + 0x40)[0]
        while tail < head:
            typ, ident, a, b, c, d, flags = struct.unpack_from("<IIffffI", self.m, OFF_EVENTS + 0x80 + (tail % 512) * 32)
            print(f"  event from Minecraft: type={typ} id={ident} a={a:.2f} b={b:.2f} c={c:.2f} d={d:.2f} flags={flags:#x}")
            tail += 1
        struct.pack_into("<Q", self.m, OFF_EVENTS + 0x40, tail)


def main():
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 120.0
    link = Link()
    print(f"fake Satisfactory: mapping {NAME} ({SIZE >> 20} MB) up, pid {os.getpid()}; pioneer at MC {PIONEER}")
    end = time.time() + seconds
    last_print = 0.0
    sent_world = False
    walk_at = None
    while time.time() < end:
        if not sent_world and struct.unpack_from("<I", link.m, 0x0C)[0]:
            link.heartbeat()
            link.send_world(*PIONEER)
            sent_world = True
            print("  sent collision: floor at y=%.1f and a ramp rising east" % PIONEER[1])
            walk_at = time.time() + 15.0  # after Minecraft has opened its world
        if sent_world and walk_at and time.time() >= walk_at:
            print("  holding W (forward, +Z at yaw 0) for 1.5 s")
            sprint = os.environ.get("SATISCRAFTORY_SPRINT") == "1"
            sprint_key = int(os.environ.get("SATISCRAFTORY_SPRINT_KEY", "224"))
            if sprint:
                link.push_input(1, sprint_key, 1)  # sprint key (SDL scancode; Left Ctrl 224, R 21)
                for _ in range(12):  # let Minecraft see Ctrl down for a few frames first
                    link.heartbeat()
                    link.write_host(*PIONEER)
                    time.sleep(1 / 60)
            link.push_input(1, 26, 1)
            t_end = time.time() + 1.5
            t0 = time.time()
            last_q = None
            while time.time() < t_end:
                link.heartbeat()
                link.write_host(*PIONEER)
                q = struct.unpack_from("<q", link.m, OFF_MC + 0x68)[0]
                if q != last_q:
                    last_q = q
                    px_, py_, pz_, cx_, cy_, cz_ = struct.unpack_from("<6d", link.m, OFF_MC + 0x70)
                    print(f"    t={time.time() - t0:5.2f}s tick: z {pz_:.3f} -> {cz_:.3f} (step {cz_ - pz_:.3f}) y {cy_:.2f}")
                time.sleep(1 / 240)
            link.push_input(1, 26, 0)
            if sprint:
                link.push_input(1, sprint_key, 0)
            walk_at = None
            print("  released W")
        link.heartbeat()
        link.write_host(*PIONEER)
        link.drain_events()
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

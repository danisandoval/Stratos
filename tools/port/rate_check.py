"""D0007's checks 4 and 5 from two runs' cars.bin: a 30 Hz run against a 60 Hz one, by race frame counter.

Usage: py -I tools/port/rate_check.py <30 run dir> <60 run dir> [--ticks N]
Both runs log cars.bin (stratos run --cars-log): one record per change of the race frame counter 0x060AA168, the
counter (4 bytes, big-endian), then 0x060B0000..0x060B3FFF. At tick 60 the counter goes up on the even sub-step, so
the records pair tick for tick. Prints:
- rest: the player car's height and suspension (+28, +60..+72) and attitude on the grid, both runs;
- the run from the first moving tick: speed +148, gear +176, engine speed +140 >> 16 and the distance covered (XZ,
  units), both runs; with tools/oracle/inputs/rate_brake.inp this includes the braking;
- the other objects (0x060B0600 + 0x400 k) by their step callback, with the distance each covers in both runs.
Checks 2 (the full step) uses tools/oracle/carcmp.py on the two run directories.
"""
import argparse
import math
import struct

REC = 4 + 0x4000


def load(path):
    data = open(path + "/cars.bin", "rb").read()
    out = {}
    for i in range(0, len(data) - REC + 1, REC):
        c = struct.unpack(">I", data[i:i + 4])[0]
        out.setdefault(c, data[i + 4:i + REC])
    return out


def word(r, o):
    return struct.unpack(">i", r[o:o + 4])[0]


def half(r, o):
    return struct.unpack(">h", r[o:o + 2])[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run30")
    ap.add_argument("run60")
    ap.add_argument("--ticks", type=int, default=320)
    args = ap.parse_args()
    a, b = load(args.run30), load(args.run60)
    common = sorted(set(a) & set(b))
    print("common counters: %d" % len(common))

    keys = (28, 60, 64, 68, 72, 12, 20)
    rest = [c for c in common if word(a[c], 148) == 0 and word(b[c], 148) == 0]
    print("rest (y, suspension +60..+72, pitch, roll), 30 | 60:")
    for c in rest[::max(1, len(rest) // 6)][:7]:
        print("  %5d  %s | %s" % (c, [word(a[c], k) for k in keys], [word(b[c], k) for k in keys]))

    moving = [c for c in common if word(a[c], 148) > 0 or word(b[c], 148) > 0]
    if moving:
        s0 = moving[0]
        print("from counter %d: tick, speed 30 / 60, gear, engine, distance 30 / 60" % s0)

        def dist(log, c):
            return math.hypot(word(log[c], 24) - word(log[s0], 24), word(log[c], 32) - word(log[s0], 32)) / 65536

        for c in moving[:args.ticks:10]:
            print("  %4d  %7d %7d  %d %d  %5d %5d  %7.1f %7.1f" % (
                c - s0, word(a[c], 148), word(b[c], 148), half(a[c], 176), half(b[c], 176),
                word(a[c], 140) >> 16, word(b[c], 140) >> 16, dist(a, c), dist(b, c)))

    if len(common) > 1:
        lo, hi = common[0], common[-1]
        print("other objects, counters %d-%d: step callback, distance 30 / 60" % (lo, hi))
        for k in range(8):
            base = 0x600 + 0x400 * k
            total = []
            for log in (a, b):
                d = 0.0
                for c in range(lo, hi):
                    if c in log and c + 1 in log:
                        p, q = log[c], log[c + 1]
                        d += math.hypot(word(q, base + 24) - word(p, base + 24),
                                        word(q, base + 32) - word(p, base + 32)) / 65536
                total.append(d)
            step = struct.unpack(">I", a[lo][base:base + 4])[0]
            if step or total[0] or total[1]:
                print("  0x%08X  %08x  %8.1f %8.1f" % (0x060B0600 + 0x400 * k, step, total[0], total[1]))


if __name__ == "__main__":
    main()

"""Compares a race with its replay in one run's cars.bin (D0007: replays at tick 60).

Usage: py -I tools/port/replay_check.py <run dir> [--race N] [--replay M]
The run logs cars.bin (stratos run --cars-log): one record per change of the race frame counter 0x060AA168, the
counter (4 bytes, big-endian), then 0x060B0000..0x060B3FFF. Races are split where the counter goes down. Race N
(default 1) is the recorded drive, race M (default 2) its replay. For each counter both logged it compares the player
car 0x060B0000: position +0x18 / +0x1C / +0x20, the angles +0x24 / +0x28 / +0x2C and the speed +0x94. It prints
the counter the car starts moving at in each (+0x0A becomes 1), the counters compared, how many are equal, the first
that differs and the largest position difference (course units).
"""
import argparse
import math
import struct

REC = 4 + 0x4000


def races(path):
    data = open(path, "rb").read()
    out, cur, last = [], {}, None
    for i in range(0, len(data) - REC + 1, REC):
        c = struct.unpack(">I", data[i:i + 4])[0]
        if last is not None and c < last:
            out.append(cur)
            cur = {}
        cur[c] = data[i + 4:i + REC]
        last = c
    if cur:
        out.append(cur)
    return out


def s32(rec, off):
    return struct.unpack(">i", rec[off:off + 4])[0]


def s16(rec, off):
    return struct.unpack(">h", rec[off:off + 2])[0]


def start(race):
    for c in sorted(race):
        if s16(race[c], 0x0A) == 1:
            return c
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--race", type=int, default=1)
    ap.add_argument("--replay", type=int, default=2)
    a = ap.parse_args()
    rs = races(a.run + "/cars.bin")
    print("races in cars.bin: %d" % len(rs))
    if len(rs) < max(a.race, a.replay):
        return
    r, p = rs[a.race - 1], rs[a.replay - 1]
    print("car under way at counter: race 0x%x, replay 0x%x" % (start(r) or -1, start(p) or -1))
    common = sorted(set(r) & set(p))
    keys = [0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x94]
    equal, first, worst, worst_at = 0, None, 0.0, None
    for c in common:
        same = all(s32(r[c], k) == s32(p[c], k) for k in keys)
        if same:
            equal += 1
        elif first is None:
            first = c
        d = math.sqrt(sum(((s32(r[c], k) - s32(p[c], k)) / 65536.0) ** 2 for k in (0x18, 0x1C, 0x20)))
        if d > worst:
            worst, worst_at = d, c
    print("counters in both: %d (0x%x..0x%x); equal (position, angles, speed): %d" %
          (len(common), common[0] if common else 0, common[-1] if common else 0, equal))
    print("first differing counter: %s" % ("none" if first is None else "0x%x" % first))
    print("largest position difference: %.3f units%s" % (worst, "" if worst_at is None else " at 0x%x" % worst_at))
    print("race counters 0x%x..0x%x, replay 0x%x..0x%x" % (min(r), max(r), min(p), max(p)))


if __name__ == "__main__":
    main()

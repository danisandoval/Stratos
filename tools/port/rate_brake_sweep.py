"""D0007 (worker BD): the braking at 8 input phases, 30 against 60, from two rate_brake_sweep.ps1 folders.

Usage: py -I tools/port/rate_brake_sweep.py DIR30 DIR60

Each phase folder (p1_k, p2_k) holds a `stratos run --cars-log` cars.bin: per race frame counter the counter (4 bytes,
big-endian) and 0x060B0000..0x060B3FFF. Per player car (car 0 at +0, car 1 at +0x600 in 2P) the braking runs from the
first record with the brake pedal +164 down above speed 50000 to the first record under speed 1000 (+148). Prints per
phase 60 against 30 and the means over the phases of:
  - D_pos: the straight distance between the two records' positions (+24 / +32), in units;
  - D_vel: the sum of the velocity's length (+36 / +44) over the records from the onset to the record before the stop:
    the speed trace alone. (+148 is not used for it: it is taken before the step's integration, so at 60 it is the odd
    step's start, half a tick behind 30's.)
D_pos - D_vel against 30's is the position integration's share.
"""
import math
import struct
import sys
from pathlib import Path

REC = 4 + 0x4000


def load(path):
    data = Path(path, "cars.bin").read_bytes()
    out = {}
    for i in range(0, len(data) - REC + 1, REC):
        out.setdefault(struct.unpack_from(">I", data, i)[0], data[i + 4:i + REC])
    return out


def s32(b, o):
    return struct.unpack_from(">i", b, o)[0]


def braking(rec, car):
    cs = sorted(rec)
    on = next((c for c in cs if s32(rec[c], car + 164) != 0 and s32(rec[c], car + 148) > 50000), None)
    if on is None:
        return None
    stop = next((c for c in cs if c > on and s32(rec[c], car + 148) < 1000), cs[-1])
    a, b = rec[on], rec[stop]
    d_pos = math.hypot(s32(b, car + 24) - s32(a, car + 24), s32(b, car + 32) - s32(a, car + 32)) / 65536
    d_vel = sum(math.hypot(s32(rec[c], car + 36), s32(rec[c], car + 44)) for c in cs if on < c <= stop) / 65536
    return d_pos, d_vel, stop - on


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    d30, d60 = argv
    for mode, cars in (("p1", (0,)), ("p2", (0, 0x600))):
        for car in cars:
            rows = []
            for k in range(32):
                a, b = Path(d30, f"{mode}_{k}"), Path(d60, f"{mode}_{k}")
                if not (Path(a, "cars.bin").exists() and Path(b, "cars.bin").exists()):
                    continue
                x, y = braking(load(a), car), braking(load(b), car)
                if x and y:
                    rows.append((k, x, y))
            if not rows:
                continue
            n = len(rows)
            print(f"{'1P' if mode == 'p1' else '2P'} car {0 if car == 0 else 1}: phase  D_pos 30 / 60 (60 - 30)   D_vel 30 / 60"
                  "   ticks 30 / 60")
            for k, x, y in rows:
                print(f"  {k}: {x[0]:6.2f} / {y[0]:6.2f} ({100 * (y[0] / x[0] - 1):+5.2f}%)   {x[1]:6.2f} / {y[1]:6.2f}"
                      f" ({100 * (y[1] / x[1] - 1):+5.2f}%)   {x[2]} / {y[2]}")
            m = [sum(r[i][j] for r in rows) / n for i in (1, 2) for j in (0, 1)]
            share30, share60 = m[0] - m[1], m[2] - m[3]
            print(f"  mean over {n}: D_pos {m[0]:.2f} / {m[2]:.2f} ({100 * (m[2] / m[0] - 1):+.2f}%), D_vel {m[1]:.2f} / "
                  f"{m[3]:.2f} ({100 * (m[3] / m[1] - 1):+.2f}%), D_pos - D_vel {share30:+.2f} / {share60:+.2f} "
                  f"({100 * (share60 - share30) / m[0]:+.2f}% of D_pos)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

"""D0007 step 6: a two-player race at 30 against 60, from two `stratos run --cars-log` folders.

Usage: py -I tools/port/rate_battle.py DIR30 DIR60
       py -I tools/port/rate_battle.py --ensemble DIR30 DIR60      (the t* run folders of rate_battle.ps1)
       py -I tools/port/rate_battle.py --contact DIR30 DIR60 FIRST LAST STEP

cars.bin holds, per race frame counter (0x060AA168, 30 Hz frames at both rates), the counter (4 bytes, big-endian) and
0x060B0000..0x060B3FFF. Per player car (car 0 at +0, car 1 at +0x600): position +24 / +28 / +32 (16.16), speed +148,
lap +200, state +245 (6 racing, 8 finished, 10 stopped), place +182 and the lap records +0x510.. (BCD: minutes,
seconds, hundredths in bytes 1-3), the total +0x50C.

Prints:
  - the counter of each car's first move (its accelerator onset);
  - from each car's onset, its speed and the distance it covered at tick marks, 30 against 60;
  - the first braking from the top speed to a stop (ticks and distance);
  - each car's lap times and total at the finish, and the finish order.
--ensemble: each player car's laps in each tuning folder at both rates and the mean lap a rate (car 1 when it
  finished: rate_battle.ps1 -BothPlayers).
--contact: from car 0's onset, the gap between the cars, their speeds and lateral moves, and car 0's push store.
"""
import math
import struct
import sys
from pathlib import Path

CARS = (0x0000, 0x0600)
RECORD = 4 + 0x4000


def frames(path):
    data = Path(path, "cars.bin").read_bytes()
    out = []
    for i in range(0, len(data) - RECORD + 1, RECORD):
        counter = struct.unpack_from(">I", data, i)[0]
        out.append((counter, data[i + 4:i + RECORD]))
    return out


def s32(b, o):
    return struct.unpack_from(">i", b, o)[0]


def s16(b, o):
    return struct.unpack_from(">h", b, o)[0]


def s8(b, o):
    return struct.unpack_from(">b", b, o)[0]


def bcd_time(v):
    m = ((v >> 16) & 0xff)
    s = ((v >> 8) & 0xff)
    h = v & 0xff
    d = lambda x: (x >> 4) * 10 + (x & 0xf)
    return d(m) * 60 + d(s) + d(h) / 100.0


def car_state(b, car):
    return {
        "x": s32(b, car + 24) / 65536.0,
        "y": s32(b, car + 28) / 65536.0,
        "z": s32(b, car + 32) / 65536.0,
        "speed": s32(b, car + 148),
        "brake": s32(b, car + 164),
        "lap": s16(b, car + 200),
        "state": s8(b, car + 245),
        "place": s8(b, car + 182),
        "laps": [bcd_time(struct.unpack_from(">I", b, car + 0x510 + 4 * k)[0]) for k in range(5)],
        "total": bcd_time(struct.unpack_from(">I", b, car + 0x50C)[0]),
    }


def onset(fr, car):
    first = None
    for counter, b in fr:
        st = car_state(b, car)
        if first is None:
            if st["state"] == 6:
                first = (st["x"], st["z"])
            continue
        if math.hypot(st["x"] - first[0], st["z"] - first[1]) > 0.05:
            return counter
    return None


def track(fr, car, start):
    """Per tick from `start`: (speed, distance covered along the path)."""
    rows = []
    prev = None
    dist = 0.0
    for counter, b in fr:
        if counter < start:
            continue
        st = car_state(b, car)
        if prev is not None:
            dist += math.hypot(st["x"] - prev[0], st["z"] - prev[1])
        prev = (st["x"], st["z"])
        rows.append((counter - start, st["speed"], dist, st))
    return rows


def finish(fr, car):
    for counter, b in fr:
        st = car_state(b, car)
        if st["state"] in (8, 10):
            return counter, st
    return None, car_state(fr[-1][1], car)


def ensemble(dir30, dir60):
    """Each player car's laps in each t*_ run folder present at both rates, and the mean lap a rate (car 1 only
    when it finished: rate_battle.ps1 -BothPlayers)."""
    folders = [d for d in sorted(Path(dir30).glob("t*")) if d.is_dir() and Path(dir60, d.name, "cars.bin").exists()]
    runs = {d.name: (frames(Path(dir30, d.name)), frames(Path(dir60, d.name))) for d in folders}
    for k, car in enumerate(CARS):
        rows = []
        for name, (fa, fb) in runs.items():
            laps = []
            for fr in (fa, fb):
                # The run's last record: the second car to finish is stopped (state 10) with all its laps.
                st = car_state(fr[-1][1], car)
                done = st["state"] in (8, 10) and st["total"] > 0
                laps.append(st["laps"][:st["lap"] + 1] if done else [])
            rows.append((name, laps[0], laps[1]))
        if not any(a or b for _, a, b in rows):
            continue
        print(f"car {k}:")
        n30 = n60 = s30 = s60 = 0.0
        for name, a, b in rows:
            print(f"{name}: 30 {' '.join(f'{x:6.2f}' for x in a)}  60 {' '.join(f'{x:6.2f}' for x in b)}")
            if a and b:
                s30, n30, s60, n60 = s30 + sum(a), n30 + len(a), s60 + sum(b), n60 + len(b)
        if n30 and n60:
            m30, m60 = s30 / n30, s60 / n60
            print(f"car {k} mean lap: 30 {m30:.2f} ({int(n30)} laps), 60 {m60:.2f} ({int(n60)} laps), "
                  f"{(m60 - m30) / m30 * 100:+.2f}%")
    return 0


def contact(dir30, dir60, first, last, step):
    """From car 0's onset, ticks first..last: the gap between the two cars (X / Z), each car's speed and lateral
    position against its own start line, at both rates."""
    out = []
    for base in (dir30, dir60):
        fr = frames(base)
        start = onset(fr, 0) - 1
        rows = {}
        origin = None
        for counter, b in fr:
            t = counter - start
            if t < 0:
                continue
            c0, c1 = car_state(b, 0x0000), car_state(b, 0x0600)
            if origin is None:
                origin = (c0, c1)
            store = (abs(s32(b, 100)) + abs(s32(b, 108))) / 65536.0  # car 0's push store +100 / +108
            rows[t] = (math.hypot(c0["x"] - c1["x"], c0["z"] - c1["z"]), c0["speed"], c1["speed"],
                       c0["x"] - origin[0]["x"], c1["x"] - origin[1]["x"], c0["z"] - origin[0]["z"],
                       c1["z"] - origin[1]["z"], store)
        out.append(rows)
    print(" tick |  gap30  gap60 | sp0_30  sp0_60 | sp1_30  sp1_60 |  dx0_30  dx0_60 |  dx1_30  dx1_60 |  dz0_30  dz0_60"
          " | st30  st60")
    for t in range(first, last + 1, step):
        if t not in out[0] or t not in out[1]:
            break
        a, b = out[0][t], out[1][t]
        print(f" {t:4d} | {a[0]:6.2f} {b[0]:6.2f} | {a[1]:6d} {b[1]:6d} | {a[2]:6d} {b[2]:6d} | {a[3]:7.2f} {b[3]:7.2f} |"
              f" {a[4]:7.2f} {b[4]:7.2f} | {a[5]:7.2f} {b[5]:7.2f} | {a[7]:.3f} {b[7]:.3f}")
    return 0


def main(argv):
    if len(argv) >= 3 and argv[0] == "--ensemble":
        return ensemble(argv[1], argv[2])
    if len(argv) >= 6 and argv[0] == "--contact":
        return contact(argv[1], argv[2], int(argv[3]), int(argv[4]), int(argv[5]))
    if len(argv) < 2:
        print(__doc__)
        return 2
    a, b = frames(argv[0]), frames(argv[1])
    marks = [int(x) for x in "0 15 30 60 120 240 360 480 600 900 1200 1800 2400 3000".split()]
    for k, car in enumerate(CARS):
        oa, ob = onset(a, car), onset(b, car)
        print(f"car {k}: onset counter 30 {oa:#x}, 60 {ob:#x}" if oa and ob else f"car {k}: no onset")
        if not (oa and ob):
            continue
        ta, tb = track(a, car, oa - 1), track(b, car, ob - 1)
        print("  tick   speed30  speed60   d%      dist30   dist60   d%")
        for m in marks:
            if m >= len(ta) or m >= len(tb):
                break
            sa, da = ta[m][1], ta[m][2]
            sb, db = tb[m][1], tb[m][2]
            ds = (sb - sa) / sa * 100 if sa else 0.0
            dd = (db - da) / da * 100 if da else 0.0
            print(f"  {m:5d} {sa:8d} {sb:8d} {ds:+6.2f}  {da:8.2f} {db:8.2f} {dd:+6.2f}")
        # The first braking: from the first tick with the brake pedal +164 down above speed 50000 to the first tick
        # under 1000. (The earlier bite rule, a tick losing more than 2% of the speed, never fired on
        # rate_battle_brake.inp: the brake takes about 1% a tick at first.)
        def brake(rows):
            for j in range(len(rows)):
                if rows[j][3]["brake"] != 0 and rows[j][1] > 50000:
                    for k in range(j, len(rows)):
                        if rows[k][1] < 1000:
                            return rows[j][0], rows[j][1], rows[k][0] - rows[j][0], rows[k][2] - rows[j][2]
                    return None
            return None
        ba, bb = brake(ta), brake(tb)
        if ba and bb:
            print(f"  braking: top {ba[1]} / {bb[1]} at tick {ba[0]} / {bb[0]}; to a stop {ba[2]} / {bb[2]} ticks, "
                  f"{ba[3]:.2f} / {bb[3]:.2f} units ({(bb[3] - ba[3]) / ba[3] * 100:+.2f}%)")
        fa, sta = finish(a, car)
        fb, stb = finish(b, car)
        print(f"  finish counter 30 {fa if fa is None else hex(fa)}, 60 {fb if fb is None else hex(fb)}")
        print(f"  lap +200: 30 {sta['lap']}, 60 {stb['lap']}; state 30 {sta['state']}, 60 {stb['state']}; place 30 "
              f"{sta['place']}, 60 {stb['place']}")
        n = max(sta["lap"], stb["lap"]) + 1
        for lap in range(min(n, 5)):
            la, lb = sta["laps"][lap], stb["laps"][lap]
            d = (lb - la) / la * 100 if la else 0.0
            print(f"  lap {lap + 1}: 30 {la:7.2f}  60 {lb:7.2f}  {d:+6.2f}%")
        da = (stb["total"] - sta["total"]) / sta["total"] * 100 if sta["total"] else 0.0
        print(f"  total: 30 {sta['total']:7.2f}  60 {stb['total']:7.2f}  {da:+6.2f}%")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

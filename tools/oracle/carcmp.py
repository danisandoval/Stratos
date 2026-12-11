"""Compares the car objects of a port run and an oracle run race frame by race frame.

Usage: py -I tools/oracle/carcmp.py <port run dir> <oracle run dir> [--show N]
Both runs log cars.bin (stratos run --cars-log; run_trace.ps1 -Cars): one record per change of the race frame
counter 0x060AA168 in a race, the counter (4 bytes, big-endian), then 0x060B0000..0x060B3FFF (16 objects of 0x400).
Races are split where the counter goes down. For each race this prints how many counters both runs logged, how many
differ, and the first differing counters with the objects and longword offsets that differ.
An oracle record can be taken mid-frame: the oracle can split a race frame over two emulated frames, which shows as a
lone difference that the next counter does not repeat. A port bug shows as differences that persist.
"""
import argparse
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


def diff(a, b):
    res = []
    for obj in range(16):
        offs = [o for o in range(0, 0x400, 4)
                if a[obj * 0x400 + o:obj * 0x400 + o + 4] != b[obj * 0x400 + o:obj * 0x400 + o + 4]]
        if offs:
            res.append((obj, offs))
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("oracle")
    ap.add_argument("--show", type=int, default=5)
    a = ap.parse_args()
    port, oracle = races(a.port + "/cars.bin"), races(a.oracle + "/cars.bin")
    print("races: port %d, oracle %d" % (len(port), len(oracle)))
    for r, (p, o) in enumerate(zip(port, oracle)):
        common = sorted(set(p) & set(o))
        bad = [c for c in common if p[c] != o[c]]
        print("race %d: %d counters in both (0x%x..0x%x), %d differ" %
              (r + 1, len(common), common[0] if common else 0, common[-1] if common else 0, len(bad)))
        for c in bad[:a.show]:
            d = diff(p[c], o[c])
            print("  0x%x: %s" % (c, "; ".join(
                "0x%08x %s" % (0x060B0000 + obj * 0x400, " ".join(
                    "+%x:%08x/%08x" % (off, struct.unpack(">I", p[c][obj * 0x400 + off:obj * 0x400 + off + 4])[0],
                                       struct.unpack(">I", o[c][obj * 0x400 + off:obj * 0x400 + off + 4])[0])
                    for off in offs[:4])) for obj, offs in d[:3])))


if __name__ == "__main__":
    main()

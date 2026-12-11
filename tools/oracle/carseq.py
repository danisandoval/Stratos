"""Compares the player car's states frame by frame, port against oracle, by car-frame index rather than by field.

The race runs a car frame every one to several fields (the oracle's emulated load varies), so each side's dumps
are reduced to the sequence of distinct states of the car object (0x060B0000-0x060B05FF by default): the n-th
state of the port is compared with the n-th of the oracle, and the first that differs is listed word by word.

With --key lo-hi (offsets in the object, e.g. 0x18-0x2f for the position block), a state is a distinct value of
that block instead of the whole object, and the first dump of each key state is compared on both sides. The
oracle often dumps in the middle of a car frame (the next car frame's matrix and wheel scratch already written
while its position is not), so its later dumps of a key state are not end-of-frame states; the first dump after
the position changed is. --loose instead accepts a word that equals it in any of the oracle's dumps of the key
state or in the first dump of the next one.

Usage: py -I tools/oracle/carseq.py <port dir> <first>-<last> <oracle dir> <first>-<last> [--range lo-hi]
           [--key lo-hi [--loose]] [--words N] [--all]
  Reads wramh_<n>.bin (stratos run --dump-at a,b,..., run_trace.ps1 -Dumps) for n in each inclusive range.
  --all lists every differing state (one line each) instead of stopping at the first.
"""
import argparse
import os
import sys

BASE = 0x06000000


def dumps(folder, first, last, lo, hi):
    out = []
    for n in range(first, last + 1):
        path = os.path.join(folder, "wramh_%d.bin" % n)
        if not os.path.exists(path):
            continue
        with open(path, "rb") as f:
            data = f.read()
        out.append((n, data[lo - BASE:hi + 1 - BASE]))
    return out


def states(blocks, key):
    """Groups consecutive dumps by their key bytes: a list of (key, [(n, block), ...])."""
    out = []
    for n, block in blocks:
        k = block[key[0]:key[1] + 1] if key else block
        if not out or out[-1][0] != k:
            out.append((k, []))
        if not out[-1][1] or out[-1][1][-1][1] != block:
            out[-1][1].append((n, block))
    return out


def span(text):
    a, b = text.split("-")
    return int(a, 0), int(b, 0)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("port_dir")
    ap.add_argument("port_fields")
    ap.add_argument("oracle_dir")
    ap.add_argument("oracle_frames")
    ap.add_argument("--range", default="0x060B0000-0x060B05FF")
    ap.add_argument("--key", default=None)
    ap.add_argument("--words", type=int, default=40)
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--loose", action="store_true")
    args = ap.parse_args(argv)
    lo, hi = (int(x, 16) for x in args.range.split("-"))
    key = span(args.key) if args.key else None
    pf, pl = span(args.port_fields)
    of, ol = span(args.oracle_frames)
    port = states(dumps(args.port_dir, pf, pl, lo, hi), key)
    oracle = states(dumps(args.oracle_dir, of, ol, lo, hi), key)
    print("port: %d states, oracle: %d states" % (len(port), len(oracle)))
    bad = 0
    for i in range(min(len(port), len(oracle))):
        pn, pb = port[i][1][0] if key else port[i][1][-1]
        if key and args.loose:
            candidates = [b for _, b in oracle[i][1]]
            if i + 1 < len(oracle):
                candidates.append(oracle[i + 1][1][0][1])
        else:
            candidates = [oracle[i][1][0][1]]
        diffs = [a for a in range(0, len(pb), 4) if all(pb[a:a + 4] != c[a:a + 4] for c in candidates)]
        if key and port[i][0] != oracle[i][0]:
            diffs = sorted(set(diffs) | {a for a in range(key[0] & ~3, key[1] + 1, 4)
                                         if pb[a:a + 4] != oracle[i][1][0][1][a:a + 4]})
        if not diffs:
            continue
        on = oracle[i][1][0][0]
        bad += 1
        if args.all:
            print("state %d: port %d oracle %d: %d words %s" % (i, pn, on, len(diffs),
                  " ".join("+%03x" % a for a in diffs[:16])))
            continue
        print("state %d differs: port field %d, oracle frame %d (%d dumps), %d words" % (i, pn, on,
              len(oracle[i][1]), len(diffs)))
        for a in diffs[:args.words]:
            print("  %08x +%03x port %s oracle %s" % (lo + a, a, pb[a:a + 4].hex(),
                  " / ".join(c[a:a + 4].hex() for c in candidates)))
        return 1
    if bad:
        print("%d of %d states differ" % (bad, min(len(port), len(oracle))))
        return 1
    print("first %d states equal" % min(len(port), len(oracle)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

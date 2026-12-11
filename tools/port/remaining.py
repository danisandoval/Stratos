"""Inventory of the functions of 0RALLY.DAT that are not ported, with how each can be reached.

Usage: py -I tools/port/remaining.py [--out local/ghidra/remaining.md] [--summary]

Edges come from three sources, because the decompiler's call graph misses some (the race scene does not decompile):
  1. the SH-2 code of each function (tools/port/sh2dis.py's decoder): bsr/bra/jsr targets and every PC-relative
     longword literal that is a function entry (or entry + 1, a slave-run callback): calls, tail calls, and the
     scene, handler and callback pointers the game writes;
  2. FUN_ references in the decompiled C (local/port/ghidra/f/<address>.c): jump tables the decompiler recovered;
  3. code pointers stored in data (any aligned longword of the image outside the functions that equals an entry):
     tables of handlers and tasks. Such a table is given to the function whose literal is the nearest table base at
     or below it (within 0x400 bytes).
Reachable = reached from the entry 0x06004000 over these edges. Inline `unported(0x...)` branches of ported
functions are listed too. Reachable game code is split into: entries the port calls (its stub) or installs as a
scene / callback, which stop a run; entries under an unported caller; entries whose callers are all ported but
never call them (assumed run inline by those callers: a tail fragment or branch Ghidra split off); and the
hand-kept SAVE_LOCKED and STAND_IN sets below. Output names decompiled functions and stays in local/.
"""
import argparse
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import draft  # noqa: E402

BASE = 0x06004000
IMAGE = os.path.join(draft.ROOT, "local", "disc", "files", "0RALLY.DAT")
TSV = os.path.join(draft.ROOT, "local", "ghidra", "out", "0RALLY", "functions.tsv")
HEADER = os.path.join(draft.GAME, "functions.h")
# Hand-kept classes (checked by reading the callers; the graph cannot tell them).
SAVE_LOCKED = {  # reached only with a save the pinned image lacks (none left: 0x06024574, the Time Attack select of a
    # Car Settings record, is reached in one run after a SAVE; the Lancia Stratos and Lakeside after a Championship win)
}
STAND_IN = {  # the port replaces the code it belongs to, or runs it under another name
    0x06017ab0: "the slave CPU's loop (src/game/slave.cpp installs the vector only; no slave runs)",
    0x06017cac: "under the slave loop",
    0x0600f884: "the streamed decompressor (code_0600f.cpp)",
    0x0600f9b8: "its byte reader (code_0600f.cpp)",
    0x0600fa14: "its resume entry (code_0600f.cpp)",
    0x0601435c: "the record set-up (code_06014.cpp)",
    0x06014448: "the record pointers (code_06014.cpp)",
    0x06018170: "this CPU's matrix (code_06026.cpp)",
}
LIB_LO = 0x06034000  # SDK library code from here up (except the game's save/ghost code, docs/porting.md rule 8)
GAME_IN_LIB = (0x06034614, 0x06035180)


def load_functions():
    funcs = {}
    with open(TSV, encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            funcs[int(p[0], 16)] = int(p[2])
    # Functions declared by hand (no Ghidra function: callbacks, slave jobs).
    with open(HEADER, encoding="utf-8") as f:
        for m in re.finditer(r"\bf_([0-9a-f]{8})\s*\(", f.read()):
            funcs.setdefault(int(m.group(1), 16), 0)
    return funcs


def code_edges(image, start, size):
    """Targets of bsr/bra and the longword literals of the code at [start, start + size)."""
    out = set()
    end = start + max(size, 2)
    for pc in range(start, end, 2):
        off = pc - BASE
        if off < 0 or off + 2 > len(image):
            break
        w = struct.unpack_from(">H", image, off)[0]
        top = w >> 12
        if top in (0xA, 0xB):  # bra / bsr disp12
            d = w & 0xFFF
            d = d - 0x1000 if d & 0x800 else d
            out.add(pc + 4 + d * 2)
        elif top == 0xD:  # mov.l @(disp,PC),Rn
            a = ((pc + 4) & ~3) + (w & 0xFF) * 4
            if 0 <= a - BASE <= len(image) - 4:
                out.add(struct.unpack_from(">I", image, a - BASE)[0])
    return out


def c_edges(addr, names):
    path = os.path.join(draft.GH, "f", "%08x.c" % addr)
    if not os.path.isfile(path):
        return set()
    with open(path, encoding="utf-8", errors="replace") as f:
        text = draft.strip_comments(f.read())
    body = text.split("{", 1)[1] if "{" in text else ""
    found = {int(a, 16) for a in re.findall(r"\bFUN_([0-9a-f]{8})\b", body)}
    for name, a in names.items():
        if re.search(r"(?<![\w:])%s\b" % re.escape(name), body):
            found.add(int(a, 16))
    found.discard(addr)
    return found


def inline_unported():
    """(function, address) for each `unported(0x...)` inside a ported function."""
    out = []
    for name in sorted(os.listdir(draft.GAME)):
        if not name.endswith(".cpp"):
            continue
        cur = None
        with open(os.path.join(draft.GAME, name), encoding="utf-8") as f:
            for line in f:
                m = re.match(r"^[A-Za-z_][\w<>:, \*]*?\bf_([0-9a-f]{8})\s*\(", line)
                if m and not line.rstrip().endswith(";"):
                    cur = m.group(1)
                for u in re.findall(r"unported\((0x[0-9a-fA-F]{8})\)", line):
                    out.append((cur or name, u.lower()[2:], name))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(draft.ROOT, "local", "ghidra", "remaining.md"))
    ap.add_argument("--summary", action="store_true")
    args = ap.parse_args(argv)

    image = open(IMAGE, "rb").read()
    funcs = load_functions()
    entries = set(funcs)
    ported = {int(a, 16) for a in draft.ported()}
    names = draft.function_names()

    def as_entry(v):
        if v in entries:
            return v
        if v & 1 and (v - 1) in entries:
            return v - 1
        return None

    edges = collections.defaultdict(set)
    literals = collections.defaultdict(set)  # function -> image addresses its literals point at
    body = []
    for a, size in sorted(funcs.items()):
        if size:
            body.append((a, a + size))
        for t in code_edges(image, a, size):
            e = as_entry(t)
            if e is not None and e != a:
                edges[a].add(e)
            elif BASE <= t < BASE + len(image):
                literals[a].add(t)
        edges[a] |= {t for t in c_edges(a, names) if t in entries}

    # Code pointers in data, given to the nearest table base a function's literal points at.
    body.sort()
    starts = [b[0] for b in body]

    def in_body(x):
        import bisect
        i = bisect.bisect_right(starts, x) - 1
        return i >= 0 and body[i][0] <= x < body[i][1]

    bases = sorted((t, f) for f, ts in literals.items() for t in ts)
    base_addrs = [b[0] for b in bases]
    data_refs = collections.defaultdict(set)
    import bisect
    for off in range(0, len(image) - 3, 2):
        x = BASE + off
        e = as_entry(struct.unpack_from(">I", image, off)[0])
        if e is None or in_body(x):
            continue
        data_refs[e].add(x)
        i = bisect.bisect_right(base_addrs, x) - 1
        j = i
        while j >= 0 and base_addrs[j] == base_addrs[i] and x - base_addrs[i] <= 0x400:
            edges[bases[j][1]].add(e)
            j -= 1

    # Unported entries the port names (a case it runs inline, a helper, or a stop it reports).
    mentioned = collections.defaultdict(set)
    as_case, as_data = set(), set()  # a switch case the port runs inline; a table the port reads as data
    needed = set()  # called (its stub stops the run) or installed as a callback / scene by the port
    for name in sorted(os.listdir(draft.GAME)):
        if name.endswith((".cpp", ".h")) and name not in ("functions.h",):
            with open(os.path.join(draft.GAME, name), encoding="utf-8") as f:
                text = f.read().lower()
            for m in re.finditer(r"0x(0[0-9a-f]{7})", text):
                mentioned[int(m.group(1), 16)].add(name)
            as_case |= {int(a, 16) for a in re.findall(r"case 0x(0[0-9a-f]{7})\s*:", text)}
            as_data |= {int(a, 16) for a in re.findall(r"\b[gp]<[^>()]*>\(0x(0[0-9a-f]{7})\b", text)}
            if name.endswith(".cpp"):
                # The port reaches an unported entry only by calling its stub or installing its address.
                needed.update(int(a, 16) for a in re.findall(r"\bf_(0[0-9a-f]{7})\(", text))
                needed.update(int(a, 16) for a in re.findall(r"\b0x(0[0-9a-f]{7})u\b", text))

    callers = collections.defaultdict(set)
    for a, ts in edges.items():
        for t in ts:
            callers[t].add(a)

    root = 0x06004000
    parent = {root: None}
    queue = collections.deque([root])
    while queue:
        a = queue.popleft()
        for t in sorted(edges[a]):
            if t not in parent:
                parent[t] = a
                queue.append(t)

    def chain(a):
        out = []
        while a is not None and len(out) < 40:
            out.append(a)
            a = parent[a]
        return out[::-1]

    def is_lib(a):
        return a >= LIB_LO and not (GAME_IN_LIB[0] <= a < GAME_IN_LIB[1])

    unported = sorted(a for a in entries if a not in ported)
    reach, dead_nocaller, dead_unreached, inline_case, data_table = [], [], [], [], []
    for a in unported:
        if a in as_case:
            inline_case.append(a)
        elif a in as_data:
            data_table.append(a)
        elif a in parent:
            reach.append(a)
        elif not callers[a]:
            dead_nocaller.append(a)
        else:
            dead_unreached.append(a)

    # How many unported functions each reachable one leads to (its own unported subtree, for ordering).
    def subtree(a):
        seen, stack = set(), [a]
        while stack:
            x = stack.pop()
            if x in seen:
                continue
            seen.add(x)
            stack.extend(t for t in edges[x] if t not in ported)
        return seen

    lines = []
    w = lines.append
    w("# Unported functions of 0RALLY.DAT")
    w("")
    w("Generated by tools/port/remaining.py (local: names decompiled functions). Ported %d of %d entries." %
      (len(entries) - len(unported), len(entries)))
    w("")
    game = [a for a in reach if not is_lib(a)]
    # A reachable entry whose callers are all ported but which none of them calls or installs: the ported callers
    # run that code themselves (a tail fragment or branch Ghidra split off as a function).
    inlined = [a for a in game if a not in needed and callers[a] and callers[a] <= ported]
    hand = [a for a in game if a in SAVE_LOCKED or a in STAND_IN]
    game = [a for a in game if a not in hand]
    inlined = [a for a in inlined if a not in hand]
    groups = [
        ("Reachable game code the port calls or installs (its stub stops the run)", [a for a in game if a in needed]),
        ("Reachable game code under an unported caller", [a for a in game if a not in needed and a not in inlined]),
        ("Reachable only with saves the pinned image lacks (hand-kept)", [a for a in hand if a in SAVE_LOCKED]),
        ("Covered by a stand-in or other port code (hand-kept)", [a for a in hand if a in STAND_IN]),
        ("Reachable game code its ported callers run inline", inlined),
        ("Reachable, SDK library range (stand-ins in lib_*.cpp cover their callers)", [a for a in reach if is_lib(a)]),
        ("Unreached: callers exist but none is reachable", dead_unreached),
        ("Dead: no caller, no pointer in code or data", dead_nocaller),
        ("Ported inline: a switch case of a ported function", inline_case),
        ("Not code: a table the port reads as data", data_table),
    ]
    summary = []
    for title, items in groups:
        summary.append((title, len(items), sum(funcs[a] for a in items)))
        w("## %s (%d, %d bytes)" % (title, len(items), sum(funcs[a] for a in items)))
        w("")
        w("| address | bytes | callers | path from the entry (nearest ported caller last) | unported below | named in |")
        w("|---|---|---|---|---|---|")
        for a in items:
            cs = ",".join("%08x" % c for c in sorted(callers[a])[:4])
            if a in parent:
                p = chain(a)
                last_ported = next((x for x in reversed(p[:-1]) if x in ported), None)
                path = " > ".join("%08x" % x for x in p[-4:])
                path += " (ported: %08x)" % last_ported if last_ported else ""
                below = len(subtree(a))
            else:
                path, below = "-", len(subtree(a))
            refs = " data %s" % ",".join("%08x" % x for x in sorted(data_refs[a])[:2]) if data_refs[a] else ""
            named = SAVE_LOCKED.get(a) or STAND_IN.get(a) or ",".join(sorted(mentioned[a])[:3])
            w("| %08x | %d | %s%s | %s | %d | %s |" % (a, funcs[a], cs, refs, path, below, named))
        w("")
    inl = inline_unported()
    w("## Inline unported branches in ported functions (%d)" % len(inl))
    w("")
    for fn, u, fname in inl:
        w("- %s in f_%s (%s)" % (u, fn, fname))
    w("")
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    for title, n, size in summary:
        print("%-75s %4d %7d bytes" % (title, n, size))
    print("%-75s %4d" % ("Inline unported branches", len(inl)))
    print("written", args.out)


if __name__ == "__main__":
    main(sys.argv[1:])

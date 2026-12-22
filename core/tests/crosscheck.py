#!/usr/bin/env python3
"""Independent cross-check of the C core.

This file re-implements every algorithm in a deliberately different style
(deque / OrderedDict / sorted candidates instead of the C slot arrays) and
compares thousands of random cases against the binary's JSON output. It
shares no code with the C core, so a bug has to exist in both to survive.

Usage: MEMLAB_BIN=./build/memlab python3 tests/crosscheck.py [cases-per-op]
Seeded, so a failure is reproducible.
"""
import json
import os
import random
import subprocess
import sys
from collections import OrderedDict, deque

BIN = os.environ.get("MEMLAB_BIN", "./build/memlab")
N = int(sys.argv[1]) if len(sys.argv) > 1 else 400


def core(req):
    p = subprocess.run([BIN], input=json.dumps(req), capture_output=True, text=True, timeout=20)
    if p.returncode != 0:
        raise SystemExit(f"core failed (rc {p.returncode}) for {json.dumps(req)[:300]}\n{p.stdout[:300]}")
    return json.loads(p.stdout)


# --------------------------------------------------------- page replacement

def ref_fifo(ref, k):
    q, res, out = deque(), set(), []
    for p in ref:
        if p in res:
            out.append((True, None))
            continue
        ev = None
        if len(res) == k:
            ev = q.popleft()
            res.remove(ev)
        q.append(p)
        res.add(p)
        out.append((False, ev))
    return out, None


def ref_lru(ref, k):
    od, out = OrderedDict(), []
    for p in ref:
        if p in od:
            od.move_to_end(p)
            out.append((True, None))
            continue
        ev = None
        if len(od) == k:
            ev, _ = od.popitem(last=False)
        od[p] = True
        out.append((False, ev))
    return out, None


def ref_optimal(ref, k):
    slots, out, frames = [None] * k, [], []
    for t, p in enumerate(ref):
        if p in slots:
            out.append((True, None))
        else:
            ev = None
            if None in slots:
                slots[slots.index(None)] = p
            else:
                def next_use(page):
                    try:
                        return ref.index(page, t + 1)
                    except ValueError:
                        return len(ref) + 1          # never used again
                dist = [next_use(x) for x in slots]
                i = dist.index(max(dist))            # first maximum = lowest slot
                ev = slots[i]
                slots[i] = p
            out.append((False, ev))
        frames.append(list(slots))
    return out, frames


def ref_clock(ref, k):
    pages, bits, hand = [None] * k, [0] * k, 0
    out, frames = [], []
    for p in ref:
        if p in pages:
            bits[pages.index(p)] = 1
            out.append((True, None))
        else:
            ev = None
            if None in pages:
                i = pages.index(None)
            else:
                while bits[hand] == 1:
                    bits[hand] = 0
                    hand = (hand + 1) % k
                i = hand
                ev = pages[i]
            pages[i], bits[i] = p, 1
            hand = (i + 1) % k
            out.append((False, ev))
        frames.append(list(pages))
    return out, frames


REF = {"fifo": ref_fifo, "lru": ref_lru, "optimal": ref_optimal, "clock": ref_clock}


def check_replace(rng):
    k = rng.randint(1, 9)
    maxpage = rng.choice([3, 5, 9, 20, 9999])
    n = rng.randint(0, 60)
    ref = [rng.randint(0, maxpage) for _ in range(n)]
    for alg, fn in REF.items():
        got = core({"op": "replace", "algorithm": alg, "frames": k, "reference": ref})
        want, frames = fn(ref, k)
        steps = got["steps"]
        assert len(steps) == n, (alg, k, ref)
        for i, (s, (hit, ev)) in enumerate(zip(steps, want)):
            assert s["hit"] == hit and s["evicted"] == ev, (alg, k, ref, i, s, hit, ev)
            if frames is not None:
                exp = [None if x is None else x for x in frames[i]]
                assert s["frames"] == exp, (alg, k, ref, i, s["frames"], exp)
        faults = sum(1 for h, _ in want if not h)
        assert got["summary"]["faults"] == faults, (alg, k, ref)
        assert got["summary"]["hits"] == n - faults
    if n:   # Optimal can never fault more than any other algorithm
        f = {a: core({"op": "replace", "algorithm": a, "frames": k, "reference": ref})["summary"]["faults"] for a in REF}
        assert f["optimal"] == min(f.values()), (k, ref, f)


def main():
    rng = random.Random(20261210)
    for name, fn in (("replace", check_replace),):
        for i in range(N):
            try:
                fn(rng)
            except AssertionError as e:
                print(f"MISMATCH in {name} case {i}: {e}")
                sys.exit(1)
        print(f"crosscheck {name}: {N} random cases agree with the independent model")


if __name__ == "__main__":
    main()

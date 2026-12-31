#!/usr/bin/env python3
"""Independent edge-level scoreboard; no actual DRAM service timing.
Inputs: reset req ready done page_valid open_page cpu_page.
Output per row: pre-edge grant, post-edge owner/wait/run.
The 50 ns clock is chosen for this experiment, not a silicon guarantee.
"""
from dataclasses import dataclass
from pathlib import Path
import random
from collections import Counter

CPU, GFX, REF = 1, 2, 4

@dataclass
class Reference:
    owner: int = 0
    last: int = CPU
    wait: int = 0
    run: int = 0
    age: int = 8
    limit: int = 4

    def step(self, row):
        reset, req, ready, done, valid, opened, cpu_page = row
        requests = {m for m in (CPU, GFX, REF) if req & m}
        priority = [REF, GFX, CPU]
        reason = "blocked"
        if self.age == 0:
            if self.last == GFX:
                priority = [REF, CPU, GFX]
        else:
            urgent = self.wait >= self.age
            drain = self.last == CPU and valid and opened == cpu_page and (
                not self.limit or self.run < self.limit)
            if urgent or drain:
                priority = [REF, CPU, GFX]
        grant = 0 if reset or self.owner or not ready else next(
            (m for m in priority if m in requests), 0)
        if grant:
            reason = "refresh" if grant == REF else (
                "graphics" if grant == GFX else
                "urgent" if self.age and self.wait >= self.age else
                "drain" if GFX in requests and self.age else "cpu")
        if reset:
            self.owner, self.last, self.wait, self.run = 0, CPU, 0, 0
        else:
            self.wait = (min(self.wait+1, self.age)
                         if CPU in requests and grant != CPU else 0)
            if self.owner:
                if done:
                    self.owner = 0
            elif grant:
                self.owner = grant
                if grant != REF:
                    self.last = grant
                self.run = min(self.run+1, self.limit) if grant == CPU else 0
        return (grant, self.owner, self.wait, self.run), reason

def directed():
    ref = Reference()
    rows = []
    def add(req=0, ready=1, done=0, valid=0, opened=0, cpu=0, reset=0, expect=None):
        row = (reset, req, ready, done, valid, opened, cpu)
        out, reason = ref.step(row)
        if expect is not None:
            assert out[0] == expect, (len(rows), row, out, expect)
        rows.append(row)
        return out
    add(reset=1, expect=0)
    # Both request, no open page: graphics first; no preemption.
    add(3, expect=GFX)
    for _ in range(8):
        add(5, expect=0) # CPU ages while refresh and GFX ownership wait.
    assert ref.wait == 8
    add(5, done=1, expect=0)
    add(5, expect=REF) # urgent CPU still yields to refresh.
    add(3, done=1, expect=0)
    add(3, expect=CPU) # urgent CPU wins over graphics.
    add(2, done=1, expect=0)
    # CPU page remains open: can drain exactly four consecutive CPU grants.
    # First grant above counts toward run. All page metadata is external.
    for _ in range(3):
        add(3, valid=1, opened=17, cpu=17, expect=CPU)
        add(2, done=1, valid=1, opened=17, cpu=17, expect=0)
    assert ref.run == 4
    add(3, valid=1, opened=17, cpu=17, expect=GFX) # capped
    add(0, done=1, expect=0)
    # Re-establish run limit using uncontested CPU requests.
    for _ in range(4):
        add(1, expect=CPU)
        add(0, done=1, expect=0)
    assert ref.run == 4
    # At cap, age during ready low. Urgency must override cap, even a page miss.
    for _ in range(8):
        add(3, ready=0, valid=1, opened=17, cpu=18, expect=0)
    assert ref.wait == 8
    add(3, valid=1, opened=17, cpu=18, expect=CPU)
    add(2, done=1, expect=0)
    # Page miss, CPU young: graphics wins despite last CPU grant (reset run first).
    add(reset=1, expect=0)
    add(1, expect=CPU)
    add(0, done=1, expect=0)
    add(3, valid=1, opened=1, cpu=2, expect=GFX)
    add(1, done=1, expect=0)
    add(1, expect=CPU)
    add(0, done=1, expect=0)
    add(0, expect=0)
    return rows

def random_rows(n):
    # Held requests until acceptance; reset occasional, done only if busy.
    # New pending requests after acceptance are abstract clients, not a serial CPU.
    rng = random.Random(1985)
    state = Reference()
    pending = 0
    cpu_page = 0
    rows = []
    for i in range(n):
        reset = int(i == 0 or rng.randrange(997) == 0)
        if reset:
            pending = 0
        else:
            for master, probability in ((CPU,.56),(GFX,.72),(REF,.035)):
                if rng.random() < probability:
                    if master == CPU and not pending & CPU:
                        cpu_page = rng.randrange(512)
                    pending |= master
        ready = int(rng.random() < .84)
        done = int(bool(state.owner) and rng.random() < .42)
        valid = int(rng.random() < .8)
        opened = cpu_page if rng.random() < .7 else (cpu_page+1)%512
        row = (reset, pending, ready, done, valid, opened, cpu_page)
        out, _ = state.step(row)
        pending &= ~out[0]
        rows.append(row)
    return rows

def save(path, rows):
    ref, rr = Reference(), Reference(age=0)
    counts = Counter()
    with path.open("w") as f:
        for row in rows:
            out, reason = ref.step(row)
            rr_out, _ = rr.step(row)
            counts[reason] += 1
            f.write(" ".join(map(str, (*row, *out, *rr_out[:2]))) + "\n")
            assert out[0] in (0,1,2,4) and out[1] in (0,1,2,4)
            assert out[2] <= 8 and out[3] <= 4
    return counts

if __name__ == "__main__":
    root = Path(__file__).resolve().parent / "rtl"
    for name, rows in (("directed", directed()), ("random", random_rows(16384))):
        counts = save(root / f"{name}-vectors.txt", rows)
        print(name, len(rows), dict(counts))
        assert counts["refresh"] and counts["urgent"] and counts["drain"]

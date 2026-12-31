#!/usr/bin/env python3
"""Aggregate pin-checked RTL background experiment against same C study."""
import collections
import csv
import pathlib
import sys
by = collections.defaultdict(list)
with open(sys.argv[1],newline="") as f:
    for r in csv.DictReader(f):
        key=(r["case"],r["sprites"],r["width"])
        d={k:int(v) for k,v in r.items() if k!="case"}
        assert d["mode"]==2 and d["look"]==1 and not d["prefetch"]
        assert d["completed"]==d["hits"]+d["misses"]<=d["requests"]
        assert d["chains"]==d["eligible"]
        by[key].append(d)
old={(r["case"],r["sprites"],r["width"]):r for r in csv.DictReader(open("screening.csv",newline=""))}
fields="case sprites width lines pass finish_ns requests completed sprite_requests sprite_done extra_map misses chains min_cpu_done max_cpu_ns max_pending_ns c_pass c_finish_ns c_sprite_done".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
assert len(by)==25,len(by)
prior={(r["case"],r["sprites"],r["width"]):r for r in
       csv.DictReader(open("../rtl-replay/summary.csv",newline=""))
       if r["study"]=="b" and r["variant"]=="mode2_queued"}
controls=0
for key,rs in by.items():
    c=old[key];assert len(rs)==144
    sumv=lambda k:sum(r[k] for r in rs)
    maxv=lambda k:max(r[k] for r in rs)
    spr=sum(r["requests"]-r["bg_words"] for r in rs)
    assert sumv("requests")==int(c["requests"]) and spr==int(c["sprite_requests"])
    if key[0] in ("repeat-normal-b0-cpu400","repeat-normal-b0-cpu800"):
        oldname="2bg-repeat-strip-split"+("-cpu800" if key[0].endswith("800") else "")
        ref=prior.get((oldname,key[1],key[2]))
        if ref:
            assert (sumv("completed"),sum(r["requests"]==r["completed"] for r in rs)) == (int(ref["completed"]),int(ref["pass"]))
            controls+=1
    writer.writerow(dict(zip(fields,[*key,len(rs),sum(r["requests"]==r["completed"] for r in rs),
        maxv("finish_ns"),sumv("requests"),sumv("completed"),spr,
        sum(max(0,r["completed"]-r["bg_words"]) for r in rs),c["extra_map"],sumv("misses"),
        sumv("chains"),min(r["cpu_done"] for r in rs),maxv("max_cpu_ns"),maxv("pending_ns"),
        c["pass"],c["finish_ns"],c["sprite_done"]])))

assert controls==4,controls

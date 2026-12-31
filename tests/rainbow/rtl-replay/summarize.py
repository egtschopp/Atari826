#!/usr/bin/env python3
"""Aggregate actual RTL log per selected original trace group and compare C."""
import csv
import collections
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
fields = ["study","case","sprites","width","variant","lines","pass","finish_ns",
          "requests","completed","sprite_requests","sprite_done","min_cpu_done",
          "max_cpu_ns","max_pending_ns","chains","eligible","dep_stalls","empty_completion",
          "worst_prefetch_ns","c_pass","c_finish_ns","c_completed","c_sprite_done"]
writer = csv.DictWriter(sys.stdout, fieldnames=fields)
writer.writeheader()
for study, nlines, groups_expected in (("a",8,7),("b",144,14)):
    with open("../rtl-timing/compare_"+study+".csv", newline="") as f:
        old = {(r["case"],r["sprites"],r["width"],r["variant"]):r for r in csv.DictReader(f)}
    for mode, look, variant in ((0,1,"mode0"),(1,1,"mode1"),(2,0,"mode2_serial"),(2,1,"mode2_queued")):
        groups = collections.defaultdict(list)
        pref = collections.defaultdict(list)
        with open(root/f"{study}-{mode}-{look}.csv", newline="") as f:
            for r in csv.DictReader(f):
                key = (r["case"],r["sprites"],r["width"])
                nums = {k:int(v) for k,v in r.items() if k!="case"}
                assert nums["mode"]==mode and nums["look"]==look
                assert nums["completed"]==nums["hits"]+nums["misses"]
                assert nums["chains"]==nums["eligible"]
                assert 0 <= nums["completed"] <= nums["requests"]
                assert nums["cpu_done"] <= (143 if "cpu800" not in key[0] else 72)
                (pref if nums["prefetch"] else groups)[key].append(nums)
        assert len(groups)==groups_expected
        for key, rows in groups.items():
            c=old[key+(variant,)]
            assert len(rows)==nlines
            total=lambda field:sum(r[field] for r in rows)
            maxv=lambda field:max(r[field] for r in rows)
            sprite_requests=sum(r["requests"]-r["bg_words"] for r in rows)
            assert total("requests")==int(c["requests"]) and sprite_requests==int(c["sprite_requests"])
            if "prefetch" in key[0]:
                assert len(pref[key])==18 and all(r["completed"]==r["requests"] for r in pref[key])
            writer.writerow({
                "study":study,"case":key[0],"sprites":key[1],"width":key[2],"variant":variant,
                "lines":len(rows),"pass":sum(r["completed"]==r["requests"] for r in rows),
                "finish_ns":maxv("finish_ns"),"requests":total("requests"),"completed":total("completed"),
                "sprite_requests":sprite_requests,"sprite_done":sum(max(0,r["completed"]-r["bg_words"]) for r in rows),
                "min_cpu_done":min(r["cpu_done"] for r in rows),"max_cpu_ns":maxv("max_cpu_ns"),
                "max_pending_ns":maxv("pending_ns"),"chains":total("chains"),"eligible":total("eligible"),
                "dep_stalls":total("dependency_stalls"),"empty_completion":total("empty_completion"),
                "worst_prefetch_ns":max((r["finish_ns"] for r in pref[key]),default=0),
                "c_pass":c["pass"],"c_finish_ns":c["worst_completed_ns"],"c_completed":c["completed"],
                "c_sprite_done":c["sprite_done"]})

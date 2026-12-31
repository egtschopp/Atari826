import csv,collections,sys
rows=collections.defaultdict(list)
directed=0
for r in csv.DictReader(open(sys.argv[1],newline="")):
    d={k:int(v) for k,v in r.items() if k!="case"}
    if r["case"]=="directed":
        assert d["completed"]==d["requests"]
        directed+=1;continue
    rows[(r["case"],r["sprites"],r["width"])].append(d)
assert directed==14 and len(rows)==7
prior={(r["case"],r["sprites"],r["width"]):r for r in csv.DictReader(open("../bg-native/summary.csv",newline=""))}
fields="case sprites width lines pass finish_ns requests completed sprite_requests sprite_done min_cpu_done max_cpu_ns max_pending_ns misses chains dependency_stalls overlaps native_pass native_finish_ns native_sprite_done worst_success_delta_cycles".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for key,rs in rows.items():
    assert len(rs)==144
    p=prior[key]
    total=lambda k:sum(r[k] for r in rs)
    maxv=lambda k:max(r[k] for r in rs)
    spr=total("requests")-total("bg_words")
    assert total("requests")==int(p["requests"]) and spr==int(p["sprite_requests"])
    writer.writerow(dict(zip(fields,[*key,len(rs),sum(r["completed"]==r["requests"] for r in rs),
        maxv("finish_ns"),total("requests"),total("completed"),spr,total("sprite_done"),
        min(r["cpu_done"] for r in rs),maxv("max_cpu_ns"),maxv("pending_ns"),
        total("misses"),total("chains"),total("dependency_stalls"),
        total("overlaps"),p["pass"],p["finish_ns"],p["sprite_done"],(int(p["finish_ns"])-maxv("finish_ns"))//50 if maxv("finish_ns") and int(p["finish_ns"]) else 0])))

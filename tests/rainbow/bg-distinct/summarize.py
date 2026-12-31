import csv,collections,sys
rows=collections.defaultdict(list)
directed=0
for r in csv.DictReader(open(sys.argv[1],newline="")):
    d={k:int(v) for k,v in r.items() if k!="case"}
    assert d['gfx_ticks']+d['cpu_ticks']+d['refresh_bus_ticks']+d['idle_ticks']==1143
    if r["case"]=="directed":
        assert d["completed"]==d["requests"]
        directed+=1;continue
    rows[(r["case"],r["sprites"],r["width"])].append(d)
assert directed==14 and len(rows)==7
prior={(r["case"],r["sprites"],r["width"]):r for r in csv.DictReader(open("../bg-overlap/summary.csv",newline=""))}
fields="case sprites width batch early lines pass finish_ns requests completed sprite_requests sprite_done min_cpu_done max_cpu_ns max_pending_ns misses chains dependency_stalls overlaps early_count gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks idle_demand page_switches map_misses art_misses bg_pass bg_finish_ns overlap_pass overlap_sprite_done".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for key,rs in rows.items():
    assert len(rs)==144
    p=prior[key]
    total=lambda k:sum(r[k] for r in rs)
    maxv=lambda k:max(r[k] for r in rs)
    spr=total("requests")-total("bg_words")
    assert total("requests")==int(p["requests"]) and spr==int(p["sprite_requests"])
    passed=sum(r["completed"]==r["requests"] for r in rs)
    if sys.argv[2:]==["4","0"]:
        for k,v in [('pass',passed),('finish_ns',maxv("finish_ns")),('completed',total("completed")),('sprite_done',total("sprite_done")),('misses',total("misses")),('chains',total("chains"))]:
            assert int(p[k])==v,(key,k,p[k],v)
    writer.writerow(dict(zip(fields,[*key,*sys.argv[2:],len(rs),passed,maxv("finish_ns"),total("requests"),total("completed"),spr,total("sprite_done"),
        min(r["cpu_done"] for r in rs),maxv("max_cpu_ns"),maxv("pending_ns"),
        *[total(k) for k in "misses chains dependency_stalls overlaps early_count gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks idle_demand page_switches map_misses art_misses".split()],
        sum(r["bg_finish_ns"]>0 for r in rs),maxv("bg_finish_ns"),p["pass"],p["sprite_done"]])))

import csv,collections,sys
batch,retain,warm=map(int,sys.argv[2:])
rows=collections.defaultdict(list)
directed=0
for r in csv.DictReader(open(sys.argv[1],newline="")):
    d={k:int(v) for k,v in r.items() if k!="case"}
    assert d['gfx_ticks']+d['cpu_ticks']+d['refresh_bus_ticks']+d['idle_ticks']==1143
    assert d['first_map_misses']<=d['map_misses']
    if not warm or d['y']==0:
        assert d['map_start_valid']==d['first_map_hits']==0
    if r["case"]=="directed":
        assert d["completed"]==d["requests"]
        directed+=1;continue
    rows[r["case"]].append(d)
assert directed==14 and len(rows)==4
prior={(r["case"],r["sprites"],r["width"]):r for r in csv.DictReader(open("../bg-distinct/profile-32-1.csv",newline=""))}
fields="case batch retained warm subset lines pass bg_pass finish_ns bg_finish_ns requests bg_words completed sprite_requests sprite_done min_cpu_done max_cpu_ns max_pending_ns map_misses art_misses first_map_hits first_map_misses map_start_valid gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks page_switches chains".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for key,allrows in rows.items():
    assert len(allrows)==144 and [r['y'] for r in allrows]==list(range(8))*18
    if batch==32 and retain==0 and warm==0 and key!="distinct-cpu800":
        oldkey=("distinct-normal-b4-cpu400" if key=="distinct-cpu400" else "repeat-normal-b4-cpu800" if key=="repeat-cpu800" else "repeat-normal-b4-cpu400","20","16")
        p=prior[oldkey]
        for k,value in [('pass',sum(r["completed"]==r["requests"] for r in allrows)),
                        ('completed',sum(r['completed'] for r in allrows)),
                        ('sprite_done',sum(r['sprite_done'] for r in allrows)),
                        ('map_misses',sum(r['map_misses'] for r in allrows)),
                        ('art_misses',sum(r['art_misses'] for r in allrows))]:
            assert value==int(p[k]),(key,k,value,p[k])
    for subset,rs in [('all',allrows),('first',[r for r in allrows if r['y']==0]),('following',[r for r in allrows if r['y']>0])]:
        total=lambda k:sum(r[k] for r in rs)
        maxv=lambda k:max(r[k] for r in rs)
        spr=total("requests")-total("bg_words")
        writer.writerow(dict(zip(fields,[key,batch,retain,warm,subset,len(rs),
            sum(r["completed"]==r["requests"] for r in rs),sum(r["bg_finish_ns"]>0 for r in rs),
            maxv("finish_ns"),maxv("bg_finish_ns"),total("requests"),total("bg_words"),total("completed"),spr,total("sprite_done"),
            min(r["cpu_done"] for r in rs),maxv("max_cpu_ns"),maxv("pending_ns"),
            *[total(k) for k in "map_misses art_misses first_map_hits first_map_misses map_start_valid gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks page_switches chains".split()]])))

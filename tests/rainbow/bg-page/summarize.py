import csv,collections,sys
layout,warm=map(int,sys.argv[2:])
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
prior={(r["case"],r["subset"]):r for r in csv.DictReader(open("../bg-retain/profile-8-24-%d.csv"%warm,newline=""))}
fields="case layout warm subset lines pass bg_pass finish_ns bg_finish_ns requests bg_words completed sprite_requests sprite_done min_cpu_done max_cpu_ns max_pending_ns map_misses art_misses first_map_hits first_map_misses map_start_valid gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks page_switches chains".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for key,allrows in rows.items():
    assert len(allrows)==144 and [r['y'] for r in allrows]==list(range(8))*18
    for subset,rs in [('all',allrows),('first',[r for r in allrows if r['y']==0]),('following',[r for r in allrows if r['y']>0])]:
        total=lambda k:sum(r[k] for r in rs)
        maxv=lambda k:max(r[k] for r in rs)
        spr=total("requests")-total("bg_words")
        if layout==0:
            p=prior[key,subset]
            for k,v in [('pass',sum(r["completed"]==r["requests"] for r in rs)),('bg_pass',sum(r['bg_finish_ns']>0 for r in rs)),('completed',total('completed')),('sprite_done',total('sprite_done')),('map_misses',total('map_misses')),('art_misses',total('art_misses')),('first_map_hits',total('first_map_hits'))]:
                assert v==int(p[k]),(key,subset,k,v,p[k])
        writer.writerow(dict(zip(fields,[key,layout,warm,subset,len(rs),
            sum(r["completed"]==r["requests"] for r in rs),sum(r["bg_finish_ns"]>0 for r in rs),
            maxv("finish_ns"),maxv("bg_finish_ns"),total("requests"),total("bg_words"),total("completed"),spr,total("sprite_done"),
            min(r["cpu_done"] for r in rs),maxv("max_cpu_ns"),maxv("pending_ns"),
            *[total(k) for k in "map_misses art_misses first_map_hits first_map_misses map_start_valid gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks page_switches chains".split()]])))

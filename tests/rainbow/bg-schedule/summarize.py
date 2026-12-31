import csv,collections,sys
layout,warm,burst=map(int,sys.argv[3:])
def read(path):
    rows=[]
    for r in csv.DictReader(open(path,newline="")):
        d={k:int(v) for k,v in r.items() if k!="case"}
        assert d['gfx_ticks']+d['cpu_ticks']+d['refresh_bus_ticks']+d['idle_ticks']==1143
        assert d['first_map_misses']<=d['map_misses']
        if not warm or d['y']==0: assert d['map_start_valid']==d['first_map_hits']==0
        if r["case"]=="directed": assert d["completed"]==d["requests"]
        rows.append((r["case"],d))
    assert len(rows)==590 and sum(k=="directed" for k,d in rows)==14
    return rows
baseline=read(sys.argv[1]);candidate=read(sys.argv[2])
groups=collections.defaultdict(list)
for (key,b),(key2,c) in zip(baseline,candidate):
    assert key==key2 and all(b[k]==c[k] for k in ("y","requests","bg_words","sprites","width"))
    assert b['early_sprites']==b['early_bursts']==0
    if key!="directed":groups[key].append((b,c))
assert len(groups)==4
prior={(r["case"],r["subset"]):r for r in csv.DictReader(open("../bg-page/profile-2-%d.csv"%warm,newline=""))}
fields="case layout warm burst subset lines base_pass pass base_bg_pass bg_pass base_bg_done bg_done base_sprite_done sprite_done sprite_requests base_finish_ns finish_ns base_min_cpu_done min_cpu_done base_max_cpu_ns max_cpu_ns base_max_pending_ns max_pending_ns base_page_switches page_switches base_chains chains early_sprites early_bursts bg_lost_lines bg_prefix_loss_lines cpu_fewer_lines cpu_latency_worse_lines pending_worse_lines sprite_gain_lines joint_gain_lines".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for key,pairs in groups.items():
    assert len(pairs)==144 and [b['y'] for b,c in pairs]==list(range(8))*18
    for subset,rs in [('all',pairs),('first',[(b,c) for b,c in pairs if b['y']==0]),('following',[(b,c) for b,c in pairs if b['y']>0])]:
        br=[b for b,c in rs];cr=[c for b,c in rs]
        def aggregate(rows,k,func=sum):return func(r[k] for r in rows)
        def bgdone(r):return r['completed']-r['sprite_done']
        def passed(rows):return sum(r['completed']==r['requests'] for r in rows)
        def bgpassed(rows):return sum(bgdone(r)==r['bg_words'] for r in rows)
        if layout==2:
            p=prior[key,subset]
            for k,v in [('pass',passed(br)),('bg_pass',bgpassed(br)),('completed',aggregate(br,'completed')),('sprite_done',aggregate(br,'sprite_done')),('map_misses',aggregate(br,'map_misses')),('art_misses',aggregate(br,'art_misses')),('first_map_hits',aggregate(br,'first_map_hits'))]:
                assert int(p[k])==v,(key,subset,k,p[k],v)
        sprreq=sum(r['requests']-r['bg_words'] for r in br)
        writer.writerow(dict(zip(fields,[key,layout,warm,burst,subset,len(rs),passed(br),passed(cr),bgpassed(br),bgpassed(cr),
            sum(bgdone(r) for r in br),sum(bgdone(r) for r in cr),aggregate(br,'sprite_done'),aggregate(cr,'sprite_done'),sprreq,
            aggregate(br,'finish_ns',max),aggregate(cr,'finish_ns',max),aggregate(br,'cpu_done',min),aggregate(cr,'cpu_done',min),
            aggregate(br,'max_cpu_ns',max),aggregate(cr,'max_cpu_ns',max),aggregate(br,'pending_ns',max),aggregate(cr,'pending_ns',max),
            aggregate(br,'page_switches'),aggregate(cr,'page_switches'),aggregate(br,'chains'),aggregate(cr,'chains'),
            aggregate(cr,'early_sprites'),aggregate(cr,'early_bursts'),
            sum(bgdone(b)==b['bg_words'] and bgdone(c)<c['bg_words'] for b,c in rs),
            sum(bgdone(c)<bgdone(b) for b,c in rs),sum(c['cpu_done']<b['cpu_done'] for b,c in rs),
            sum(c['max_cpu_ns']>b['max_cpu_ns'] for b,c in rs),sum(c['pending_ns']>b['pending_ns'] for b,c in rs),
            sum(c['sprite_done']>b['sprite_done'] for b,c in rs),
            sum(c['sprite_done']>b['sprite_done'] and bgdone(c)>=bgdone(b) and c['cpu_done']>=b['cpu_done'] and c['max_cpu_ns']<=b['max_cpu_ns'] and c['pending_ns']<=b['pending_ns'] for b,c in rs)])))

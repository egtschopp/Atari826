import csv, collections, pathlib, sys
root=pathlib.Path(sys.argv[1]); warm,opt,policy=map(int,sys.argv[2:])
def read(o,p):
    rows=[]
    with (root/f"lines-{o}-{p}.csv").open() as f:
        for r in csv.DictReader(f):
            d={k:int(v) for k,v in r.items() if k!="case"}
            assert d["gfx_ticks"]+d["cpu_ticks"]+d["refresh_bus_ticks"]+d["idle_ticks"]==1143
            assert d["first_map_misses"]<=d["map_misses"]
            if not warm or d["y"]==0: assert d["map_start_valid"]==d["first_map_hits"]==0
            if r["case"]=="directed": assert d["completed"]==d["requests"]
            for bit,k in [(1,"launches"),(2,"prefetch_arts"),(4,"batch_maps")]:
                if not o&bit: assert d[k]==0
            if not o: assert d["prepared_misses"]==d["spec_grants"]==d["blocked_ticks"]==0
            if p==0: assert d["blocked_ticks"]==0
            if p==4: assert d["spec_grants"]==0
            assert d["spec_grants"]<=d["prepared_misses"] and d["blocked_cpu_ticks"]<=d["blocked_ticks"]
            rows.append((r["case"],d))
    assert len(rows)==590 and sum(k=="directed" for k,d in rows)==14
    times=[[] for _ in rows]
    with (root/f"cpu-{o}-{p}.csv").open() as f:
        for line,i,t in csv.reader(f):
            line,i,t=map(int,(line,i,t));assert i==len(times[line]);times[line].append(t)
    assert all(len(t)==r["cpu_done"] for t,(_,r) in zip(times,rows))
    return rows,times
baseline,bt=read(0,0); candidate,ct=read(opt,policy)
def bg(r):return r["completed"]-r["sprite_done"]
def full(r):return r["completed"]==r["requests"]
def bgpass(r):return bg(r)==r["bg_words"]
def cpu_late(b,c):return sum(i>=len(c) or c[i]>v for i,v in enumerate(b))
prior={(r["case"],r["subset"]):r for r in csv.DictReader(open(f"../bg-page/profile-2-{warm}.csv"))}
previous={(r["case"],r["subset"]):r for r in csv.DictReader(open(f"../bg-bubble/profile-{warm}-{opt}.csv"))}
fields="case warm opt policy subset lines base_pass pass base_bg_pass bg_pass base_bg_done bg_done base_sprite_done sprite_done sprite_requests base_min_cpu_done min_cpu_done base_max_cpu_ns max_cpu_ns base_max_pending_ns max_pending_ns base_idle_ticks idle_ticks base_bg_no_req_idle bg_no_req_idle bg_no_req_saved bg_no_req_saved_max bg_no_req_worse_lines paired_bg_finished bg_finish_saved_ticks bg_finish_saved_max_ticks base_chains chains launches prefetch_arts batch_maps prepared_misses spec_grants blocked_ticks blocked_cpu_ticks bg_lost_lines bg_prefix_loss_lines cpu_fewer_lines cpu_latency_worse_lines pending_worse_lines cpu_later_lines cpu_later_requests sprite_gain_lines sprite_loss_lines joint_gain_lines qualifies".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
groups=collections.defaultdict(list)
for (key,b),(key2,c),x,y in zip(baseline,candidate,bt,ct):
    assert key==key2 and all(b[k]==c[k] for k in ("y","requests","bg_words","sprites","width"))
    groups[key].append((b,c,x,y))
assert len(groups)==5
for key,pairs in groups.items():
    if key=="directed": subsets=[("all",pairs)]
    else:
        assert len(pairs)==144 and [b['y'] for b,c,x,y in pairs]==list(range(8))*18
        subsets=[("all",pairs),("first",[p for p in pairs if p[0]["y"]==0]),("following",[p for p in pairs if p[0]["y"]>0])]
    for subset,rs in subsets:
        br=[b for b,c,x,y in rs];cr=[c for b,c,x,y in rs]
        def agg(rows,k,func=sum):return func(r[k] for r in rows)
        if key!="directed":
            p=prior[key,subset]
            for k,v in [("pass",sum(map(full,br))),("bg_pass",sum(map(bgpass,br))),("completed",agg(br,"completed")),("sprite_done",agg(br,"sprite_done")),("map_misses",agg(br,"map_misses")),("art_misses",agg(br,"art_misses")),("first_map_hits",agg(br,"first_map_hits"))]:
                assert int(p[k])==v,(key,subset,k,p[k],v)
        def clean(b,c,x,y):
            return bg(c)>=bg(b) and c["cpu_done"]>=b["cpu_done"] and c["max_cpu_ns"]<=b["max_cpu_ns"] and c["pending_ns"]<=b["pending_ns"] and cpu_late(x,y)==0
        onlyboth=[(b["bg_finish_ns"]-c["bg_finish_ns"])//50 for b,c,x,y in rs if bgpass(b) and bgpass(c)]
        idles=[b["bg_no_req_idle"]-c["bg_no_req_idle"] for b,c,x,y in rs]
        if policy==0:
            p=previous[key,subset]
            for k,v in [("pass",sum(map(full,cr))),("bg_pass",sum(map(bgpass,cr))),("bg_done",sum(map(bg,cr))),("sprite_done",agg(cr,"sprite_done")),("idle_ticks",agg(cr,"idle_ticks")),("bg_no_req_idle",agg(cr,"bg_no_req_idle")),("chains",agg(cr,"chains")),("cpu_later_requests",sum(cpu_late(x,y) for b,c,x,y in rs))]:
                assert int(p[k])==v,(key,subset,k,p[k],v)
        vals=[key,warm,opt,policy,subset,len(rs),sum(map(full,br)),sum(map(full,cr)),sum(map(bgpass,br)),sum(map(bgpass,cr)),sum(map(bg,br)),sum(map(bg,cr)),agg(br,"sprite_done"),agg(cr,"sprite_done"),sum(r["requests"]-r["bg_words"] for r in br),
              agg(br,"cpu_done",min),agg(cr,"cpu_done",min),agg(br,"max_cpu_ns",max),agg(cr,"max_cpu_ns",max),agg(br,"pending_ns",max),agg(cr,"pending_ns",max),
              agg(br,"idle_ticks"),agg(cr,"idle_ticks"),agg(br,"bg_no_req_idle"),agg(cr,"bg_no_req_idle"),sum(idles),max(idles),sum(v<0 for v in idles),len(onlyboth),sum(onlyboth),max(onlyboth,default=0),
              agg(br,"chains"),agg(cr,"chains"),agg(cr,"launches"),agg(cr,"prefetch_arts"),agg(cr,"batch_maps"),agg(cr,"prepared_misses"),agg(cr,"spec_grants"),agg(cr,"blocked_ticks"),agg(cr,"blocked_cpu_ticks"),
              sum(bgpass(b) and not bgpass(c) for b,c,x,y in rs),sum(bg(c)<bg(b) for b,c,x,y in rs),sum(c["cpu_done"]<b["cpu_done"] for b,c,x,y in rs),sum(c["max_cpu_ns"]>b["max_cpu_ns"] for b,c,x,y in rs),sum(c["pending_ns"]>b["pending_ns"] for b,c,x,y in rs),sum(cpu_late(x,y)>0 for b,c,x,y in rs),sum(cpu_late(x,y) for b,c,x,y in rs),sum(c["sprite_done"]>b["sprite_done"] for b,c,x,y in rs),sum(c["sprite_done"]<b["sprite_done"] for b,c,x,y in rs),sum(c["sprite_done"]>b["sprite_done"] and clean(b,c,x,y) for b,c,x,y in rs),int(agg(cr,"sprite_done")>agg(br,"sprite_done") and all(clean(*p) and p[1]["sprite_done"]>=p[0]["sprite_done"] for p in rs))]
        assert len(vals)==len(fields)
        writer.writerow(dict(zip(fields,vals)))

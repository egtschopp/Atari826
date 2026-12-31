import csv,collections,pathlib,sys
root=pathlib.Path(sys.argv[1]);warm,opt,policy=map(int,sys.argv[2:])
GRANT_MAX=22;DONE_MAX=28
def read(o,p):
    rows=[]
    with (root/f"lines-{o}-{p}.csv").open() as f:
        for r in csv.DictReader(f):
            d={k:int(v) for k,v in r.items() if k!="case"}
            assert d["gfx_ticks"]+d["cpu_ticks"]+d["refresh_bus_ticks"]+d["idle_ticks"]==1143
            if r["case"]=="directed": assert d["completed"]==d["requests"]
            rows.append((r["case"],d))
    assert len(rows)==590 and sum(k=="directed" for k,d in rows)==14
    events=[{"G":[],"D":[]} for _ in rows]
    with (root/f"event-{o}-{p}.csv").open() as f:
        for line,i,kind,t in csv.reader(f):
            line,i,t=map(int,(line,i,t));e=events[line][kind]
            assert i==len(e);e.append(t)
    for (key,d),e in zip(rows,events):
        period=16 if key.endswith("800") else 8
        cap=18 if period==16 else 22
        n=(1142//period)+1
        g,done=e["G"],e["D"]
        assert len(g)==len(done)==n
        assert sum(t<=1143 for t in done)==d["cpu_done"]
        visible=[max(i*period,g[i-1]+1 if i else 0) for i in range(n)]
        assert all(a<=v<=b<=c for a,v,b,c in zip(range(0,n*period,period),visible,g,done))
        assert all(done[i]>=done[i-1] for i in range(1,n))
        d["full_cpu"]=n
        d["max_visible_grant"]=max(b-v for b,v in zip(g,visible))
        d["max_visible_done"]=max(c-v for c,v in zip(done,visible))
        d["max_full_latency"]=max(c-i*period for i,c in enumerate(done))
        d["hard_violations"]=sum(b-v>GRANT_MAX or c-v>DONE_MAX for b,c,v in zip(g,done,visible))
        d["replay_violations"]=sum(c-i*period>cap for i,c in enumerate(done))
        # Every deadline already due at cutoff must have completed by cutoff.
        d["due_missed"]=sum(i*period+cap<=1143 and c>1143 for i,c in enumerate(done))
        assert d["hard_violations"]==0,(key,o,p,d)
    return rows
baseline=read(0,0);candidate=read(opt,policy)
def bg(r):return r["completed"]-r["sprite_done"]
def bgpass(r):return bg(r)==r["bg_words"]
def full(r):return r["completed"]==r["requests"]
old={(r["case"],r["subset"]):r for r in csv.DictReader(open(f"../bg-admission/profile-{warm}-{opt}-{policy}.csv"))}
groups=collections.defaultdict(list)
for (k,b),(k2,c) in zip(baseline,candidate):
    assert k==k2 and all(b[x]==c[x] for x in ("y","requests","bg_words","sprites","width"))
    groups[k].append((b,c))
assert len(groups)==5
fields="case warm opt policy lines base_bg_pass bg_pass base_bg_done bg_done base_sprite_done sprite_done base_cpu_min cpu_min base_cpu_requests cpu_requests base_max_full_ns max_full_ns base_visible_grant_ns visible_grant_ns base_visible_done_ns visible_done_ns base_hard_violations hard_violations base_replay_violations replay_violations base_due_missed due_missed base_max_pending_ns max_pending_ns bg_prefix_loss_lines sprite_loss_lines cpu_fewer_lines contract_gain_lines service_pass graphics_no_loss".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for key,rs in groups.items():
    br,cr=zip(*rs)
    def agg(rows,k,f=sum):return f(r[k] for r in rows)
    def service(b,c):
        return c["hard_violations"]==0 and c["replay_violations"]==0 and c["due_missed"]==0 and c["cpu_done"]>=b["cpu_done"]
    def graphics(b,c):return bg(c)>=bg(b) and c["sprite_done"]>=b["sprite_done"]
    prior=old[key,"all"]
    for k,v in [("base_bg_pass",sum(map(bgpass,br))),("bg_pass",sum(map(bgpass,cr))),("base_bg_done",sum(map(bg,br))),("bg_done",sum(map(bg,cr))),("base_sprite_done",agg(br,"sprite_done")),("sprite_done",agg(cr,"sprite_done")),("base_min_cpu_done",agg(br,"cpu_done",min)),("min_cpu_done",agg(cr,"cpu_done",min)),("base_max_cpu_ns",agg(br,"max_cpu_ns",max)),("max_cpu_ns",agg(cr,"max_cpu_ns",max)),("base_idle_ticks",agg(br,"idle_ticks")),("idle_ticks",agg(cr,"idle_ticks"))]:
        assert int(prior[k])==v,(key,k,prior[k],v)
    vals=[key,warm,opt,policy,len(rs),sum(map(bgpass,br)),sum(map(bgpass,cr)),sum(map(bg,br)),sum(map(bg,cr)),agg(br,"sprite_done"),agg(cr,"sprite_done"),agg(br,"cpu_done",min),agg(cr,"cpu_done",min),agg(br,"full_cpu"),agg(cr,"full_cpu"),agg(br,"max_full_latency",max)*50,agg(cr,"max_full_latency",max)*50,agg(br,"max_visible_grant",max)*50,agg(cr,"max_visible_grant",max)*50,agg(br,"max_visible_done",max)*50,agg(cr,"max_visible_done",max)*50,agg(br,"hard_violations"),agg(cr,"hard_violations"),agg(br,"replay_violations"),agg(cr,"replay_violations"),agg(br,"due_missed"),agg(cr,"due_missed"),agg(br,"pending_ns",max),agg(cr,"pending_ns",max),sum(bg(c)<bg(b) for b,c in rs),sum(c["sprite_done"]<b["sprite_done"] for b,c in rs),sum(c["cpu_done"]<b["cpu_done"] for b,c in rs),sum(c["sprite_done"]>b["sprite_done"] and service(b,c) and graphics(b,c) for b,c in rs),int(all(service(b,c) for b,c in rs)),int(all(graphics(b,c) for b,c in rs))]
    assert len(vals)==len(fields)
    writer.writerow(dict(zip(fields,vals)))

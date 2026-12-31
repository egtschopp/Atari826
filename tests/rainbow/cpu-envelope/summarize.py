import csv,sys,collections,pathlib
root=pathlib.Path(sys.argv[1]);age,warm=map(int,sys.argv[2:])
rows=[]
with (root/'lines.csv').open() as f:
    for r in csv.DictReader(f):
        d={k:int(v) for k,v in r.items() if k!='case'}
        assert d['gfx_ticks']+d['cpu_ticks']+d['refresh_bus_ticks']+d['idle_ticks']==1143
        if r['case']=='directed': assert d['completed']==d['requests']
        rows.append(dict(case=r['case'],**d))
assert len(rows)==590 and sum(r['case']=='directed' for r in rows)==14
events=[{'G':[],'D':[]} for _ in rows]
with (root/'events.csv').open() as f:
    for line,i,kind,t in csv.reader(f):
        line,i,t=map(int,(line,i,t));e=events[line][kind];assert i==len(e);e.append(t)
for d,e in zip(rows,events):
    period=16 if d['case'].endswith('800') else 8
    cap=18 if period==16 else 22
    n=1142//period+1
    g,done=e['G'],e['D']
    assert len(g)==len(done)==n
    assert sum(t<=1143 for t in done)==d['cpu_done']
    visible=[max(i*period,g[i-1]+1 if i else 0) for i in range(n)]
    assert all(a<=v<=b<=c for a,v,b,c in zip(range(0,n*period,period),visible,g,done))
    assert all(done[i]>=done[i-1] for i in range(1,n))
    d.update(full_cpu=n,max_visible_grant=max(b-v for b,v in zip(g,visible)),
        max_visible_done=max(c-v for c,v in zip(done,visible)),
        max_full_latency=max(c-i*period for i,c in enumerate(done)),
        hard_violations=sum(b-v>age+12 or c-v>age+18 for b,c,v in zip(g,done,visible)),
        replay_violations=sum(c-i*period>cap for i,c in enumerate(done)),
        due_missed=sum(i*period+cap<=1143 and c>1143 for i,c in enumerate(done)),
        bg_done=d['completed']-d['sprite_done'])
    assert not d['hard_violations'],d
with (root/'qualified-lines.csv').open('w') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
groups=collections.defaultdict(list)
for r in rows:groups[r['case']].append(r)
prior={r['case']:r for r in csv.DictReader(open(f'../cpu-service/profile-{warm}-2-3.csv'))}
fields='case warm age lines bg_pass bg_done sprite_done cpu_min full_cpu max_full_ns visible_grant_ns visible_done_ns hard_violations replay_violations due_missed'.split()
w=csv.DictWriter(sys.stdout,fieldnames=fields);w.writeheader()
for case,rs in groups.items():
    def agg(k,f=sum):return f(r[k] for r in rs)
    vals=[case,warm,age,len(rs),sum(r['bg_done']==r['bg_words'] for r in rs),agg('bg_done'),agg('sprite_done'),agg('cpu_done',min),agg('full_cpu'),agg('max_full_latency',max)*50,agg('max_visible_grant',max)*50,agg('max_visible_done',max)*50,agg('hard_violations'),agg('replay_violations'),agg('due_missed')]
    out=dict(zip(fields,vals))
    if age==8:
        for k,p in [('lines','lines'),('bg_pass','bg_pass'),('bg_done','bg_done'),('sprite_done','sprite_done'),('cpu_min','cpu_min'),('full_cpu','cpu_requests'),('max_full_ns','max_full_ns'),('visible_grant_ns','visible_grant_ns'),('visible_done_ns','visible_done_ns')]:
            assert int(prior[case][p])==out[k],(case,k,prior[case][p],out[k])
    w.writerow(out)

import csv,collections,pathlib,sys
root=pathlib.Path(sys.argv[1]);warm,offset=map(int,sys.argv[2:])
def read(opt,policy):
    with (root/f'lines-{opt}-{policy}.csv').open() as f:
        rows=[{k:int(v) if k!='case' else v for k,v in r.items()} for r in csv.DictReader(f)]
    assert len(rows)==302
    for r in rows:
        assert r['gfx_ticks']+r['cpu_ticks']+r['refresh_bus_ticks']+r['idle_ticks']==1143
        assert r['max_cpu_cycles']<=12 and r['max_grant_ticks']<=20 and r['max_retire_ticks']<=25
        assert r['reads']>0 and r['instructions']>0 and r['writes']>0 and r['data_reads']>0
        assert r['completed']<=r['requests'] and r['sprite_done']<=r['requests']-r['bg_words']
        r['bg_done']=r['completed']-r['sprite_done']
        if r['case']=='directed':assert r['completed']==r['requests']
    return rows
base,cand=read(0,0),read(2,3)
groups=collections.defaultdict(list)
for b,c in zip(base,cand):
    assert all(b[k]==c[k] for k in ('case','y','requests','bg_words'))
    groups[b['case']].append((b,c))
fields='case warm offset lines bg_pass_base bg_pass_candidate full_pass_base full_pass_candidate bg_base bg_candidate sprite_base sprite_candidate instructions_base instructions_candidate loops_base loops_candidate reads_base reads_candidate writes_base writes_candidate data_reads_base data_reads_candidate max_cpu_cycles_base max_cpu_cycles_candidate max_grant_base max_grant_candidate max_retire_base max_retire_candidate bg_loss_lines sprite_loss_lines instruction_fewer_lines'.split()
w=csv.DictWriter(sys.stdout,fieldnames=fields);w.writeheader()
for key,rs in groups.items():
    b,c=zip(*rs)
    def agg(r,k,fn=sum):return fn(v[k] for v in r)
    def pair(k,fn=sum):return [agg(b,k,fn),agg(c,k,fn)]
    vals=[key,warm,offset,len(rs),
          sum(r['bg_done']==r['bg_words'] for r in b),sum(r['bg_done']==r['bg_words'] for r in c),
          sum(r['completed']==r['requests'] for r in b),sum(r['completed']==r['requests'] for r in c),
          *pair('bg_done'),*pair('sprite_done'),*pair('instructions'),*pair('loops'),
          *pair('reads'),*pair('writes'),*pair('data_reads'),*pair('max_cpu_cycles',max),
          *pair('max_grant_ticks',max),*pair('max_retire_ticks',max),
          sum(y['bg_done']<x['bg_done'] for x,y in rs),sum(y['sprite_done']<x['sprite_done'] for x,y in rs),
          sum(y['instructions']<x['instructions'] for x,y in rs)]
    assert len(fields)==len(vals)
    w.writerow(dict(zip(fields,vals)))

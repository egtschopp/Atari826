import csv,sys,collections,pathlib
warm=int(sys.argv[1])
def read(age):
    with open(f'age-{age}-warm-{warm}/qualified-lines.csv') as f:
        return [{k:int(v) if k!='case' else v for k,v in r.items()} for r in csv.DictReader(f)]
a,b=read(8),read(7)
assert len(a)==len(b)==590
groups=collections.defaultdict(list)
for x,y in zip(a,b):
    assert all(x[k]==y[k] for k in ('case','y','requests','bg_words','sprites','width'))
    groups[x['case']].append((x,y))
fields='case warm lines bg8 bg7 bg_pass8 bg_pass7 sprite8 sprite7 bg_loss_lines sprite_loss_lines cpu_fewer_lines cpu_replay_violations cpu_due_missed'.split()
w=csv.DictWriter(sys.stdout,fieldnames=fields);w.writeheader()
for k,rs in groups.items():
    x,y=zip(*rs)
    def agg(rr,key):return sum(r[key] for r in rr)
    vals=[k,warm,len(rs),agg(x,'bg_done'),agg(y,'bg_done'),sum(r['bg_done']==r['bg_words'] for r in x),sum(r['bg_done']==r['bg_words'] for r in y),agg(x,'sprite_done'),agg(y,'sprite_done'),sum(v['bg_done']<u['bg_done'] for u,v in rs),sum(v['sprite_done']<u['sprite_done'] for u,v in rs),sum(v['cpu_done']<u['cpu_done'] for u,v in rs),agg(y,'replay_violations'),agg(y,'due_missed')]
    w.writerow(dict(zip(fields,vals)))

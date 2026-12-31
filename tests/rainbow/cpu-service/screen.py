# Archived cutoff-only screen, not a full-drain latency qualification.
import csv,sys,pathlib
root=pathlib.Path(__file__).resolve().parent.parent/"bg-admission"
fields="warm opt policy screen sprite_delta failed_cases".split()
writer=csv.DictWriter(sys.stdout,fieldnames=fields);writer.writeheader()
for warm in (0,1):
    for opt,policy in [(7,p) for p in range(5)]+[(2,p) for p in range(1,5)]:
        with (root/f"profile-{warm}-{opt}-{policy}.csv").open() as f:
            rows=[r for r in csv.DictReader(f) if r["subset"]=="all"]
        assert len(rows)==5
        failed=[r["case"] for r in rows if int(r["bg_prefix_loss_lines"]) or int(r["sprite_loss_lines"]) or int(r["cpu_fewer_lines"]) or max(int(r["max_cpu_ns"]),int(r["max_pending_ns"]))>(900 if r["case"].endswith("800") else 1100)]
        writer.writerow(dict(zip(fields,[warm,opt,policy,int(not failed),sum(int(r["sprite_done"])-int(r["base_sprite_done"]) for r in rows),";".join(failed)])))

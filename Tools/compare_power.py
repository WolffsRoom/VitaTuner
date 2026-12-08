"""Charge-based comparison of VitaTuner session CSVs. Match gameplay and settings manually."""
import argparse,csv,statistics,collections
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("fixed",type=Path);p.add_argument("ace",type=Path)
p.add_argument("--target",type=int,choices=[30,60],default=30)
p.add_argument("--min-samples",type=int,default=120)
a=p.parse_args()
if a.fixed.name[:9]!=a.ace.name[:9]:raise SystemExit("Different title IDs")
def load(path,adaptive):
 rows=[]
 with path.open(encoding="utf-8",newline="") as f:
  for r in csv.DictReader(f):
   try:d={k:int(v) for k,v in r.items()}
   except (TypeError,ValueError):continue
   if not 0<d["ma"]<=5000 or not d["fps_x10"] or d["locks"]!=3:continue
   if adaptive:
    if not d["adaptive"] or d["target"]!=a.target:continue
   elif d["adaptive"] or d["cpu"]!=444 or d["gpu"]!=222:continue
   rows.append(d)
 return rows
fixed,ace=load(a.fixed,False),load(a.ace,True)
def group(rows):
 g=collections.defaultdict(list)
 for r in rows:g[r["xbar"],r["bus"]].append(r)
 return g
f,g=group(fixed),group(ace)
for key in sorted(f.keys()&g.keys()):
 x,y=f[key],g[key]
 if min(len(x),len(y))<a.min_samples:continue
 im,ia=[statistics.mean(r["ma"] for r in z) for z in (x,y)]
 fm,fa=[statistics.mean(r["fps_x10"] for r in z)/10 for z in (x,y)]
 print("XBAR/BUS",key,"samples fixed/ACE",len(x),len(y),"FPS",round(fm,2),round(fa,2))
 print("mA",round(im,2),round(ia,2),"charge reduction %",round(100*(1-ia/im),2))
 print("Estimated additional minutes per fixed-clock hour",round(60*(im/ia-1),2))
 if abs(fm-fa)>a.target*.05:print("WARNING: FPS differs materially; not equivalent performance")
 print("Match scene, brightness, sound, network and battery state manually. This is an extrapolation, not a measured runtime gain.")
 break
else:raise SystemExit("No comparable clock-domain group with enough valid samples")

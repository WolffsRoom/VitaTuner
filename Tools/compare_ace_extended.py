"""Compare controlled same-title conventional and experimental ACE gameplay."""
import argparse,csv,statistics as st,collections
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("conventional",type=Path);p.add_argument("experimental",type=Path)
p.add_argument("--target",type=int,choices=[30,60],default=30)
p.add_argument("--min-samples",type=int,default=120)
a=p.parse_args()
if a.conventional.name[:9]!=a.experimental.name[:9]:raise SystemExit("Different title IDs")
CPU={222:(6,0),243:(7,4),245:(7,4),284:(7,2),285:(7,2),308:(7,1),310:(7,1),333:(7,0),358:(14,3),360:(14,3),385:(14,2),420:(14,1),444:(14,0),500:(15,0)}
GPU={111:3,133:4,166:5,190:6,222:7}
def load(path,ext):
 g=collections.defaultdict(list);rejected=0
 with path.open(encoding="utf-8",newline="") as f:
  for r in csv.DictReader(f):
   try:d={k:int(v) for k,v in r.items()}
   except (ValueError,TypeError):continue
   if d.get("ext_recovery",0):continue
   if not d["adaptive"] or d["target"]!=a.target or not d["fps_x10"] or d["locks"]!=3 or d.get("ext_mode",0)!=ext:continue
   if ext and (d.get("register_valid")!=3 or CPU.get(d["cpu"])!=(d.get("arm_sel"),d.get("arm_div")) or GPU.get(d["gpu"],-1)*65537!=d.get("gpu_reg")):
    rejected+=1;continue
   g[(d["mode"],d["xbar"],d["bus"])].append(d)
 return g,rejected
c,cr=load(a.conventional,0);e,er=load(a.experimental,1)
print("Rejected unverified rows:",cr,er)
keys=[k for k in c.keys()&e.keys() if min(len(c[k]),len(e[k]))>=a.min_samples]
if not keys:raise SystemExit("No comparable mode/BUS/XBAR group with enough FPS samples")
for key in sorted(keys,key=lambda k:-min(len(c[k]),len(e[k]))):
 print("Mode/XBAR/BUS",key)
 for label,z in (("standard",c[key]),("extended",e[key])):
  fps=st.mean(r["fps_x10"] for r in z)/10
  p90=[r.get("p90_us",0) for r in z if r.get("p90_us",0)>0]
  dwell=collections.Counter((r["cpu"],r["gpu"]) for r in z)
  print(label,"samples",len(z),"avg FPS",round(fps,2),"median p90 ms",round(st.median(p90)/1000,2) if p90 else None)
  print("clock pair sample share",[(k,round(v/len(z)*100,1)) for k,v in dwell.most_common()])
  print("estimated CPU/GPU sample share",round(sum(r.get("cpu_est",0) for r in z)/len(z)*100,1),round(sum(r.get("gpu_est",0) for r in z)/len(z)*100,1))
 x,y=([r for r in z if 0<r["ma"]<=5000] for z in (c[key],e[key]))
 if min(len(x),len(y))<a.min_samples:
  print("Insufficient battery-discharge samples; FPS comparison only.");continue
 im,ia=[st.mean(r["ma"] for r in z) for z in (x,y)]
 fm,fa=[st.mean(r["fps_x10"] for r in z)/10 for z in (x,y)]
 print("Battery samples",len(x),len(y),"FPS",round(fm,2),round(fa,2),"mA",round(im,2),round(ia,2))
 print("Charge reduction %",round(100*(1-ia/im),2),"estimated extra min per conventional ACE hour",round(60*(im/ia-1),2))
 if abs(fm-fa)>a.target*.05:print("WARNING: performance differs materially")
 print("Same scene, brightness, sound, wireless, temperature and battery state required. Extrapolation, not measured battery life.")

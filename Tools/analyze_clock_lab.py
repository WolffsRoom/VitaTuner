"""Analyze copied Clock Lab series and GPU Bench CSV files. No hardware writes."""
import argparse,csv,statistics,collections
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("files",nargs="+",type=Path);a=p.parse_args()
for f in a.files:
 with f.open(encoding="utf-8",newline="") as src:rows=list(csv.DictReader(src))
 if not rows:continue
 print(f.name)
 if "request_id" in rows[0]:
  req=int(rows[0]["request_id"])
  groups=collections.defaultdict(list)
  for r in rows:groups[int(r["phase"])].append({k:int(v) for k,v in r.items()})
  print("domain", "GPU" if req>=1000 else "CPU", "requested",req%1000,"rc",rows[0]["request_rc"],"restore rc",rows[0]["restore_rc"])
  for phase,rs in sorted(groups.items()):
   name=("before","trial","after")[phase]
   r=rs[0]
   if "register_valid" in r:
    valid=r["register_valid"]
    print(name,"ARM register pair",(hex(r["arm_select"]),hex(r["arm_divider"])) if valid&1 else "unavailable")
    print(name,"GPU register",hex(r["gpu_select"]) if valid&2 else "unavailable","core/mp selectors",((r["gpu_select"]>>16)&7,r["gpu_select"]&7) if valid&2 else "unavailable")
   if req>=1000:
    r=rs[0];w=r["selector_word"];print(name,"GPU core/mp",r["gpu_core_mhz"],r["gpu_mp_mhz"],"read rc",r["gpu_read_rc"],"hook",r["selector_hook"],"seq",r["selector_seq"],"observed selector",(w>>8&7,w&7) if w&0x80000000 else None)
   else:
    bycore=collections.defaultdict(list)
    for r in rs:
     if r["elapsed_us"]>0 and r["core_before"]==r["core_after"] and r["iterations"]==32768:bycore[r["core_before"]].append(r["elapsed_us"])
    for core,vs in sorted(bycore.items()):print(name,"core",core,"n",len(vs),"median us",statistics.median(vs),"range",min(vs),max(vs))
 elif "workload" in rows[0]:
  groups=collections.defaultdict(list)
  for r in rows:
   if int(r["gl_error"]) or int(r["elapsed_us"])<=0:continue
   if any(r[k+"_before"]!=r[k+"_after"] for k in ("cpu","gpu","bus","xbar")):continue
   if any(int(r[k+"_before"])<=0 for k in ("cpu","gpu","bus","xbar")):continue
   groups[(r["workload"],r["cpu_before"],r["gpu_before"],r["bus_before"],r["xbar_before"])].append(int(r["elapsed_us"]))
  for k,vs in sorted(groups.items()):print(k,"n",len(vs),"median us",statistics.median(vs),"range",min(vs),max(vs))

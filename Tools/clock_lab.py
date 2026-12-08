"""Explicit one-shot Clock Lab request or decode a result. Use only on the test Vita."""
import argparse,ftplib,io,struct
MAGIC=0x314c4356
BASE="ur0:/data/VitaTuner/"
p=argparse.ArgumentParser()
p.add_argument("--host",required=True)
p.add_argument("--port",type=int,default=1337)
p.add_argument("--request",type=int,choices=[41,83,111,126,147,166,181,209,222,251,292,333,389,444,468,500,1041,1055,1062,1072,1083,1095,1111,1125,1147,1166,1181,1200,1209,1222])
p.add_argument("--pid",type=int,help="Live foreground game PID from current shell.log. Manual mode only.")
p.add_argument("--result",action="store_true")
a=p.parse_args()
if (a.request is not None)==a.result:p.error("Choose --request or --result")
if a.request is not None and not a.pid:p.error("--pid required; start in Manual at a known 222/333/444 MHz clock")
with ftplib.FTP() as f:
 f.connect(a.host,a.port,timeout=8);f.login()
 if a.request is not None:
  raw=struct.pack("<III",MAGIC,a.request,a.pid)
  f.storbinary("STOR "+BASE+"clock_lab.request.tmp",io.BytesIO(raw))
  f.rename(BASE+"clock_lab.request.tmp",BASE+"clock_lab.request")
  print("One-shot request queued for PID",a.pid,a.request,"MHz. No raw PLL writes.")
 else:
  b=io.BytesIO();f.retrbinary("RETR "+BASE+"clock_lab.result",b.write);raw=b.getvalue()
  if len(raw)!=280:raise SystemExit("Unexpected result size")
  magic,requested,before,rc,reported,restore,restored=struct.unpack_from("<II5i",raw)
  if magic!=MAGIC:raise SystemExit("Bad magic")
  print("domain", "GPU" if requested>=1000 else "CPU", "requested",requested%1000,"before",before,"return",rc,"readback",reported,"restore",restore,"restored",restored)
  for i,name in enumerate(("before","trial","after")):
   m,us,iterations,cycles,div,core1,core2,valid,selector,*words=struct.unpack_from("<21I",raw,28+i*84)
   if m!=MAGIC:print(name,"no measurement");continue
   print(name,"us",us,"iterations",iterations,"core",core1,core2,"PMU estimate MHz",cycles*div/us if valid and us else "unavailable")
   if selector:print("selector bytes (local diagnostic)",struct.pack("<12I",*words).hex())

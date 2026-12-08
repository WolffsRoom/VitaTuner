"""Compile-only validation using SDK 3.570 and the GrapheneCt VDSuite extension."""
from pathlib import Path
import argparse, os, subprocess, sys
root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser()
ap.add_argument("--sdk", required=True, type=Path)
ap.add_argument("--kernel-only", action="store_true")
ap.add_argument("--ext",type=Path,default=root/"_deps/vdsuite-ext/sdk",help="Path to separately installed Vita Development Suite Ext SDK")
args=ap.parse_args()
sdk=args.sdk.resolve(); ext=args.ext.resolve(); out=root/"_build/snc"; out.mkdir(parents=True,exist_ok=True)
env=os.environ.copy(); env["SCE_PSP2_SDK_DIR"]=str(sdk); env["PATH"]=str(sdk/"host_tools/build/bin")+";"+env["PATH"]
compiler=sdk/"host_tools/build/bin/psp2snc.exe"
ok=True
for role, folder in [("kernel","PSVshellPlus_Kernel"),("user","PSVshellPlus_Shell")]:
 if args.kernel_only and role!="kernel": continue
 for src in sorted((root/folder).iterdir()):
  if src.suffix not in (".c",".cpp"): continue
  stem=role+"_"+src.stem
  cmd=[str(compiler),"-c","-O2","-DNDEBUG","-DSCE_DBG_LOGGING_ENABLED=0","-I"+str(ext/"target/include/vdsuite"/role),"-I"+str(ext/"target/include/vdsuite/common"),"-I"+str(sdk/"target/include"),"-I"+str(sdk/"target/include_common"),str(src),"-o",str(out/(stem+".o"))]
  if src.suffix==".cpp": cmd.insert(1,"-Xstd=cpp11")
  proc=subprocess.run(cmd,env=env,capture_output=True,text=True,errors="replace")
  (out/(stem+".log")).write_text(proc.stdout+proc.stderr,encoding="utf-8")
  print(stem,proc.returncode)
  ok &= proc.returncode==0
sys.exit(0 if ok else 1)

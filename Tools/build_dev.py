"""Build the experimental VitaTuner modules and RCO using SNC and local homebrew tools."""
from pathlib import Path
import argparse, hashlib, os, shutil, struct, subprocess, sys
root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser()
ap.add_argument("--sdk",required=True,type=Path)
ap.add_argument("--unmake",required=True,type=Path)
ap.add_argument("--make",required=True,type=Path)
ap.add_argument("--ext",type=Path,default=root/"_deps/vdsuite-ext/sdk",help="Path to separately installed Vita Development Suite Ext SDK")
args=ap.parse_args()
sdk=args.sdk.resolve(); ext=args.ext.resolve(); out=root/"_build/snc"
out.mkdir(parents=True,exist_ok=True)
env=os.environ.copy(); env["SCE_PSP2_SDK_DIR"]=str(sdk); env["PATH"]=str(sdk/"host_tools/build/bin")+";"+env["PATH"]
compiler=sdk/"host_tools/build/bin/psp2snc.exe"; linker=sdk/"host_tools/build/bin/psp2ld.exe"
def run(label,cmd,cwd=out):
 result=subprocess.run(list(map(str,cmd)),cwd=cwd,env=env,capture_output=True,text=True,errors="replace")
 (out/(label+".log")).write_text(result.stdout+result.stderr,encoding="utf-8")
 print(label,result.returncode,flush=True)
 if result.returncode: raise RuntimeError(label+" failed: "+(result.stdout+result.stderr)[-3500:])
run("compile_all",[sys.executable,root/"Tools/compile_objects.py","--sdk",sdk,"--ext",ext])
inc=["-I"+str(ext/"target/include/vdsuite/user"),"-I"+str(ext/"target/include/vdsuite/common"),"-I"+str(sdk/"target/include"),"-I"+str(sdk/"target/include_common")]
run("settings_compile",[compiler,"-c","-O2","-DNDEBUG","-DSCE_DBG_LOGGING_ENABLED=0",*inc,root/"PSVshellPlus_Settings/settings.c","-o",out/"settings.o"])
emd=root/"PSVshellPlus_Kernel/lib.emd"; armlibgen=sdk/"host_tools/build/bin/armlibgen.exe"
shutil.copy2(emd,out/"lib.emd")
run("stub",[armlibgen,"--dump","lib.emd","--stub-archive"])
run("entry",[armlibgen,emd,"--entry-src",out/"lib.s"])
run("entry_compile",[compiler,out/"lib.s","-c","-o",out/"lib.o"])
libs_path=["-L"+str(ext/"target/lib/vdsuite"),"-L"+str(sdk/"target/lib")]
klibs=["SceDebugForDriver_stub","SceSysmemForDriver_stub","SceThreadmgrForDriver_stub","SceSysclibForDriver_stub","ScePowerForDriver_stub","SceDisplayForDriver_stub","SceCtrlForDriver_stub","SceProcessmgrForDriver_stub","SceSysrootForKernel_stub","taihenForKernel_stub","taihenModuleUtils_stub"]
run("kernel_link",[compiler,"--oformat=prx","-Wl,--prx-no-runtime-support","-o",out/"VitaTuner_Kernel.elf",*sorted(out.glob("kernel_*.o")),out/"lib.o",*libs_path,*["-l"+x for x in klibs]])
slibs=["ScePafTopLevel_stub_weak","ScePafStdc_stub_weak","ScePafCommon_stub_weak","ScePafWidget_stub_weak","ScePafThread_stub_weak","ScePafResource_stub_weak","ScePafGraphics_stub_weak","ScePafMisc_stub_weak","SceLibKernel_stub","SceThreadMgr_stub","SceThreadmgrCoredumpTime_stub","SceAppMgrUser_stub","SceAppMgr_stub","SceSysmodule_stub","SceVshBridge_stub","SceDisplay_stub","ScePower_stub","SceRtcUser_stub","SceCodecEngineWrapper_stub","taihen_stub","SceRegMgr_stub_weak","snc"]
run("shell_link_direct",[linker,"--oformat=prx","--no-required-files","--no-standard-libraries","-o",out/"VitaTuner_Shell.elf",*sorted(out.glob("user_*.o")),out/"libPSVshellPlus_KernelForUser_stub.a",*libs_path,*["-l"+x for x in slibs]])
run("settings_link",[linker,"--oformat=prx","--no-required-files","--no-standard-libraries","-o",out/"VitaTuner_Settings.elf",out/"settings.o",*libs_path,*["-l"+x for x in ["SceLibKernel_stub","SceThreadMgr_stub","SceIofilemgr_stub","ScePower_stub_weak","taihen_stub","SceRegMgr_stub_weak","snc"]]])
def segments(data):
 assert data[:4]==b"\x7fELF" and data[4:6]==b"\x01\x01"
 assert struct.unpack_from("<H",data,18)[0]==40
 phoff=struct.unpack_from("<I",data,28)[0]
 phsize,phnum=struct.unpack_from("<HH",data,42)
 result=[]
 entry=struct.unpack_from("<I",data,24)[0]
 entry_seg,entry_off=entry>>30,entry&0x3fffffff
 for i in range(phnum):
  typ,offset,va,pa,filesz,memsz,flags,align=struct.unpack_from("<8I",data,phoff+i*phsize)
  assert offset+filesz<=len(data)
  payload=bytearray(data[offset:offset+filesz])
  # vita-make-fself regenerates the module fingerprint at SceModuleInfo+0x34.
  # Compare the code, data, relocations, import/export tables and all other bytes.
  if i==entry_seg and typ==1 and entry_off+0x38<=len(payload):
   payload[entry_off+0x34:entry_off+0x38]=b"\0"*4
  result.append((typ,va,pa,filesz,memsz,flags,align,bytes(payload)))
 return result
for name,suffix in [("Kernel","skprx"),("Shell","suprx"),("Settings","suprx")]:
 raw=out/("raw_"+name+".self")
 shutil.copy2(out/("VitaTuner_"+name+".elf"),raw)
 src=Path(str(raw)+".elf")
 if src.exists():src.unlink()
 run("unmake_"+name,[args.unmake,raw])
 dst=out/("VitaTuner_"+name+"."+suffix)
 run("pack_"+name,[args.make,"-c",src,dst])
 assert dst.read_bytes()[:4]==b"SCE\0"
 verify=out/("verify_"+name+".self");shutil.copy2(dst,verify)
 verified=Path(str(verify)+".elf")
 if verified.exists():verified.unlink()
 run("verify_"+name,[args.unmake,verify])
 assert segments(src.read_bytes())==segments(verified.read_bytes()),"Roundtrip ELF segments mismatch"
 print(name,"ARM ELF segment roundtrip PASS",dst.stat().st_size,flush=True)
stage=root/"_build/rco";stage.mkdir(exist_ok=True)
src=stage/"RES_RCO";shutil.copytree(root/"PSVshellPlus_Shell/RES_RCO",src,dirs_exist_ok=True)
tmp=src/"RES_RCO_TMP";tmp.mkdir(exist_ok=True)
rco=ext/"host_tools/rco";acdc=rco/"bin/acdc.exe"
for x in sorted((src/"locale").glob("*.xml")):
 run("rco_"+x.stem,[acdc,"-c","-i",x,"-s",rco/"def/rcs.cxmldef","-o",tmp/(x.name+".rcs")],src)
run("rco",[acdc,"-c","-i",src/"psvshell_plugin.xml","-s",rco/"def/rco.cxmldef","-o",stage/"psvshell_plugin.rco"],src)
print("All build stages passed; no console installation performed.")

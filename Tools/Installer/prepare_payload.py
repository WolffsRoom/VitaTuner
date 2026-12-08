"""Generate the installer payload from the current locally built modules."""
from pathlib import Path
import argparse, shutil, zlib
root=Path(__file__).resolve().parents[2]
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument("--build-dir",type=Path,default=root/"_build")
a=ap.parse_args()
dest=root/"Tools/Installer"
files=[(a.build_dir/"snc"/n,"ur0:tai/"+n) for n in ("VitaTuner_Kernel.skprx","VitaTuner_Shell.suprx","VitaTuner_Settings.suprx")]
files.append((a.build_dir/"rco/psvshell_plugin.rco","ur0:data/VitaTuner/psvshell_plugin.rco"))
for f in sorted((root/"Localization").glob("*.tsv")):
 files.append((f,"ur0:data/VitaTuner/locales/"+f.name))
if len(files)!=24:raise SystemExit("Expected 24 payload files")
for src,_ in files:
 if not src.is_file():raise SystemExit("Missing build input: "+str(src))
(dest/"payload").mkdir(exist_ok=True)
manifest=[]
for i,(src,dst) in enumerate(files):
 name=f"payload/{i:02d}.bin"
 shutil.copy2(src,dest/name)
 data=(dest/name).read_bytes()
 manifest.append(f'{{"app0:{name}","{dst}",{len(data)}u,0x{zlib.crc32(data):08x}u}},')
(dest/"payload.h").write_text("static const Payload payload[]={"+chr(10)+chr(10).join(manifest)+chr(10)+"};"+chr(10),encoding="utf-8")
print("Generated",len(files),"payload files")

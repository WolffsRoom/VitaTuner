#include <kernel.h>
#include <libdbg.h>
#include <paf.h>

#include "global.h"
#include "utils.h"
#include "psvs.h"
#include "tracker.h"
#include "profile.h"
#include "../Shared/profile_io.h"

using namespace paf;

void psvs::Profile::Init()
{
	Dir::Create("ur0:data/VitaTuner");
	Dir::Create(PSVS_PROFILES_DIR);
}

psvs::Profile::Profile()
{
	PSVSClockFrequency clock={0};
	ScePID pid = psvs::tracker::GetCurrentPID();

	psvsGetClockFrequency(&clock);

	sce_paf_memcpy(this->ver, PSVS_VERSION_VER, sizeof(this->ver));

	this->clock[PSVS_OC_DEVICE_CPU] = clock.cpu==494?500:clock.cpu;
	this->clock[PSVS_OC_DEVICE_GPU_ES4] = clock.gpu;
	this->clock[PSVS_OC_DEVICE_BUS] = clock.bus;
	this->clock[PSVS_OC_DEVICE_GPU_XBAR] = clock.xbar;
	this->lock = PSVS_LOCK_DEVICE_NONE;

	if (psvsClockFrequencyIsLockedProc(pid, PSVS_LOCK_DEVICE_CPU))
		this->lock |= PSVS_LOCK_DEVICE_CPU;
	if (psvsClockFrequencyIsLockedProc(pid, PSVS_LOCK_DEVICE_GPU_ES4))
		this->lock |= PSVS_LOCK_DEVICE_GPU_ES4;
	if (psvsClockFrequencyIsLockedProc(pid, PSVS_LOCK_DEVICE_BUS))
		this->lock |= PSVS_LOCK_DEVICE_BUS;
	if (psvsClockFrequencyIsLockedProc(pid, PSVS_LOCK_DEVICE_GPU_XBAR))
		this->lock |= PSVS_LOCK_DEVICE_GPU_XBAR;
}

psvs::Profile::Profile(const char *path)
{
	sce_paf_memset(this,0,sizeof(psvs::Profile));
	LocalFile file;
	LocalFile::OpenArg oarg;

	oarg.filename = path;
	file.Open(&oarg);
	file.Read(this, sizeof(psvs::Profile));
	file.Close();
}

psvs::Profile::~Profile()
{

}

psvs::Profile *psvs::Profile::Load()
{
	string path = PSVS_PROFILES_DIR;
	string path2;
	common::Utf16ToUtf8(*psvs::tracker::GetCurrentAppName(), &path2);

	path += path2;

	Profile *prof = LoadPath(path.c_str());
	if (prof) return prof;
	// Keep global OC opt-in, and do not apply it to LiveArea.
	if (vt_title_id_valid(path2.c_str()) && sce_paf_strncmp(path2.c_str(),"NPXS",4)!=0) return LoadGlobal();
	return NULL;
}

void psvs::Profile::Delete()
{
	string path = PSVS_PROFILES_DIR;
	string path2;

	common::Utf16ToUtf8(*psvs::tracker::GetCurrentAppName(), &path2);

	path += path2;

	LocalFile::RemoveFile(path.c_str());
}

void psvs::Profile::Save()
{
	string id;common::Utf16ToUtf8(*psvs::tracker::GetCurrentAppName(),&id);
	if(!vt_title_id_valid(id.c_str())&&sce_paf_strcmp(id.c_str(),"main")!=0)return;
	VtProfileRecord record; sce_paf_memcpy(record.ver,ver,8);record.lock=lock&15u;
	for(int i=0;i<4;++i)record.clock[i]=clock[i];
	if(record.clock[0]==494)record.clock[0]=500;
	if(!vt_profile_valid(&record))return;
	char path[96],tmp[112],prev[112];
	sce_paf_snprintf(path,sizeof(path),VT_PROFILE_DIR "%s",id.c_str());
	sce_paf_snprintf(tmp,sizeof(tmp),"%s.shell.tmp",path);sce_paf_snprintf(prev,sizeof(prev),"%s.previous",path);
	vt_io_replace(path,tmp,prev,&record,sizeof(record));
}
psvs::Profile *psvs::Profile::LoadPath(const char *path)
{
	if (!LocalFile::Exists(path) || LocalFile::GetFileSize(path) != sizeof(psvs::Profile)) return NULL;
	Profile *prof = new Profile(path);
	if(prof->clock[0]==494)prof->clock[0]=500;
	bool valid = !sce_paf_strncmp(prof->ver, PSVS_VERSION_VER, sizeof(prof->ver))
		&& !(prof->lock & ~PSVS_LOCK_DEVICE_ALL);
	const int cpu[] = {41,83,111,166,222,333,444,500};
	const int gpu[] = {41,55,83,111,166,222};
	const int bus[] = {55,83,111,166,222};
	const int xbar[] = {83,111,166};
	const int *lists[] = {cpu,gpu,bus,xbar};
	const int counts[] = {8,6,5,3};
	for (int i=0; i<PSVS_OC_DEVICE_MAX; ++i) {
		bool found = false;
		for (int j=0; j<counts[i]; ++j) if (prof->clock[i] == lists[i][j]) found = true;
		if (i != PSVS_OC_DEVICE_BUS && !found) valid = false;
	}
	if (valid) return prof;
	delete prof;
	return NULL;
}

psvs::Profile *psvs::Profile::LoadGlobal()
{
	VtGlobalRecord g=vt_global_read();
	if(!g.enabled)return NULL;
	Profile *p=new Profile();
	sce_paf_memcpy(p->ver,g.profile.ver,8);p->lock=g.profile.lock;
	for(int i=0;i<4;++i)p->clock[i]=g.profile.clock[i];
	return p;
}
void psvs::Profile::SaveGlobal()
{
	VtGlobalRecord g=vt_global_default();g.enabled=1;
	sce_paf_memcpy(g.profile.ver,ver,8);g.profile.lock=lock&11u;
	for(int i=0;i<4;++i)g.profile.clock[i]=clock[i];
	vt_global_write(&g,VT_GLOBAL_PATH ".shell.tmp");
}
void psvs::Profile::DeleteGlobal()
{
	VtGlobalRecord g=vt_global_read();g.enabled=0;
	vt_global_write(&g,VT_GLOBAL_PATH ".shell.tmp");
}

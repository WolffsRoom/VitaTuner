#include <assert.h>
#include "config_edit.h"
int main(void){
 const char*s="# existing\r\n*KERNEL\r\nur0:tai/LOLIcon.skprx\r\nur0:tai/nonpdrm.skprx\r\n*main\r\nux0:tai/PSVshellPlus_Shell.suprx\r\nur0:tai/quickmenuplus.suprx\r\n# ur0:tai/lolita500.skprx\r\n*NPXS10015\r\nur0:tai/VitaTuner_Settings.suprx\r\n*ALL\r\nur0:tai/other.suprx\r\n";
 char o[8192],o2[8192];unsigned c=0;int n=config_edit(s,strlen(s),o,sizeof(o),&c,NULL);
 assert(n>0&&c==2);assert(strstr(o,"# VitaTuner disabled: ur0:tai/LOLIcon.skprx"));assert(strstr(o,"ur0:tai/nonpdrm.skprx"));assert(strstr(o,"ur0:tai/quickmenuplus.suprx"));assert(strstr(o,"# ur0:tai/lolita500.skprx"));assert(strstr(o,"ur0:tai/VitaTuner_Kernel.skprx"));assert(strstr(o,"ur0:tai/VitaTuner_Shell.suprx"));
 int n2=config_edit(o,n,o2,sizeof(o2),&c,NULL);assert(n2==n&&c==0&&!memcmp(o,o2,n));puts("CONFIG TEST PASS");return 0;}

#pragma once
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
static const char *const own[]={"VitaTuner_Kernel.skprx","VitaTuner_Shell.suprx","VitaTuner_Settings.suprx"};
static const char *const conflicts[]={"psvshell.skprx","psvshell.suprx","psvshellplus_kernel.skprx","psvshellplus_shell.suprx","psvshellplus_settings.suprx","psvshellplusnew_kernel.skprx","psvshellplusnew_shell.suprx","psvshellplusnew_settings.suprx","lolicon.skprx","lolita500.skprx","lolita444.skprx"};
static const char *const sections[]={"*KERNEL","*main","*NPXS10015"};
static int equal_ci(const char*a,const char*b){while(*a&&*b){if(tolower((unsigned char)*a++)!=tolower((unsigned char)*b++))return 0;}return *a==*b;}
static int append(char*out,size_t cap,size_t*at,const char*s,size_t n){if(*at+n>=cap)return -1;memcpy(out+*at,s,n);*at+=n;out[*at]=0;return 0;}
static int config_edit(const char*in,size_t len,char*out,size_t cap,unsigned*count,FILE*report){
 unsigned placed[3]={0};size_t at=0;int active=-1;*count=0;out[0]=0;
 if(!len||memchr(in,0,len))return -1;
 const char*nl=strstr(in,"\r\n")?"\r\n":"\n";
 for(size_t pos=0;pos<len;){
  size_t end=pos;while(end<len&&in[end]!='\n')++end;if(end<len)++end;
  size_t a=pos,b=end;while(a<b&&isspace((unsigned char)in[a]))++a;while(b>a&&isspace((unsigned char)in[b-1]))--b;
  char token[512];size_t n=b-a;
  if(n>=sizeof(token)&&a<b&&in[a]!='#')return -1;
  if(n>=sizeof(token))n=0;
  memcpy(token,in+a,n);token[n]=0;
  int kind=0,idx=-1;
  if(token[0]=='*'){active=-1;for(int i=0;i<3;++i)if(strcmp(token,sections[i])==0)active=i;}
  else if(token[0]&&token[0]!='#'){
   char *hash=strchr(token,'#');if(hash){*hash=0;size_t k=strlen(token);while(k&&isspace((unsigned char)token[k-1]))token[--k]=0;}
   const char *base=token;for(const char*q=token;*q;++q)if(*q=='/'||*q=='\\'||*q==':')base=q+1;
   for(int i=0;i<3;++i)if(equal_ci(base,own[i])){kind=1;idx=i;break;}
   if(!kind)for(unsigned i=0;i<sizeof(conflicts)/sizeof(conflicts[0]);++i)if(equal_ci(base,conflicts[i])){kind=2;break;}
   if(kind==1&&active==idx&&!placed[idx]){char wanted[128];snprintf(wanted,sizeof(wanted),"ur0:tai/%s",own[idx]);if(equal_ci(token,wanted)){placed[idx]=1;kind=0;}}
  }
  if(kind){if(append(out,cap,&at,"# VitaTuner disabled: ",sizeof("# VitaTuner disabled: ")-1)<0)return -1;if(kind==2){++*count;if(report)fprintf(report,"%s\n",token);}}
  if(append(out,cap,&at,in+pos,end-pos)<0)return -1;
  pos=end;
 }
 for(int i=0;i<3;++i)if(!placed[i]){
  char line[200];int n=snprintf(line,sizeof(line),"%s%s%s%s%s%s",nl,sections[i],nl,"ur0:tai/",own[i],nl);if(n<0||append(out,cap,&at,line,n)<0)return -1;
 }
 return (int)at;
}

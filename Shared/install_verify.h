#pragma once
#include <stdint.h>
#define VT_INSTALL_MAGIC 0x31545649u
#define VT_INSTALL_BUILD 0x00004602u
#define VT_INSTALL_DIR "ur0:data/VitaTuner/"
#define VT_INSTALL_REQ VT_INSTALL_DIR "installer.verify.request"
#define VT_INSTALL_CLAIM VT_INSTALL_DIR "installer.verify.claim"
#define VT_INSTALL_RESULT VT_INSTALL_DIR "installer.verify.result"
#define VT_INSTALL_RECEIPT VT_INSTALL_DIR "installer.verify.receipt"
#define VT_INSTALL_TITLE "VTIN00001"
enum {VT_VERIFY_SHELL=1,VT_VERIFY_CLOCK=2,VT_VERIFY_CPU=4,VT_VERIFY_REG=8,VT_VERIFY_PROFILE=16};
typedef struct {uint32_t magic,build,token,automatic;} VtInstallRequest;
typedef struct {uint32_t magic,build,token,checks;int32_t cpu,gpu,bus,xbar,clock_rc,cpu_rc,reg_rc,launch_rc;} VtInstallResult;
static inline int vt_install_valid(const VtInstallRequest *r){return r->magic==VT_INSTALL_MAGIC&&r->build==VT_INSTALL_BUILD&&r->token&&r->automatic<=1;}
static inline int vt_install_result_matches(const VtInstallRequest *r,const VtInstallResult *v){return vt_install_valid(r)&&v->magic==r->magic&&v->build==r->build&&v->token==r->token;}

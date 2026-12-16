/* Targeted Phase 2 regression test for the Phoenix AMD64 compatibility patch. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0502
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>
#include <string.h>
typedef DWORD (WINAPI *count_fn)(WORD);
typedef WORD (WINAPI *groups_fn)(void);
typedef struct { WORD Group; BYTE Number; BYTE Reserved; } PHX_PROCESSOR_NUMBER;
typedef VOID (WINAPI *current_fn)(PHX_PROCESSOR_NUMBER *);
typedef BOOL (WINAPI *wow2_fn)(HANDLE,USHORT *,USHORT *);
typedef HRESULT (WINAPI *setdesc_fn)(HANDLE,LPCWSTR);
typedef HRESULT (WINAPI *getdesc_fn)(HANDLE,LPWSTR *);
static FILE *report;
static unsigned pass,fail,skip;
static void logline(const char *fmt, ...) {
    char line[512]; va_list ap;
    va_start(ap,fmt);vsnprintf(line,sizeof(line),fmt,ap);va_end(ap);
    fputs(line,stdout);fflush(stdout);
    if(report){fputs(line,report);fflush(report);}
}
static void check(const char *name,BOOL ok) {
    logline("%-49s %s\n",name,ok?"PASS":"FAIL");
    if(ok)++pass;else ++fail;
}
static void missing(const char *name) {
    logline("%-49s SKIP (not exported)\n",name); ++skip;
}
int main(int argc,char **argv) {
    SYSTEM_INFO si;
    HMODULE k=GetModuleHandleA("kernel32.dll");
    count_fn count=(count_fn)(void*)GetProcAddress(k,"GetActiveProcessorCount");
    groups_fn groups=(groups_fn)(void*)GetProcAddress(k,"GetActiveProcessorGroupCount");
    current_fn processor=(current_fn)(void*)GetProcAddress(k,"GetCurrentProcessorNumberEx");
    wow2_fn wow2=(wow2_fn)(void*)GetProcAddress(k,"IsWow64Process2");
    setdesc_fn setdesc=(setdesc_fn)(void*)GetProcAddress(k,"SetThreadDescription");
    getdesc_fn getdesc=(getdesc_fn)(void*)GetProcAddress(k,"GetThreadDescription");
    report=fopen(argc>1?argv[1]:"A:\\PHXREG.TXT","w"); if(!report)return 2;
    GetNativeSystemInfo(&si);
    logline("PHOENIX REGRESSION 1 (native process %u-bit, CPUs %lu)\n",8u*(unsigned)sizeof(void*),(unsigned long)si.dwNumberOfProcessors);
    if(count) {
        DWORD c0=count(0),ca=count(0xffff),bad; DWORD err;
        check("CPU group 0 matches system info",c0==si.dwNumberOfProcessors && c0>0);
        check("CPU count all matches group 0",ca==c0);
        SetLastError(0);bad=count(1);err=GetLastError();
        check("CPU invalid group fails with INVALID_PARAMETER",bad==0 && err==ERROR_INVALID_PARAMETER);
    } else missing("GetActiveProcessorCount");
    if(groups){check("Active group count is one",groups()==1);}else missing("GetActiveProcessorGroupCount");
    if(processor){
        PHX_PROCESSOR_NUMBER n; unsigned j; BOOL ok=TRUE;
        for(j=0;j<100;j++){memset(&n,0xff,sizeof(n));processor(&n);if(n.Group!=0 || n.Reserved!=0 || n.Number>=si.dwNumberOfProcessors)ok=FALSE;}
        check("Current processor structure valid (100 samples)",ok);
    }else missing("GetCurrentProcessorNumberEx");
    if(wow2){
        USHORT p=0xffff,n=0xffff; BOOL old=TRUE,ok;
        ok=IsWow64Process(GetCurrentProcess(),&old);
        check("Baseline IsWow64Process native",ok&&!old);
        ok=wow2(GetCurrentProcess(),&p,&n);
        check("Architecture query reports native AMD64",ok&&p==0&&n==0x8664);
        p=0xffff;ok=wow2(GetCurrentProcess(),&p,NULL);
        check("Optional native-machine output may be NULL",ok&&p==0);
        p=0xaaaa;n=0xbbbb;SetLastError(0);
        ok=wow2(NULL,&p,&n);
        check("Invalid process handle fails without outputs",!ok&&GetLastError()!=0&&p==0xaaaa&&n==0xbbbb);
        SetLastError(0);ok=wow2(GetCurrentProcess(),NULL,&n);
        check("Required process-machine pointer rejected",!ok&&GetLastError()==ERROR_INVALID_PARAMETER);
    }else missing("IsWow64Process2");
    if(setdesc&&getdesc){
        static const WCHAR name[]=L"Phoenix \x03a9";
        LPWSTR text=NULL; HRESULT hr;
        hr=setdesc(GetCurrentThread(),name);check("SetThreadDescription succeeds",SUCCEEDED(hr));
        hr=getdesc(GetCurrentThread(),&text);
        check("GetThreadDescription Unicode round trip",SUCCEEDED(hr)&&text&&wcscmp(text,name)==0);
        if(text)LocalFree(text);
        text=NULL;
        hr=setdesc(GetCurrentThread(),L"");check("Clear thread description",SUCCEEDED(hr));
        hr=getdesc(GetCurrentThread(),&text);
        check("Cleared description is an empty string",SUCCEEDED(hr)&&text&&text[0]==0);
        if(text)LocalFree(text);
        hr=setdesc(NULL,name);check("Invalid thread handle fails",FAILED(hr));
    }else missing("GetThreadDescription / SetThreadDescription");
    logline("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:skip?3:0;
}

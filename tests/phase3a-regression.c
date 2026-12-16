/* Phoenix phase 3A regression: native AMD64, real behavior, dynamic imports. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0502
#define PSAPI_VERSION 1
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>
typedef BOOL (WINAPI *enum_fn)(HANDLE,HMODULE*,DWORD,LPDWORD);
typedef DWORD (WINAPI *mapped_fn)(HANDLE,LPVOID,LPWSTR,DWORD);
typedef DWORD (WINAPI *namea_fn)(HANDLE,HMODULE,LPSTR,DWORD);
typedef DWORD (WINAPI *namew_fn)(HANDLE,HMODULE,LPWSTR,DWORD);
typedef BOOL (WINAPI *modinfo_fn)(HANDLE,HMODULE,LPMODULEINFO,DWORD);
typedef BOOL (WINAPI *perf_fn)(PPERFORMANCE_INFORMATION,DWORD);
typedef BOOL (WINAPI *mem_fn)(HANDLE,PPROCESS_MEMORY_COUNTERS,DWORD);
typedef INT (WINAPI *locale_fn)(LPCWSTR,LPWSTR,INT);
typedef VOID (WINAPI *stack_fn)(PULONG_PTR,PULONG_PTR);
typedef BOOLEAN (WINAPI *try_fn)(PVOID);
typedef VOID (WINAPI *release_fn)(PVOID);
typedef struct { ULONG_PTR Mask; WORD Group; WORD Reserved[3]; } PHX_GROUP_AFFINITY;
typedef BOOL (WINAPI *group_fn)(HANDLE,PHX_GROUP_AFFINITY*);
static FILE *report;
static unsigned pass,fail,skip;
static void logline(const char *fmt,...) {
    char line[512]; va_list ap;
    va_start(ap,fmt);vsnprintf(line,sizeof(line),fmt,ap);va_end(ap);
    fputs(line,stdout);fflush(stdout);
    if(report){fputs(line,report);fflush(report);}
}
static void check(const char *name,BOOL ok){
    logline("%-49s %s\n",name,ok?"PASS":"FAIL");
    if(ok)++pass;else ++fail;
}
static void missing(const char *name){logline("%-49s SKIP (not exported)\n",name);++skip;}
struct lock_test {try_fn acquire; release_fn release; PVOID lock;};
static DWORD WINAPI try_other(LPVOID p) {
    struct lock_test *t=p;
    if(t->acquire(t->lock)) {t->release(t->lock);return 1;}
    return 0;
}
struct stack_test {stack_fn fn; ULONG_PTR low,high,sp;};
static DWORD WINAPI other_stack(LPVOID p) {
    struct stack_test *t=p; volatile BYTE local=0;
    t->sp=(ULONG_PTR)&local; t->fn(&t->low,&t->high);
    return 0;
}
#define LOAD(type,name) (type)(void*)GetProcAddress(k,name)
int main(int argc,char **argv) {
    HMODULE k=GetModuleHandleA("kernel32.dll"),self=GetModuleHandleA(NULL);
    HANDLE proc=GetCurrentProcess();
    enum_fn en=LOAD(enum_fn,"K32EnumProcessModules");
    mapped_fn mapped=LOAD(mapped_fn,"K32GetMappedFileNameW");
    namea_fn na=LOAD(namea_fn,"K32GetModuleFileNameExA");
    namew_fn nw=LOAD(namew_fn,"K32GetModuleFileNameExW");
    modinfo_fn mi=LOAD(modinfo_fn,"K32GetModuleInformation");
    perf_fn perf=LOAD(perf_fn,"K32GetPerformanceInfo");
    mem_fn mem=LOAD(mem_fn,"K32GetProcessMemoryInfo");
    locale_fn locale=LOAD(locale_fn,"ResolveLocaleName");
    stack_fn stack=LOAD(stack_fn,"GetCurrentThreadStackLimits");
    try_fn tr=LOAD(try_fn,"TryAcquireSRWLockExclusive");
    release_fn rel=LOAD(release_fn,"ReleaseSRWLockExclusive");
    group_fn gr=LOAD(group_fn,"GetThreadGroupAffinity");
    report=fopen(argc>1?argv[1]:"A:\\PHX3.TXT","w");if(!report)return 2;
    logline("PHOENIX PHASE3A REGRESSION (process %u-bit)\n",(unsigned)(8*sizeof(void*)));
    if(en){
        HMODULE mods[256];DWORD n=0;BOOL ok=en(proc,mods,sizeof(mods),&n);unsigned i;BOOL found=FALSE;
        if(ok)for(i=0;i<n/sizeof(HMODULE)&&i<256;i++)if(mods[i]==self)found=TRUE;
        check("K32EnumProcessModules includes executable",ok&&n>=sizeof(HMODULE)&&found);
        check("K32EnumProcessModules rejects invalid handle",!en(NULL,mods,sizeof(mods),&n));
    }else missing("K32EnumProcessModules");
    if(mapped){
        WCHAR buf[1024]={0};
        DWORD n=mapped(proc,(void*)self,buf,1024);
        check("K32GetMappedFileNameW finds executable",n>0&&n<1024&&buf[0]!=0);
        check("K32GetMappedFileNameW rejects invalid pointer",mapped(proc,NULL,buf,1024)==0);
    }else missing("K32GetMappedFileNameW");
    if(na){
        CHAR a[MAX_PATH]={0},b[MAX_PATH]={0};DWORD n=na(proc,self,a,MAX_PATH),m=GetModuleFileNameA(self,b,MAX_PATH);
        check("K32GetModuleFileNameExA matches module name",n>0&&m>0&&lstrcmpiA(a,b)==0);
    }else missing("K32GetModuleFileNameExA");
    if(nw){
        WCHAR a[MAX_PATH]={0},b[MAX_PATH]={0};DWORD n=nw(proc,self,a,MAX_PATH),m=GetModuleFileNameW(self,b,MAX_PATH);
        check("K32GetModuleFileNameExW matches module name",n>0&&m>0&&lstrcmpiW(a,b)==0);
    }else missing("K32GetModuleFileNameExW");
    if(mi){
        MODULEINFO info={0};BOOL ok=mi(proc,self,&info,sizeof(info));
        check("K32GetModuleInformation genuine image bounds",ok&&info.lpBaseOfDll==(void*)self&&info.SizeOfImage>0&&info.EntryPoint!=NULL);
        check("K32GetModuleInformation small buffer rejected",!mi(proc,self,&info,1));
    }else missing("K32GetModuleInformation");
    if(perf){
        PERFORMANCE_INFORMATION info={0};BOOL ok=perf(&info,sizeof(info));
        check("K32GetPerformanceInfo page size and totals",ok&&info.PageSize>0&&info.PhysicalTotal>0&&info.ProcessCount>0);
        check("K32GetPerformanceInfo small buffer rejected",!perf(&info,1));
    }else missing("K32GetPerformanceInfo");
    if(mem){
        PROCESS_MEMORY_COUNTERS info={0};BOOL ok=mem(proc,&info,sizeof(info));
        check("K32GetProcessMemoryInfo working set present",ok&&info.cb==sizeof(info)&&info.WorkingSetSize>0);
        check("K32GetProcessMemoryInfo small buffer rejected",!mem(proc,&info,1));
    }else missing("K32GetProcessMemoryInfo");
    if(locale){
        WCHAR out[85]={0};
        INT required=locale(L"en-US",NULL,0);
        INT got=locale(L"en-US",out,85);
        check("ResolveLocaleName en-US round trip",required>0&&got==required&&lstrcmpiW(out,L"en-US")==0);
        SetLastError(0);got=locale(L"en-US",out,1);
        check("ResolveLocaleName handles too-small buffer",got==0&&GetLastError()==ERROR_INSUFFICIENT_BUFFER);
        SetLastError(0);got=locale(L"en!US",out,85);
        check("ResolveLocaleName rejects invalid locale",got==0&&GetLastError()==ERROR_INVALID_PARAMETER);
    }else missing("ResolveLocaleName");
    if(stack){
        ULONG_PTR low=0,high=0;volatile BYTE local=0;MEMORY_BASIC_INFORMATION info;
        struct stack_test t={stack,0,0,0};HANDLE h;
        stack(&low,&high);
        check("Stack limits contain current stack variable",low<= (ULONG_PTR)&local && (ULONG_PTR)&local<high && low<high);
        check("Stack low bound matches reserved allocation",VirtualQuery((const void*)&local,&info,sizeof(info))==sizeof(info)&&(ULONG_PTR)info.AllocationBase==low);
        h=CreateThread(NULL,0,other_stack,&t,0,NULL);
        if(h){
            DWORD w=WaitForSingleObject(h,3000);
            check("Worker thread has independent stack limits",w==WAIT_OBJECT_0&&t.low<=t.sp&&t.sp<t.high&&t.low!=low);
            CloseHandle(h);
        }else check("Worker thread created",FALSE);
    }else missing("GetCurrentThreadStackLimits");
    if(tr&&rel){
        PVOID lock=NULL;BOOL held=tr(&lock);struct lock_test t={tr,rel,&lock};HANDLE h;
        check("SRW try acquires unlocked lock",held);
        if(held){
            h=CreateThread(NULL,0,try_other,&t,0,NULL);
            if(h){DWORD w=WaitForSingleObject(h,3000),code=2;GetExitCodeThread(h,&code);check("SRW try fails on lock held by other thread",w==WAIT_OBJECT_0&&code==0);CloseHandle(h);}
            else check("SRW competing thread created",FALSE);
            rel(&lock);
            held=tr(&lock);check("SRW try reacquires released lock",held);if(held)rel(&lock);
        }
    }else missing("TryAcquireSRWLockExclusive / Release");
    if(gr){
        PHX_GROUP_AFFINITY affinity;DWORD_PTR pm=0,sm=0;
        memset(&affinity,0xff,sizeof(affinity));
        BOOL ok=gr(GetCurrentThread(),&affinity),m=GetProcessAffinityMask(proc,&pm,&sm);
        check("GetThreadGroupAffinity real group-zero mask",ok&&m&&affinity.Mask!=0&&(affinity.Mask&~sm)==0&&affinity.Group==0&&!affinity.Reserved[0]&&!affinity.Reserved[1]&&!affinity.Reserved[2]);
        SetLastError(0);ok=gr(GetCurrentThread(),NULL);
        check("GetThreadGroupAffinity null output rejected",!ok&&GetLastError()==ERROR_INVALID_PARAMETER);
        check("GetThreadGroupAffinity invalid handle fails",!gr(NULL,&affinity));
    }else missing("GetThreadGroupAffinity");
    logline("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:skip?3:0;
}

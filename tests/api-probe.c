/* Phoenix ReactOS offline AMD64 Win32 compatibility probe.
 * Only non-destructive calls, dynamic resolution of newer APIs.
 * Presence != correctness: do not invoke unfamiliar or known stub exports. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0502
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static FILE *report;
static unsigned present, missing, unavailable, passed, failed;
static void emit(const char *fmt, ...) {
    char line[512]; va_list ap;
    va_start(ap, fmt); vsnprintf(line, sizeof(line), fmt, ap); va_end(ap);
    fputs(line, stdout); fflush(stdout);
    if (report) { fputs(line, report); fflush(report); }
}
struct module { const char *name; const char *const *names; };
static const char *const kernel[] = {
    "GetTickCount64","InitializeCriticalSectionEx","GetSystemTimePreciseAsFileTime",
    "GetQueuedCompletionStatusEx","GetLogicalProcessorInformationEx",
    "GetActiveProcessorCount","GetActiveProcessorGroupCount","GetCurrentProcessorNumberEx",
    "GetFinalPathNameByHandleW","GetProductInfo","GetThreadId","GetProcessIdOfThread",
    "SetThreadStackGuarantee","GetOverlappedResultEx","CreateFile2","CopyFile2",
    "WaitOnAddress","WakeByAddressSingle","WakeByAddressAll",
    "SetDefaultDllDirectories","AddDllDirectory","RemoveDllDirectory",
    "GetProcessMitigationPolicy","SetProcessMitigationPolicy","IsWow64Process2",
    "GetThreadDescription","SetThreadDescription","GetSystemCpuSetInformation",
    "GetPackageFamilyName","QueryUnbiasedInterruptTime","GetSystemTimeAdjustmentPrecise",
    "GetFileInformationByHandleEx","SetFileInformationByHandle","InitializeConditionVariable",
    "SleepConditionVariableCS","WakeConditionVariable","GetCurrentProcessorNumber",NULL
};
static const char *const ntdll[] = {
    "RtlWaitOnAddress","RtlWakeAddressSingle","RtlWakeAddressAll","RtlGetCurrentProcessorNumberEx",
    "RtlGetVersion","RtlQueryPerformanceCounter","NtQuerySystemTime",NULL
};
static const char *const bcrypt[] = {"BCryptGenRandom","BCryptOpenAlgorithmProvider","BCryptCloseAlgorithmProvider",NULL};
static const char *const user[] = {"GetDpiForWindow","GetDpiForSystem","SetProcessDPIAware","SetProcessDpiAwarenessContext","GetThreadDpiAwarenessContext",NULL};
static const char *const winhttp[] = {"WinHttpOpen","WinHttpWebSocketCompleteUpgrade","WinHttpWebSocketSend",NULL};
static const char *const pathcch[] = {"PathCchCanonicalize","PathCchCombine",NULL};
static const struct module mods[] = {
    {"kernel32.dll",kernel},{"ntdll.dll",ntdll},{"bcrypt.dll",bcrypt},
    {"user32.dll",user},{"winhttp.dll",winhttp},{"pathcch.dll",pathcch}
};
static void result(const char *name, BOOL ok) {
    emit("BEHAVIOR %-36s %s\n",name,ok?"PASS":"FAIL");
    if (ok) ++passed; else ++failed;
}
static void skip(const char *name) { emit("BEHAVIOR %-36s SKIP (not exported)\n",name); }
static void behavior(HMODULE k, HMODULE b) {
    typedef ULONGLONG (WINAPI *tick_fn)(void);
    typedef BOOL (WINAPI *cs_fn)(LPCRITICAL_SECTION,DWORD,DWORD);
    typedef VOID (WINAPI *time_fn)(LPFILETIME);
    typedef LONG (WINAPI *rng_fn)(void *,unsigned char *,ULONG,ULONG);
    typedef DWORD (WINAPI *cpu_fn)(WORD);
    typedef WORD (WINAPI *groups_fn)(void);
    tick_fn tick=(tick_fn)(void*)GetProcAddress(k,"GetTickCount64");
    cs_fn cs=(cs_fn)(void*)GetProcAddress(k,"InitializeCriticalSectionEx");
    time_fn precise=(time_fn)(void*)GetProcAddress(k,"GetSystemTimePreciseAsFileTime");
    cpu_fn cpu=(cpu_fn)(void*)GetProcAddress(k,"GetActiveProcessorCount");
    groups_fn groups=(groups_fn)(void*)GetProcAddress(k,"GetActiveProcessorGroupCount");
    rng_fn rng=b?(rng_fn)(void*)GetProcAddress(b,"BCryptGenRandom"):NULL;
    if(tick) { ULONGLONG a=tick(),z; Sleep(40); z=tick(); result("GetTickCount64 monotonic",z>a && z-a<5000); } else skip("GetTickCount64 monotonic");
    if(cs) { CRITICAL_SECTION lock; BOOL ok=cs(&lock,0,0); if(ok){EnterCriticalSection(&lock);LeaveCriticalSection(&lock);DeleteCriticalSection(&lock);} result("InitializeCriticalSectionEx",ok); } else skip("InitializeCriticalSectionEx");
    if(precise) {
        FILETIME t={0,0},ref; ULARGE_INTEGER a,z; ULONGLONG diff;
        precise(&t); GetSystemTimeAsFileTime(&ref);
        a.LowPart=t.dwLowDateTime; a.HighPart=t.dwHighDateTime;
        z.LowPart=ref.dwLowDateTime; z.HighPart=ref.dwHighDateTime;
        diff=a.QuadPart>z.QuadPart?a.QuadPart-z.QuadPart:z.QuadPart-a.QuadPart;
        result("Precise clock basic timestamp",a.QuadPart!=0 && diff<10000000ULL);
    } else skip("Precise clock basic timestamp");
    if(cpu) {SYSTEM_INFO si; GetNativeSystemInfo(&si); result("GetActiveProcessorCount all",cpu(0xffff)==si.dwNumberOfProcessors && si.dwNumberOfProcessors>0);} else skip("GetActiveProcessorCount all");
    if(groups) {result("GetActiveProcessorGroupCount",groups()>0);} else skip("GetActiveProcessorGroupCount");
    if(rng) {
        unsigned char a[32]={0},z[32]={0}; LONG s1=rng(NULL,a,sizeof(a),2),s2=rng(NULL,z,sizeof(z),2);
        result("BCryptGenRandom basic",s1==0 && s2==0 && memcmp(a,z,sizeof(a))!=0);
    } else skip("BCryptGenRandom basic");
}
int main(int argc,char **argv) {
    unsigned i,j; OSVERSIONINFOA ver; SYSTEM_INFO si;
    const char *path=argc>1?argv[1]:"C:\\PHXAPI.TXT";
    report=fopen(path,"w");
    if(!report) {fprintf(stderr,"Cannot create report: %s\n",path); return 2;}
    ZeroMemory(&ver,sizeof(ver));ver.dwOSVersionInfoSize=sizeof(ver);
    GetVersionExA(&ver); GetNativeSystemInfo(&si);
    emit("PHOENIX API PROBE 1\nOS: %lu.%lu.%lu arch=%u processors=%lu pointer=%u-bit\n",
        (unsigned long)ver.dwMajorVersion,(unsigned long)ver.dwMinorVersion,
        (unsigned long)ver.dwBuildNumber,(unsigned)si.wProcessorArchitecture,
        (unsigned long)si.dwNumberOfProcessors,(unsigned)(8*sizeof(void*)));
    for(i=0;i<sizeof(mods)/sizeof(mods[0]);i++) {
        HMODULE h=LoadLibraryA(mods[i].name);
        emit("\nMODULE %s %s\n",mods[i].name,h?"LOADED":"UNAVAILABLE");
        for(j=0;mods[i].names[j];j++) {
            const char *name=mods[i].names[j];
            if(!h) {emit("UNAVAILABLE %s\n",name);++unavailable;}
            else if(GetProcAddress(h,name)) {emit("PRESENT     %s\n",name);++present;}
            else {emit("MISSING     %s\n",name);++missing;}
        }
        if(h) FreeLibrary(h);
    }
    emit("\nBEHAVIOR TESTS (basic smoke tests only)\n");
    {HMODULE k=GetModuleHandleA("kernel32.dll"); HMODULE b=LoadLibraryA("bcrypt.dll");
     behavior(k,b);if(b)FreeLibrary(b);}
    emit("\nSUMMARY present=%u missing=%u unavailable=%u behavior_pass=%u behavior_fail=%u\n",
         present,missing,unavailable,passed,failed);
    emit("COMPLETE\n"); fclose(report);
    return failed?1:0;
}

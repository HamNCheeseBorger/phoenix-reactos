#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include <wchar.h>

typedef struct {
    ULONG Version, Flags;
    union {
        struct { HMODULE Module; ULONG Id, Count; LPWSTR *Strings; } Detailed;
        LPWSTR Simple;
    } Reason;
} REASON;
typedef struct { ULONG Count[2]; WCHAR Reason[256]; } SNAPSHOT;
typedef HANDLE (WINAPI *CREATE)(REASON *);
typedef BOOL (WINAPI *CHANGE)(HANDLE,DWORD);
typedef LONG (NTAPI *INFO)(ULONG,PVOID,ULONG,PVOID,ULONG);
static CREATE create;
static CHANGE set,clear;
static INFO info;
static FILE *out;
static int pass,fail;
#define CHECK(label,expr) do { int check_ok=!!(expr); fprintf(out,"%s %s\n",check_ok?"PASS":"FAIL",label); if(check_ok) ++pass; else ++fail; fflush(out); } while(0)
#define QUERY_OBJECT 0x50485803
#define QUERY_SESSION 0x50485804
#define SYSTEM_STATE 16
#define DISPLAY 2
#define SYSTEM 1
#define VALID(h) ((h)!=NULL&&(h)!=INVALID_HANDLE_VALUE)
static BOOL state(ULONG level,ULONG expected)
{
    ULONG flags=0xdeadbeef;
    LONG s=info(level,NULL,0,&flags,sizeof(flags));
    return s==0&&flags==expected;
}
static BOOL snapshot(HANDLE h,SNAPSHOT *s)
{
    return info(QUERY_OBJECT,&h,sizeof(h),s,sizeof(*s))==0;
}
static HANDLE make(WCHAR *reason)
{
    REASON r={0}; r.Flags=1; r.Reason.Simple=reason; return create(&r);
}
static DWORD WINAPI worker(LPVOID param)
{
    HANDLE h=param; unsigned i;
    for(i=0;i<100;i++)
        if(!set(h,0)||!clear(h,0)) return 1;
    return 0;
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleA("kernel32.dll"), n=GetModuleHandleA("ntdll.dll");
    HANDLE h=INVALID_HANDLE_VALUE, other=INVALID_HANDLE_VALUE, dup=NULL, limited=NULL, ev=NULL, threads[4]={0};
    REASON r={0}; SNAPSHOT s; WCHAR reason[]=L"retained reason", longreason[256];
    void *bad; ULONG flags=0; DWORD code; int i,ok;
    create=(CREATE)GetProcAddress(k,"PowerCreateRequest");
    set=(CHANGE)GetProcAddress(k,"PowerSetRequest");
    clear=(CHANGE)GetProcAddress(k,"PowerClearRequest");
    info=(INFO)GetProcAddress(n,"NtPowerInformation");
    if(argc==4&&!strcmp(argv[1],"--child"))
    {
        HANDLE ready=(HANDLE)(ULONG_PTR)_strtoui64(argv[2],NULL,10);
        HANDLE release=(HANDLE)(ULONG_PTR)_strtoui64(argv[3],NULL,10);
        h=make(L"child lifetime");
        if(!VALID(h)||!set(h,1)||!SetEvent(ready)) return 3;
        return WaitForSingleObject(release,10000)==WAIT_OBJECT_0?0:4;
    }
    out=fopen(argc>1?argv[1]:"phx3j.txt","w");
    if(!out) return 1;
    fprintf(out,"Phoenix ReactOS Phase 3J native AMD64 power-request lifecycle\n");
    CHECK("three Win32 exports and native query",create&&set&&clear&&info);
    if(!create||!set||!clear||!info) goto done;
    CHECK("initial aggregate empty",state(SYSTEM_STATE,0));
    CHECK("initial session empty",state(QUERY_SESSION,0));
    CHECK("null context rejected",create(NULL)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER);
    r.Version=1;r.Flags=1;r.Reason.Simple=reason;
    CHECK("bad version rejected",create(&r)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER);
    r.Version=0;r.Flags=4;
    CHECK("bad flags rejected",create(&r)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER);
    r.Flags=2;
    CHECK("detailed reason explicitly unsupported",create(&r)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_NOT_SUPPORTED);
    r.Flags=1;r.Reason.Simple=NULL;
    CHECK("null reason rejected",create(&r)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("empty reason rejected",make(L"")==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER);
    for(i=0;i<256;i++) longreason[i]=L'x';
    CHECK("unterminated bounded reason rejected",make(longreason)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER);
    bad=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
    CHECK("unreadable context rejected",bad&&create(bad)==INVALID_HANDLE_VALUE);
    CHECK("unreadable reason rejected",bad&&make(bad)==INVALID_HANDLE_VALUE);
    if(bad) VirtualFree(bad,0,MEM_RELEASE);
    h=make(reason);
    CHECK("real request handle created",VALID(h));
    if(!VALID(h)) goto done;
    reason[0]=L'X';
    CHECK("reason captured independently",snapshot(h,&s)&&!wcscmp(s.Reason,L"retained reason"));
    CHECK("initial request counts zero",snapshot(h,&s)&&s.Count[0]==0&&s.Count[1]==0);
    CHECK("invalid type rejected",!set(h,4)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("away mode unsupported",!set(h,2)&&GetLastError()==ERROR_NOT_SUPPORTED);
    CHECK("execution required unsupported",!set(h,3)&&GetLastError()==ERROR_NOT_SUPPORTED);
    CHECK("clear underflow rejected",!clear(h,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("display set",set(h,0));
    CHECK("global and session display state",state(SYSTEM_STATE,DISPLAY)&&state(QUERY_SESSION,DISPLAY));
    CHECK("second display set",set(h,0));
    CHECK("system set",set(h,1));
    CHECK("counts reflect sets",snapshot(h,&s)&&s.Count[0]==2&&s.Count[1]==1);
    CHECK("both aggregate flags",state(SYSTEM_STATE,DISPLAY|SYSTEM)&&state(QUERY_SESSION,DISPLAY|SYSTEM));
    CHECK("one clear leaves display set",clear(h,0)&&state(SYSTEM_STATE,DISPLAY|SYSTEM));
    other=make(L"independent");
    CHECK("independent object",VALID(other)&&set(other,0));
    CHECK("clearing first leaves other object",clear(h,0)&&state(SYSTEM_STATE,DISPLAY|SYSTEM));
    CHECK("close active second object",VALID(other)&&CloseHandle(other));
    CHECK("display retired on last close",state(SYSTEM_STATE,SYSTEM));
    CHECK("stale handle rejected",!set(other,0)&&GetLastError()==ERROR_INVALID_HANDLE); other=INVALID_HANDLE_VALUE;
    ev=CreateEventW(NULL,FALSE,FALSE,NULL);
    CHECK("wrong object type rejected",ev&&!set(ev,0)&&GetLastError()==ERROR_INVALID_HANDLE);
    if(ev) CloseHandle(ev);
    CHECK("duplicate retains object",DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&dup,0,FALSE,DUPLICATE_SAME_ACCESS));
    CHECK("query-only duplicate",DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&limited,1,FALSE,0));
    CHECK("query-only handle can read",limited&&snapshot(limited,&s)&&s.Count[1]==1);
    CHECK("query-only handle cannot modify",limited&&!set(limited,0)&&GetLastError()==ERROR_ACCESS_DENIED);
    if(limited) CloseHandle(limited);
    CHECK("original close retains duplicate state",CloseHandle(h)&&state(SYSTEM_STATE,SYSTEM));h=INVALID_HANDLE_VALUE;
    if(!dup) goto done;
    CHECK("duplicate observes shared counts",snapshot(dup,&s)&&s.Count[1]==1);
    for(i=0;i<4;i++) threads[i]=CreateThread(NULL,0,worker,dup,0,NULL);
    ok=1;
    for(i=0;i<4;i++) {
        if(!threads[i]||WaitForSingleObject(threads[i],10000)!=WAIT_OBJECT_0||!GetExitCodeThread(threads[i],&code)||code!=0) ok=0;
        if(threads[i]) CloseHandle(threads[i]);
    }
    CHECK("400 balanced concurrent set/clear pairs",ok&&snapshot(dup,&s)&&s.Count[0]==0&&s.Count[1]==1);
    CHECK("last duplicate close retires system",CloseHandle(dup)&&state(SYSTEM_STATE,0)&&state(QUERY_SESSION,0));dup=NULL;
    CHECK("short native state output rejected",info(SYSTEM_STATE,NULL,0,&flags,1)<0);
    CHECK("unexpected native state input rejected",info(SYSTEM_STATE,&flags,sizeof(flags),&flags,sizeof(flags))<0);
    {
        SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
        HANDLE ready=CreateEventA(&sa,TRUE,FALSE,NULL), release=CreateEventA(&sa,TRUE,FALSE,NULL);
        STARTUPINFOA si={0}; PROCESS_INFORMATION pi={0}; char path[MAX_PATH], command[2*MAX_PATH];
        si.cb=sizeof(si);
        GetModuleFileNameA(NULL,path,sizeof(path));
        snprintf(command,sizeof(command),"\"%s\" --child %llu %llu",path,(unsigned long long)(ULONG_PTR)ready,(unsigned long long)(ULONG_PTR)release);
        ok=ready&&release&&CreateProcessA(path,command,NULL,NULL,TRUE,0,NULL,NULL,&si,&pi);
        CHECK("child request process launched",ok);
        if(ok) {
            CHECK("child request visible system-wide",WaitForSingleObject(ready,10000)==WAIT_OBJECT_0&&state(SYSTEM_STATE,SYSTEM));
            SetEvent(release);
            CHECK("child exits without explicit close",WaitForSingleObject(pi.hProcess,10000)==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&code)&&code==0);
            for(i=0;i<100&&!state(SYSTEM_STATE,0);i++) Sleep(10);
            CHECK("process exit retires outstanding request",state(SYSTEM_STATE,0)&&state(QUERY_SESSION,0));
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
        if(ready) CloseHandle(ready);
        if(release) CloseHandle(release);
    }
done:
    if(VALID(h)) CloseHandle(h);
    if(VALID(other)) CloseHandle(other);
    if(dup) CloseHandle(dup);
    fprintf(out,"SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    fflush(out);FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(out)));fclose(out);
    return fail?1:0;
}

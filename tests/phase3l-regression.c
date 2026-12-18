/* Phoenix AMD64 mitigation regression. GPL-2.0-or-later.
 * Irreversible restriction is applied only to an isolated child process. */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include <string.h>

typedef BOOL (WINAPI *GET)(HANDLE,ULONG,PVOID,SIZE_T);
typedef BOOL (WINAPI *SET)(ULONG,PVOID,SIZE_T);
typedef LONG (NTAPI *NATIVE)(HANDLE,ULONG,PVOID,ULONG,ULONG);
typedef ULONG_PTR (WINAPI *GUI)(DWORD);
typedef LONG (NTAPI *CLOCK)(LARGE_INTEGER *);
typedef struct { ULONG flags; BYTE permanent; BYTE reserved[3]; } DEP;
#define DEP_POLICY 0
#define WIN32K_POLICY 4
#define DENIED ((LONG)0xc0000022)
#define BAD_LENGTH ((LONG)0xc0000004)
#define GETTHREADINFO 18
static GET get;
static SET set;
static NATIVE native;
static GUI gui;
static CLOCK clock_call;
static FILE *out;
static int pass,fail;
#define CHECK(label,expr) do { int ok=!!(expr); fprintf(out,"%s %s\n",ok?"PASS":"FAIL",label); if(ok) ++pass; else ++fail; fflush(out); } while(0)
static BOOL load_functions(void)
{
    /* Initialize the GUI client callback table before a baseline Win32k
     * call; loading win32u alone does not initialize USER32. */
    HMODULE k=GetModuleHandleA("kernel32.dll"), n=GetModuleHandleA("ntdll.dll");
    HMODULE u=LoadLibraryA("user32.dll"), w=LoadLibraryA("win32u.dll");
    get=(GET)GetProcAddress(k,"GetProcessMitigationPolicy");
    set=(SET)GetProcAddress(k,"SetProcessMitigationPolicy");
    native=(NATIVE)GetProcAddress(n,"NtPhoenixProcessMitigation");
    clock_call=(CLOCK)GetProcAddress(n,"NtQuerySystemTime");
    gui=w?(GUI)GetProcAddress(w,"NtUserGetThreadState"):NULL;
    return u&&get&&set&&native&&clock_call&&gui;
}
static DWORD WINAPI new_thread(void *unused)
{
    ULONG flags=0;
    volatile DWORD *results=unused;
    results[3]=(DWORD)gui(GETTHREADINFO);
    return get(GetCurrentProcess(),WIN32K_POLICY,&flags,sizeof(flags))&&flags==1&&
           (LONG)results[3]==DENIED ? 0 : 1;
}
static int child(char **argv)
{
    HANDLE mapping=(HANDLE)(ULONG_PTR)_strtoui64(argv[2],NULL,10);
    HANDLE ready=(HANDLE)(ULONG_PTR)_strtoui64(argv[3],NULL,10);
    HANDLE release=(HANDLE)(ULONG_PTR)_strtoui64(argv[4],NULL,10);
    volatile DWORD *bits=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,4*sizeof(DWORD));
    HANDLE self=GetCurrentProcess(),thread;
    DWORD flags=0,code=1;
    LARGE_INTEGER time;
    if(!bits||!load_functions()) return 2;
#define BIT(n,expr) do { if(expr) *bits |= (1u<<(n)); } while(0)
    BIT(0,get(self,WIN32K_POLICY,&flags,sizeof(flags))&&flags==0);
    BIT(1,gui(GETTHREADINFO)==1);
    flags=1;
    BIT(2,set(WIN32K_POLICY,&flags,sizeof(flags)));
    flags=0;
    BIT(3,get(self,WIN32K_POLICY,&flags,sizeof(flags))&&flags==1);
    bits[1]=(DWORD)gui(GETTHREADINFO);
    BIT(4,(LONG)bits[1]==DENIED);
    BIT(5,clock_call(&time)==0&&time.QuadPart>0);
    flags=1;
    BIT(6,set(WIN32K_POLICY,&flags,sizeof(flags)));
    flags=0;
    BIT(7,!set(WIN32K_POLICY,&flags,sizeof(flags))&&GetLastError()==ERROR_ACCESS_DENIED);
    BIT(8,native(self,WIN32K_POLICY,&flags,sizeof(flags),1)==DENIED);
    BIT(9,get(self,WIN32K_POLICY,&flags,sizeof(flags))&&flags==1);
    bits[2]=(DWORD)gui(GETTHREADINFO);
    BIT(10,(LONG)bits[2]==DENIED);
    thread=CreateThread(NULL,0,new_thread,(void*)bits,0,NULL);
    BIT(11,thread&&WaitForSingleObject(thread,10000)==WAIT_OBJECT_0&&GetExitCodeThread(thread,&code)&&code==0);
    if(thread) CloseHandle(thread);
    flags=2;
    BIT(12,!set(WIN32K_POLICY,&flags,sizeof(flags))&&GetLastError()==ERROR_NOT_SUPPORTED);
    BIT(13,get(self,WIN32K_POLICY,&flags,sizeof(flags))&&flags==1);
    if(!SetEvent(ready))return 3;
    if(WaitForSingleObject(release,20000)!=WAIT_OBJECT_0)return 4;
    UnmapViewOfFile((void*)bits);
    return 0;
}
int main(int argc,char **argv)
{
    HANDLE self=GetCurrentProcess(),limited=NULL,query=NULL,event=NULL;
    ULONG f=0,x=0xcccccccc;
    DEP dep;
    PVOID ro=NULL, cross=NULL; DWORD old=0;
    if(argc==5&&!strcmp(argv[1],"--child"))return child(argv);
    if(argc!=2)return 2;
    out=fopen(argv[1],"w");if(!out)return 3;
    CHECK("native x64 build",sizeof(void*)==8&&sizeof(dep)==8);
    CHECK("all public/native exports and raw Win32k stub resolve",load_functions());
    if(!get||!set||!native||!gui||!clock_call)goto done;
    memset(&dep,0xcc,sizeof(dep));
    CHECK("hardware NX is enabled",IsProcessorFeaturePresent(PF_NX_ENABLED));
    CHECK("DEP query accurately reports enabled permanent",get(self,DEP_POLICY,&dep,sizeof(dep))&&dep.flags==3&&dep.permanent==1);
    CHECK("DEP output padding initialized",!dep.reserved[0]&&!dep.reserved[1]&&!dep.reserved[2]);
    dep.flags=0;
    CHECK("DEP disabling is explicitly refused",!set(DEP_POLICY,&dep,sizeof(dep))&&GetLastError()==ERROR_NOT_SUPPORTED);
    dep.flags=3;
    CHECK("immutable DEP setting not falsely accepted",!set(DEP_POLICY,&dep,sizeof(dep))&&GetLastError()==ERROR_NOT_SUPPORTED);
    CHECK("DEP remains enabled",get(self,DEP_POLICY,&dep,sizeof(dep))&&dep.flags==3&&dep.permanent);
    CHECK("initial Win32k restriction inactive",get(self,WIN32K_POLICY,&f,sizeof(f))&&f==0);
    CHECK("raw GUI syscall succeeds in unrestricted parent",gui(GETTHREADINFO)==1);
    CHECK("zero setting is a benign no-op before lock",set(WIN32K_POLICY,&f,sizeof(f)));
    CHECK("native query agrees with public API",native(self,WIN32K_POLICY,&f,sizeof(f),0)==0&&f==0);
    CHECK("unsupported ASLR query leaves buffer untouched",!get(self,1,&x,sizeof(x))&&GetLastError()==ERROR_NOT_SUPPORTED&&x==0xcccccccc);
    CHECK("unsupported dynamic code set refused",!set(2,&f,sizeof(f))&&GetLastError()==ERROR_NOT_SUPPORTED);
    CHECK("unsupported CFG query refused",!get(self,7,&x,sizeof(x))&&GetLastError()==ERROR_NOT_SUPPORTED);
    CHECK("unsupported policy mask refused",!get(self,5,&x,sizeof(x))&&GetLastError()==ERROR_NOT_SUPPORTED);
    f=2;
    CHECK("audit flag refused",!set(WIN32K_POLICY,&f,sizeof(f))&&GetLastError()==ERROR_NOT_SUPPORTED);
    f=0x80000000;
    CHECK("reserved flag refused",!set(WIN32K_POLICY,&f,sizeof(f))&&GetLastError()==ERROR_NOT_SUPPORTED);
    CHECK("invalid set selector refused",native(self,WIN32K_POLICY,&f,sizeof(f),2)<0);
    CHECK("short native query buffer refused",native(self,WIN32K_POLICY,&f,3,0)==BAD_LENGTH);
    CHECK("long native setter buffer refused",native(self,WIN32K_POLICY,&f,8,1)==BAD_LENGTH);
    CHECK("public SIZE_T overflow refused",!get(self,WIN32K_POLICY,&f,((SIZE_T)1<<32)+sizeof(f))&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("null query buffer refused",!get(self,WIN32K_POLICY,NULL,sizeof(f)));
    CHECK("invalid user output address refused",!get(self,WIN32K_POLICY,(void*)1,sizeof(f)));
    CHECK("invalid user input address refused",!set(WIN32K_POLICY,(void*)1,sizeof(f)));
    ro=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READONLY);
    CHECK("read-only query output refused",ro&&!get(self,WIN32K_POLICY,ro,sizeof(f)));
    CHECK("aligned inaccessible query and set refused",ro&&VirtualProtect(ro,4096,PAGE_NOACCESS,&old)&&
          !get(self,WIN32K_POLICY,ro,sizeof(f))&&!set(WIN32K_POLICY,ro,sizeof(f)));
    cross=VirtualAlloc(NULL,8192,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(cross)*(ULONG*)((BYTE*)cross+4092)=0xcccccccc;
    CHECK("DEP output crossing inaccessible boundary refused without partial result",
          cross&&VirtualProtect((BYTE*)cross+4096,4096,PAGE_NOACCESS,&old)&&
          !get(self,DEP_POLICY,(BYTE*)cross+4092,sizeof(dep))&&
          *(ULONG*)((BYTE*)cross+4092)==0xcccccccc);

    CHECK("validation did not change restriction",get(self,WIN32K_POLICY,&f,sizeof(f))&&f==0);
    CHECK("invalid handle refused",!get(NULL,WIN32K_POLICY,&f,sizeof(f)));
    event=CreateEventA(NULL,FALSE,FALSE,NULL);
    CHECK("non-process handle refused",event&&!get(event,WIN32K_POLICY,&f,sizeof(f)));
    CHECK("limited process handle created",DuplicateHandle(self,self,self,&limited,SYNCHRONIZE,FALSE,0));
    CHECK("query access enforced",limited&&!get(limited,WIN32K_POLICY,&f,sizeof(f))&&GetLastError()==ERROR_ACCESS_DENIED);
    CHECK("query-only process handle created",DuplicateHandle(self,self,self,&query,PROCESS_QUERY_INFORMATION,FALSE,0));
    CHECK("query-only handle can read DEP",query&&get(query,DEP_POLICY,&dep,sizeof(dep))&&dep.permanent);
    {
        SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
        HANDLE mapping=CreateFileMappingA(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,4096,NULL),
               ready=CreateEventA(&sa,TRUE,FALSE,NULL),release=CreateEventA(&sa,TRUE,FALSE,NULL);
        volatile DWORD *bits=mapping?MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(DWORD)):NULL;
        STARTUPINFOA si={0};PROCESS_INFORMATION pi={0};char path[MAX_PATH],cmd[2*MAX_PATH];DWORD code=1;
        const char *names[]={"child starts unrestricted","child raw native GUI call works before restriction",
            "child sets irreversible restriction","child reads actual enabled policy",
            "child direct Win32k syscall denied","child native non-GUI clock still works",
            "setting enabled state again succeeds","public attempt to clear denied",
            "native attempt to clear denied","child state remains enabled",
            "child raw GUI call still denied","new thread shares enforcement",
            "audit bit refused even after lockdown","unsupported request preserves state"};
        unsigned j;BOOL started=FALSE,signaled=FALSE;
        si.cb=sizeof(si);
        GetModuleFileNameA(NULL,path,sizeof(path));
        snprintf(cmd,sizeof(cmd),"\"%s\" --child %llu %llu %llu",path,(unsigned long long)(ULONG_PTR)mapping,
            (unsigned long long)(ULONG_PTR)ready,(unsigned long long)(ULONG_PTR)release);
        if(bits&&ready&&release){*bits=0;started=CreateProcessA(path,cmd,NULL,NULL,TRUE,0,NULL,NULL,&si,&pi);}
        CHECK("isolated restriction child launched",started);
        if(started)signaled=WaitForSingleObject(ready,16000)==WAIT_OBJECT_0;
        CHECK("child published results while alive",signaled);
        for(j=0;j<sizeof(names)/sizeof(names[0]);++j)
            CHECK(names[j],signaled&&(*bits&(1u<<j)));
        if(started){
            if(signaled) fprintf(out,"RAW blocked dispatch values: %08lx %08lx new-thread=%08lx\n",
                  (unsigned long)bits[1],(unsigned long)bits[2],(unsigned long)bits[3]);
            f=0;
            CHECK("remote query reads actual child policy",signaled&&get(pi.hProcess,WIN32K_POLICY,&f,sizeof(f))&&f==1);
            CHECK("remote DEP query accurate",signaled&&get(pi.hProcess,DEP_POLICY,&dep,sizeof(dep))&&dep.flags==3&&dep.permanent);
            CHECK("native remote mutation refused",native(pi.hProcess,WIN32K_POLICY,&f,sizeof(f),1)==DENIED);
            CHECK("parent remains unrestricted",get(self,WIN32K_POLICY,&f,sizeof(f))&&f==0);
            CHECK("parent raw GUI call still succeeds",gui(GETTHREADINFO)==1);
            SetEvent(release);
            CHECK("restricted child exits normally",WaitForSingleObject(pi.hProcess,20000)==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&code)&&code==0);
            if(code==STILL_ACTIVE)TerminateProcess(pi.hProcess,99);
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
        if(bits)UnmapViewOfFile((void*)bits);
        if(mapping)CloseHandle(mapping);
        if(ready)CloseHandle(ready);
        if(release)CloseHandle(release);
    }
done:
    if(event)CloseHandle(event);
    if(query)CloseHandle(query);
    if(limited)CloseHandle(limited);
    if(ro)VirtualFree(ro,0,MEM_RELEASE);
    if(cross)VirtualFree(cross,0,MEM_RELEASE);
    fprintf(out,"SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    fflush(out);FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(out)));fclose(out);
    return fail?1:0;
}

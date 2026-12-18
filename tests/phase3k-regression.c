#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include <string.h>

typedef struct { PVOID Address; SIZE_T Length; } RANGE;
typedef struct { PVOID Address; ULONG_PTR Flags; } WS;
typedef BOOL (WINAPI *PREFETCH)(HANDLE,ULONG_PTR,RANGE*,ULONG);
typedef LONG (NTAPI *NATIVE)(HANDLE,ULONG_PTR,RANGE*,ULONG);
typedef BOOL (WINAPI *QUERY)(HANDLE,PVOID,DWORD);
static PREFETCH prefetch;
static NATIVE native_prefetch;
static QUERY query;
static FILE *out;
static int pass,fail;
#define CHECK(label,expr) do { int check_ok=!!(expr); fprintf(out,"%s %s\n",check_ok?"PASS":"FAIL",label); if(check_ok) ++pass; else ++fail; fflush(out); } while(0)
#define PAGE 4096
#define WINDOW (64*1024)
#define CHILD_BASE ((BYTE*)(ULONG_PTR)0x40000000)
static HANDLE file_open(void)
{
    return CreateFileA("a:\\phxdata.bin",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
}
static BYTE expect_byte(ULONG offset)
{
    return (BYTE)(0x21+(offset/PAGE)%67);
}
static BOOL mapped(HANDLE p,void *addr,BOOL expected)
{
    WS w={addr,~(ULONG_PTR)0};
    return query(p,&w,sizeof(w)) && !!(w.Flags&1)==!!expected;
}
static int child(char **argv)
{
    HANDLE ready=(HANDLE)(ULONG_PTR)_strtoui64(argv[2],NULL,10);
    HANDLE release=(HANDLE)(ULONG_PTR)_strtoui64(argv[3],NULL,10);
    HANDLE f=file_open(),m;
    volatile BYTE *v;
    if(f==INVALID_HANDLE_VALUE)return 2;
    m=CreateFileMappingA(f,NULL,PAGE_READONLY,0,0,NULL);
    if(!m)return 3;
    v=MapViewOfFileEx(m,FILE_MAP_READ,0,2*WINDOW,WINDOW,CHILD_BASE);
    if(v!=CHILD_BASE||!SetEvent(ready))return 4;
    if(WaitForSingleObject(release,20000)!=WAIT_OBJECT_0)return 5;
    return v[3*PAGE+17]==expect_byte(2*WINDOW+3*PAGE+17)?0:6;
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleA("kernel32.dll"),n=GetModuleHandleA("ntdll.dll");
    HANDLE self=GetCurrentProcess(),f=INVALID_HANDLE_VALUE,m=NULL,limited=NULL,readable=NULL,ev=NULL,pm=NULL;
    BYTE *v=NULL,*v2=NULL,*private=NULL,*shared=NULL,*bad=NULL,*boundary=NULL;
    RANGE r[2]; DWORD old=0; LONG st; size_t i;
    BOOL ok;
    prefetch=(PREFETCH)GetProcAddress(k,"PrefetchVirtualMemory");
    native_prefetch=(NATIVE)GetProcAddress(n,"NtPhoenixPrefetchVirtualMemory");
    query=(QUERY)GetProcAddress(k,"K32QueryWorkingSetEx");
    if(argc==4&&!strcmp(argv[1],"--child"))return child(argv);
    out=fopen(argc>1?argv[1]:"phx3k.txt","w");if(!out)return 1;
    fprintf(out,"Phoenix ReactOS Phase 3K native AMD64 file-backed prefetch\n");
    CHECK("Win32 native transport and working-set exports",prefetch&&native_prefetch&&query);
    if(!prefetch||!native_prefetch||!query)goto done;
    f=file_open();
    CHECK("deterministic data file opened",f!=INVALID_HANDLE_VALUE);
    if(f==INVALID_HANDLE_VALUE)goto done;
    m=CreateFileMappingA(f,NULL,PAGE_READONLY,0,0,NULL);
    CHECK("read-only data section created",m!=NULL);
    if(!m)goto done;
    v=MapViewOfFile(m,FILE_MAP_READ,0,0,WINDOW);
    v2=MapViewOfFile(m,FILE_MAP_READ,0,WINDOW,WINDOW);
    CHECK("two independent file-offset views mapped",v&&v2&&v!=v2);
    if(!v||!v2)goto done;
    r[0]=(RANGE){v+PAGE+17,2*PAGE-17};r[1]=(RANGE){v2+4*PAGE,3*PAGE};
    CHECK("cold first and second views not in working set",mapped(self,v+PAGE,FALSE)&&mapped(self,v2+4*PAGE,FALSE));
    CHECK("zero count rejected",!prefetch(self,0,r,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("nonzero flags rejected",!prefetch(self,1,r,1)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("null array rejected",!prefetch(self,1,NULL,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("excessive count rejected",!prefetch(self,65,r,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("invalid process handle rejected",!prefetch(NULL,1,r,0)&&GetLastError()==ERROR_INVALID_HANDLE);
    ev=CreateEventA(NULL,FALSE,FALSE,NULL);
    CHECK("wrong object type rejected",ev&&!prefetch(ev,1,r,0));
    limited=OpenProcess(PROCESS_QUERY_INFORMATION,FALSE,GetCurrentProcessId());
    CHECK("query-only handle created",limited!=NULL);
    CHECK("query-only process handle denied",limited&&!prefetch(limited,1,r,0)&&GetLastError()==ERROR_ACCESS_DENIED);
    readable=OpenProcess(PROCESS_VM_READ,FALSE,GetCurrentProcessId());
    CHECK("read-only process handle created",readable!=NULL);
    bad=VirtualAlloc(NULL,PAGE,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
    CHECK("unreadable descriptor array rejected",bad&&!prefetch(self,1,(RANGE*)bad,0));
    boundary=VirtualAlloc(NULL,2*PAGE,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    ok=boundary&&VirtualProtect(boundary+PAGE,PAGE,PAGE_NOACCESS,&old);
    CHECK("descriptor boundary guard setup",ok);
    if(ok){
        RANGE *partial=(RANGE*)(boundary+PAGE-sizeof(RANGE));*partial=r[0];
        CHECK("partially inaccessible array rejected",!prefetch(self,2,partial,0));
    }
    { RANGE x={v,0}; CHECK("zero length rejected",!prefetch(self,1,&x,0)&&GetLastError()==ERROR_INVALID_PARAMETER); }
    { RANGE x={(PVOID)(ULONG_PTR)1,1}; CHECK("low address rejected",!prefetch(self,1,&x,0)); }
    { RANGE x={(PVOID)(ULONG_PTR)-PAGE,2*PAGE}; CHECK("kernel address rejected",!prefetch(self,1,&x,0)); }
    { RANGE x={v,(SIZE_T)-1}; CHECK("overflow rejected",!prefetch(self,1,&x,0)); }
    { RANGE x={v,9*1024*1024}; CHECK("excessive total bytes rejected",!prefetch(self,1,&x,0)&&GetLastError()==ERROR_INVALID_PARAMETER); }
    { RANGE x={v+WINDOW-1,2}; CHECK("cross-view range rejected",!prefetch(self,1,&x,0)); }
    private=VirtualAlloc(NULL,PAGE,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    { RANGE x={private,PAGE}; CHECK("private demand-zero region explicitly unsupported",private&&!prefetch(self,1,&x,0)&&GetLastError()==ERROR_NOT_SUPPORTED); }
    CHECK("unsupported private page not touched",private&&mapped(self,private,FALSE));
    pm=CreateFileMappingA(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,PAGE,NULL);
    if(pm)shared=MapViewOfFile(pm,FILE_MAP_READ,0,0,PAGE);
    { RANGE x={shared,PAGE}; CHECK("pagefile-backed mapping explicitly unsupported",shared&&!prefetch(self,1,&x,0)); }
    ok=VirtualProtect(v2+8*PAGE,PAGE,PAGE_NOACCESS,&old);
    CHECK("mapped no-access protection applied",ok);
    if(ok){
        RANGE x={v2+8*PAGE,PAGE}; CHECK("inaccessible mapped range rejected",!prefetch(self,1,&x,0)&&GetLastError()==ERROR_NOACCESS);
        CHECK("restore mapped protection",VirtualProtect(v2+8*PAGE,PAGE,old,&old));
    }
    { RANGE mixed[2]={r[0],{private,PAGE}}; CHECK("mixed valid/unsupported batch rejected before I/O",!prefetch(self,2,mixed,0)); }
    CHECK("discontiguous section prefetch with VM_READ",readable&&prefetch(readable,2,r,0));
    CHECK("prefetch does not map first range into working set",mapped(self,v+PAGE,FALSE)&&mapped(self,v+2*PAGE,FALSE));
    CHECK("prefetch does not map second range into working set",mapped(self,v2+4*PAGE,FALSE)&&mapped(self,v2+6*PAGE,FALSE));
    CHECK("neighbor page remains unmapped",mapped(self,v+3*PAGE,FALSE));
    st=native_prefetch(self,2,r,0);
    CHECK("repeat native prefetch succeeds for warm pages",st==0);
    CHECK("repeat native prefetch still leaves target VA unmapped",mapped(self,v+PAGE,FALSE));
    ok=TRUE;
    for(i=PAGE;i<3*PAGE;i+=257) if(v[i]!=expect_byte((ULONG)i))ok=FALSE;
    CHECK("first prefetched range contains correct file bytes",ok);
    ok=TRUE;
    for(i=4*PAGE;i<7*PAGE;i+=257) if(v2[i]!=expect_byte((ULONG)(WINDOW+i)))ok=FALSE;
    CHECK("second nonzero file-offset range has correct bytes",ok);
    CHECK("ordinary read now maps pages",mapped(self,v+PAGE,TRUE)&&mapped(self,v2+4*PAGE,TRUE));
    CHECK("file data unaffected by prefetch",v[PAGE+13]==expect_byte(PAGE+13)&&v2[6*PAGE+9]==expect_byte(WINDOW+6*PAGE+9));
    {
        SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
        HANDLE ready=CreateEventA(&sa,TRUE,FALSE,NULL),release=CreateEventA(&sa,TRUE,FALSE,NULL),remote=NULL;
        STARTUPINFOA si={0};PROCESS_INFORMATION pi={0};char path[MAX_PATH],cmd[2*MAX_PATH];DWORD code=0;
        si.cb=sizeof(si);
        GetModuleFileNameA(NULL,path,sizeof(path));
        snprintf(cmd,sizeof(cmd),"\"%s\" --child %llu %llu",path,(unsigned long long)(ULONG_PTR)ready,(unsigned long long)(ULONG_PTR)release);
        ok=ready&&release&&CreateProcessA(path,cmd,NULL,NULL,TRUE,0,NULL,NULL,&si,&pi);
        CHECK("remote mapping child launched",ok);
        if(ok){
            BOOL started=WaitForSingleObject(ready,12000)==WAIT_OBJECT_0;
            RANGE x={CHILD_BASE+3*PAGE+17,1};
            CHECK("child mapped independent file-offset view",started);
            if(started){
                remote=OpenProcess(PROCESS_VM_READ,FALSE,pi.dwProcessId);
                CHECK("child range initially unmapped",mapped(pi.hProcess,x.Address,FALSE));
                CHECK("foreign process prefetch via VM_READ",remote&&prefetch(remote,1,&x,0));
                CHECK("foreign target VA stays unmapped",mapped(pi.hProcess,x.Address,FALSE));
            }
            SetEvent(release);
            CHECK("child reads matching byte and exits",WaitForSingleObject(pi.hProcess,20000)==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&code)&&code==0);
            if(remote)CloseHandle(remote);
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
        if(ready)CloseHandle(ready);
        if(release)CloseHandle(release);
    }
    CHECK("unmap first view",UnmapViewOfFile(v));v=NULL;
    CHECK("unmap second view",UnmapViewOfFile(v2));v2=NULL;
    CHECK("released view no longer accepted",!prefetch(self,1,r,0));
done:
    if(boundary)VirtualFree(boundary,0,MEM_RELEASE);
    if(bad)VirtualFree(bad,0,MEM_RELEASE);
    if(shared)UnmapViewOfFile(shared);
    if(pm)CloseHandle(pm);
    if(private)VirtualFree(private,0,MEM_RELEASE);
    if(v)UnmapViewOfFile(v);
    if(v2)UnmapViewOfFile(v2);
    if(m)CloseHandle(m);
    if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);
    if(limited)CloseHandle(limited);
    if(readable)CloseHandle(readable);
    if(ev)CloseHandle(ev);
    fprintf(out,"SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    fflush(out);FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(out)));fclose(out);
    return fail?1:0;
}

/* Phoenix Phase 3G native AMD64 API and pageable-file behavior regression.
 * No import of new APIs: resolve names dynamically against the candidate OS.
 */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <io.h>
#include <string.h>

typedef BOOL (WINAPI *INFO)(HANDLE, DWORD, PVOID, DWORD);
typedef LONG (NTAPI *QUERY)(HANDLE, ULONG, PVOID, ULONG, PULONG);
typedef LONG (NTAPI *SET)(HANDLE, ULONG, PVOID, ULONG);
typedef struct { USHORT machine, reserved; DWORD attrs; } MACHINE;
typedef struct { PVOID address; ULONG_PTR flags; } WS;
typedef BOOL (WINAPI *WSQUERY)(HANDLE, PVOID, DWORD);

static INFO st, gt, sp, gp;
static QUERY qt, qp;
static SET nt, np;
static WSQUERY ws;
static FILE *report;
static int pass, fail;
static void check(const char *label, BOOL ok)
{
    printf("%-60s %s\n",label,ok?"PASS":"FAIL");
    if(report) { fprintf(report,"%-60s %s\n",label,ok?"PASS":"FAIL"); fflush(report); FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(report))); }
    if(ok) ++pass; else ++fail;
}
static BOOL put(INFO f,HANDLE h,DWORD v) { return f(h,0,&v,sizeof(v)); }
static DWORD get(INFO f,HANDLE h)
{
    DWORD v=0xdeadbeef;
    return f(h,0,&v,sizeof(v))?v:0xffffffff;
}
static BOOL fails(INFO f,HANDLE h,DWORD cl,PVOID p,DWORD n)
{
    SetLastError(0);
    return !f(h,cl,p,n)&&GetLastError()!=0;
}
/* Fault several distinct file-backed pages in from a freshly prepared FAT image.
 * The debug kernel records the page-priority buckets selected by actual faults. */
static BOOL touch_file(const char *name)
{
    HANDLE f=CreateFileA(name,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL), map;
    volatile const unsigned char *view;
    BOOL ok=TRUE;
    unsigned i;
    if(f==INVALID_HANDLE_VALUE) return FALSE;
    map=CreateFileMappingA(f,NULL,PAGE_READONLY,0,0,NULL);
    if(!map) { CloseHandle(f); return FALSE; }
    view=MapViewOfFile(map,FILE_MAP_READ,0,0,32768);
    if(!view) { CloseHandle(map); CloseHandle(f); return FALSE; }
    for(i=0;i<8;i++) if(view[i*4096]!=(unsigned char)(0x31+i)) ok=FALSE;
    if(ws) {
        WS e={(PVOID)view,0};
        if(!ws(GetCurrentProcess(),&e,sizeof(e)) || !(e.flags&1)) ok=FALSE;
    }
    UnmapViewOfFile((PVOID)view);
    CloseHandle(map);
    CloseHandle(f);
    return ok;
}
static DWORD WINAPI worker(LPVOID unused)
{
    (void)unused;
    if(get(gt,GetCurrentThread())!=1) return 2;
    if(!touch_file("A:\\PHXTHR.BIN")) return 3;
    return 42;
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleA("kernel32.dll"),n=GetModuleHandleA("ntdll.dll");
    HANDLE p=GetCurrentProcess(),t=GetCurrentThread(),pl,tl,workerh,denied;
    DWORD v,l,ec=0,cp,ct;
    LONG status;
    MACHINE machine;
    PVOID bad;
    STARTUPINFOA si={0};
    PROCESS_INFORMATION pi={0};
    char childcmd[]="A:\\PHX3G.EXE --idle";
    if(argc>1 && !strcmp(argv[1],"--idle")) return 0;
    if(argc>1) report=fopen(argv[1],"w");
    if(!report) return 2;
    fprintf(report,"PHOENIX PHASE 3G (process %u-bit)\n",(unsigned)(sizeof(void*)*8));
    st=(INFO)GetProcAddress(k,"SetThreadInformation");
    gt=(INFO)GetProcAddress(k,"GetThreadInformation");
    sp=(INFO)GetProcAddress(k,"SetProcessInformation");
    gp=(INFO)GetProcAddress(k,"GetProcessInformation");
    qt=(QUERY)GetProcAddress(n,"NtQueryInformationThread");
    qp=(QUERY)GetProcAddress(n,"NtQueryInformationProcess");
    nt=(SET)GetProcAddress(n,"NtSetInformationThread");
    np=(SET)GetProcAddress(n,"NtSetInformationProcess");
    ws=(WSQUERY)GetProcAddress(k,"K32QueryWorkingSetEx");
    check("All four public information APIs exported",st&&gt&&sp&&gp);
    check("Native thread/process query/set and working-set APIs available",qt&&qp&&nt&&np&&ws);
    if(!st||!gt||!sp||!gp||!qt||!qp||!nt||!np||!ws) goto done;

    cp=GetPriorityClass(p);
    ct=(DWORD)GetThreadPriority(t);
    check("Initial process memory priority is normal",get(gp,p)==5);
    check("Initial thread inherits normal",get(gt,t)==5);
    check("Set process default low",put(sp,p,2));
    check("Process getter reports new default",get(gp,p)==2);
    check("Current unoverridden thread inherits process default",get(gt,t)==2);
    v=l=0; status=qp(p,39,&v,sizeof(v),&l);
    check("Native ProcessPagePriority returns same value and length",status==0&&v==2&&l==4);
    v=l=0; status=qt(t,24,&v,sizeof(v),&l);
    check("Native ThreadPagePriority returns inherited value and length",status==0&&v==2&&l==4);
    /* File backing should be readable and resident after faulting. */
    check("Fault distinct file-backed pages at inherited low priority",touch_file("A:\\PHXLOW.BIN"));

    workerh=CreateThread(NULL,0,worker,NULL,CREATE_SUSPENDED,NULL);
    check("Create independent suspended worker",workerh!=NULL);
    if(workerh) {
        check("New worker inherits the current process default",get(gt,workerh)==2);
        check("Set worker override to very low",put(st,workerh,1));
        check("Worker override differs from main thread",get(gt,workerh)==1&&get(gt,t)==2);
        check("Change process default to medium",put(sp,p,3));
        check("Worker retains explicit priority, main inherits change",get(gt,workerh)==1&&get(gt,t)==3);
        check("Resume worker with independent page priority",ResumeThread(workerh)==1);
        DWORD wait=WaitForSingleObject(workerh,30000);
        if(wait==WAIT_OBJECT_0) GetExitCodeThread(workerh,&ec);
        check("Worker verifies priority and faults its distinct mapped file",wait==WAIT_OBJECT_0&&ec==42);
        CloseHandle(workerh);
    }
    check("Set main thread explicit below-normal",put(st,t,4));
    check("Return process default to normal",put(sp,p,5));
    check("Explicit main-thread priority persists",get(gt,t)==4&&get(gp,p)==5);
    for(v=1;v<=5;v++) {
        DWORD read=0;
        status=nt(t,24,&v,sizeof(v));
        qt(t,24,&read,sizeof(read),NULL);
        char caption[70];
        snprintf(caption,sizeof(caption),"Native thread priority %lu roundtrip",(unsigned long)v);
        check(caption,status==0&&read==v&&get(gt,t)==v);
    }
    v=3; status=np(p,39,&v,sizeof(v));
    check("Native process setter observable through public API",status==0&&get(gp,p)==3);
    check("Explicit normal thread unaffected by process change",get(gt,t)==5);
    check("Restore process default",put(sp,p,5));
    check("CPU process priority class remains unchanged",GetPriorityClass(p)==cp);
    check("CPU thread scheduling priority remains unchanged",(DWORD)GetThreadPriority(t)==ct);

    pl=OpenProcess(0x1000,FALSE,GetCurrentProcessId()); /* QUERY_LIMITED_INFORMATION */
    tl=OpenThread(0x0800,FALSE,GetCurrentThreadId());
    check("Open limited query process/thread handles",pl&&tl);
    if(pl&&tl) {
        check("Limited process query succeeds",get(gp,pl)==5);
        check("Limited thread query succeeds",get(gt,tl)==5);
        v=1;
        check("Limited process handle cannot set priority",fails(sp,pl,0,&v,sizeof(v)));
        check("Limited thread handle cannot set priority",fails(st,tl,0,&v,sizeof(v)));
    }
    if(pl) CloseHandle(pl);
    if(tl) CloseHandle(tl);
    pl=OpenProcess(PROCESS_QUERY_INFORMATION,FALSE,GetCurrentProcessId());
    tl=OpenThread(THREAD_QUERY_INFORMATION,FALSE,GetCurrentThreadId());
    check("Full-query-only process handle can query",pl&&get(gp,pl)==5);
    check("Full-query-only thread handle can query",tl&&get(gt,tl)==5);
    if(pl) CloseHandle(pl);
    if(tl) CloseHandle(tl);
    denied=OpenProcess(PROCESS_SET_INFORMATION,FALSE,GetCurrentProcessId());
    check("Open set-only process handle",denied!=NULL);
    if(denied) { check("Set-only process handle cannot query",fails(gp,denied,0,&v,4)); CloseHandle(denied); }
    denied=OpenThread(THREAD_SET_INFORMATION,FALSE,GetCurrentThreadId());
    check("Open set-only thread handle",denied!=NULL);
    if(denied) { check("Set-only thread handle cannot query",fails(gt,denied,0,&v,4)); CloseHandle(denied); }

    v=0;
    check("Reject thread priority zero",fails(st,t,0,&v,4));
    check("Reject process priority zero",fails(sp,p,0,&v,4));
    v=6;
    check("Reject out-of-range thread priority",fails(st,t,0,&v,4));
    check("Reject out-of-range process priority",fails(sp,p,0,&v,4));
    v=2;
    check("Reject short set length",fails(st,t,0,&v,3));
    check("Reject oversized query length",fails(gp,p,0,&v,8));
    check("Reject null output",fails(gt,t,0,NULL,4));
    check("Reject null input",fails(sp,p,0,NULL,4));
    check("Reject kernel-range buffer without faulting",fails(gt,t,0,(PVOID)(ULONG_PTR)0xffff800000000000ULL,4));
    check("Reject misaligned buffer",fails(sp,p,0,((char*)&v)+1,4));
    check("Reject invalid process/thread handles",fails(gp,NULL,0,&v,4)&&fails(st,NULL,0,&v,4));
    check("Reject unsupported thread power policy",fails(st,t,3,&v,4));
    check("Reject unsupported process power policy",fails(sp,p,4,&v,4));
    check("Reject unknown information class",fails(gt,t,999,&v,4)&&fails(gp,p,999,&v,4));
    bad=VirtualAlloc(NULL,4096,MEM_COMMIT|MEM_RESERVE,PAGE_NOACCESS);
    check("Allocate inaccessible buffer",bad!=NULL);
    if(bad) {
        check("Native page-priority setter rejects unreadable buffer",nt(t,24,bad,4)==(LONG)0xc0000005);
        check("Native page-priority query rejects unwritable buffer",qp(p,39,bad,4,NULL)==(LONG)0xc0000005);
        VirtualFree(bad,0,MEM_RELEASE);
    }
    check("Rejected changes leave both priorities unchanged",get(gp,p)==5&&get(gt,t)==5);

    memset(&machine,0xcc,sizeof(machine));
    check("ProcessMachineTypeInfo reports native AMD64 kernel and user",
          gp(p,9,&machine,sizeof(machine))&&machine.machine==0x8664&&machine.reserved==0&&machine.attrs==3);
    check("Machine information rejects truncated buffer",fails(gp,p,9,&machine,4));
    check("Machine information rejects invalid handle",fails(gp,NULL,9,&machine,sizeof(machine)));
    si.cb=sizeof(si);
    BOOL created=CreateProcessA("A:\\PHX3G.EXE",childcmd,NULL,NULL,FALSE,CREATE_SUSPENDED,NULL,NULL,&si,&pi);
    check("Create separate suspended AMD64 child",created);
    if(created) {
        check("Child initially has independent normal process memory priority",get(gp,pi.hProcess)==5);
        check("Set child process memory priority without affecting parent",
              put(sp,pi.hProcess,1)&&get(gp,pi.hProcess)==1&&get(gp,p)==5);
        check("Child initial thread inherits child process setting",
              get(gt,pi.hThread)==1);
        memset(&machine,0,sizeof(machine));
        check("Query independent child machine type",gp(pi.hProcess,9,&machine,sizeof(machine))&&machine.machine==0x8664);
        TerminateProcess(pi.hProcess,0);
        WaitForSingleObject(pi.hProcess,5000);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
done:
    fprintf(report,"SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    printf("SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    fclose(report);
    return fail?1:0;
}

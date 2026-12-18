/* Diagnostic only: validate actual execute/non-execute behavior in sacrificial
 * child processes. Do not use this result alone to declare complete DEP. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef int (*SMALLFUNC)(void);
static const unsigned char code[]={0xb8,42,0,0,0,0xc3}; /* mov eax,42; ret */
static LONG CALLBACK av(EXCEPTION_POINTERS *e)
{
    if(e->ExceptionRecord->ExceptionCode==EXCEPTION_ACCESS_VIOLATION)
        ExitProcess(e->ExceptionRecord->NumberParameters>=2 &&
                    e->ExceptionRecord->ExceptionInformation[0]==8?0xe0:0xe1);
    ExitProcess(0xe2);
    return EXCEPTION_CONTINUE_SEARCH;
}
static DWORD attempt(const char *mode)
{
    LPVOID ptr;
    DWORD old;
    HANDLE f,m;
    int r;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    if(!AddVectoredExceptionHandler(1,av)) return 0xe3;
    if(!strcmp(mode,"image")) return ((SMALLFUNC)(ULONG_PTR)code)();
    if(!strcmp(mode,"file")) {
        f=CreateFileA("A:\\PHXNX.BIN",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
        if(f==INVALID_HANDLE_VALUE) return 0xe4;
        m=CreateFileMappingA(f,NULL,PAGE_READONLY,0,0,NULL);
        if(!m) return 0xe5;
        ptr=MapViewOfFile(m,FILE_MAP_READ,0,0,0);
        if(!ptr) return 0xe6;
        return ((SMALLFUNC)ptr)();
    }
    ptr=VirtualAlloc(NULL,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!ptr) return 0xe7;
    memcpy(ptr,code,sizeof(code));
    FlushInstructionCache(GetCurrentProcess(),ptr,sizeof(code));
    if(!strcmp(mode,"rx")||!strcmp(mode,"toggle")) {
        if(!VirtualProtect(ptr,4096,PAGE_EXECUTE_READ,&old)) return 0xe8;
        if(!strcmp(mode,"toggle")) {
            r=((SMALLFUNC)ptr)();
            if(r!=42) return 0xe9;
            if(!VirtualProtect(ptr,4096,PAGE_READWRITE,&old)) return 0xea;
        }
    }
    return ((SMALLFUNC)ptr)();
}
int main(int argc,char **argv)
{
    if(argc==3&&!strcmp(argv[1],"--child")) return (int)attempt(argv[2]);
    if(argc<2) return 2;
    FILE *f=fopen(argv[1],"w"); if(!f) return 2;
    const char *modes[]={"rx","rw","toggle","file","image"};
    int i,expected=0,unexpected=0;
    fprintf(f,"PHOENIX PHASE 3G NX DIAGNOSTIC ONLY\nGetSystemDEPPolicy=%u\n",(unsigned)GetSystemDEPPolicy());
    for(i=0;i<5;i++) {
        STARTUPINFOA si={0}; PROCESS_INFORMATION pi={0};
        char cmd[128]; DWORD exitcode=0xffffffff, wait;
        si.cb=sizeof(si);
        snprintf(cmd,sizeof(cmd),"A:\\PHXNX.EXE --child %s",modes[i]);
        if(CreateProcessA("A:\\PHXNX.EXE",cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)) {
            wait=WaitForSingleObject(pi.hProcess,15000);
            if(wait==WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess,&exitcode);
            else { TerminateProcess(pi.hProcess,0xeb); WaitForSingleObject(pi.hProcess,3000); }
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }
        DWORD want=i==0?42:0xe0;
        fprintf(f,"%-12s exit=0x%08lx expected=0x%08lx %s\n",modes[i],(unsigned long)exitcode,(unsigned long)want,exitcode==want?"MATCH":"MISMATCH");
        printf("%s exit=%lx expected=%lx\n",modes[i],(unsigned long)exitcode,(unsigned long)want);
        fflush(f);
        if(exitcode==want) expected++; else unexpected++;
    }
    fprintf(f,"DIAGNOSTIC match=%d mismatch=%d\nCOMPLETE\n",expected,unexpected);
    fclose(f);
    return unexpected?1:0;
}

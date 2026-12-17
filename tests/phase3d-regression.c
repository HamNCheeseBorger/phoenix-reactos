/* Native AMD64 Phoenix phase 3D: precise UTC clock checks. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>

typedef VOID (WINAPI *precise_fn)(LPFILETIME);
typedef LONG (NTAPI *native_fn)(LARGE_INTEGER*);
static FILE *report;
static unsigned pass, fail, skip;
static void line(const char *fmt,...)
{
    char s[512]; va_list a;
    va_start(a,fmt); vsnprintf(s,sizeof(s),fmt,a); va_end(a);
    fputs(s,stdout); fflush(stdout); fputs(s,report); fflush(report);
}
static void check(const char *name, BOOL result)
{
    line("%-53s %s\n",name,result?"PASS":"FAIL");
    if(result) pass++; else fail++;
}
static LONGLONG ft(FILETIME t)
{
    return (LONGLONG)(((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime);
}
static LONGLONG coarse(void)
{
    FILETIME t; GetSystemTimeAsFileTime(&t); return ft(t);
}
static LONGLONG precise(precise_fn fn)
{
    FILETIME t={0,0}; fn(&t); return ft(t);
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleA("kernel32.dll"),nt=GetModuleHandleA("ntdll.dll");
    precise_fn fn=(precise_fn)(void*)GetProcAddress(k,"GetSystemTimePreciseAsFileTime");
    native_fn q=(native_fn)(void*)GetProcAddress(nt,"NtQuerySystemTimePrecise");
    native_fn z=(native_fn)(void*)GetProcAddress(nt,"ZwQuerySystemTimePrecise");
    FILETIME t;
    LARGE_INTEGER f,a,b,x;
    LONGLONG c0,c1,p,p0,p1,prev,stable=0,distinct=0,backward=0,outside=0,wall,elapsed;
    DWORD_PTR mask,sysmask,old;
    unsigned i;
    report=fopen(argc>1?argv[1]:"A:\\PHX3D.TXT","w");
    if(!report)return 2;
    line("PHOENIX PHASE 3D (process %u-bit)\n",(unsigned)(sizeof(void*)*8));
    check("GetSystemTimePreciseAsFileTime export",fn!=NULL);
    check("NtQuerySystemTimePrecise export",q!=NULL);
    check("ZwQuerySystemTimePrecise export",z!=NULL);
    if(!fn||!q||!z)goto done;
    c0=coarse(); fn(&t); p=ft(t); c1=coarse();
    check("Precise output is valid UTC FILETIME",p>=c0&&p<=c1+1000000);
    check("Native syscall writes actual UTC",q(&x)==0&&x.QuadPart>=c0&&x.QuadPart<=coarse()+1000000);
    check("Native Zw alias writes actual UTC",z(&x)==0&&x.QuadPart>=c0&&x.QuadPart<=coarse()+1000000);
    {
        LONG status=q(NULL);
        line("  Null pointer status=%08lx\n",(unsigned long)status);
        check("Native syscall rejects null pointer",status==(LONG)0xc0000005);
        status=q((LARGE_INTEGER*)(ULONG_PTR)~(ULONG_PTR)0);
        line("  Invalid high pointer status=%08lx\n",(unsigned long)status);
        check("Native syscall rejects kernel-range pointer",status==(LONG)0xc0000005);
        LARGE_INTEGER *noaccess=VirtualAlloc(NULL,4096,MEM_COMMIT|MEM_RESERVE,PAGE_NOACCESS);
        check("Allocate inaccessible user-mode page",noaccess!=NULL);
        if(noaccess){
            status=q(noaccess);
            line("  Inaccessible page status=%08lx\n",(unsigned long)status);
            check("Native syscall rejects inaccessible page",status==(LONG)0xc0000005);
            VirtualFree(noaccess,0,MEM_RELEASE);
        }
    }
    check("QPC frequency available",QueryPerformanceFrequency(&f)&&f.QuadPart>0);
    prev=precise(fn);
    for(i=0;i<20000;i++){
        c0=coarse(); p0=precise(fn); p1=precise(fn); c1=coarse();
        if(p0<prev||p1<p0)backward++;
        prev=p1;
        if(c0==c1){stable++;if(p1>p0)distinct++;}
        if(p0<c0||p1>c1+1000000)outside++;
    }
    line("  Same coarse tick pairs=%lld, advancing pairs=%lld, backward=%lld, outside=%lld\n",stable,distinct,backward,outside);
    check("Precise clock advances within coarse ticks",stable>100&&distinct>100);
    check("No backward clock steps during tight loop",backward==0);
    check("Precise clock remains near coarse UTC",outside==0);
    QueryPerformanceCounter(&a);p0=precise(fn);Sleep(250);p1=precise(fn);QueryPerformanceCounter(&b);
    wall=p1-p0;elapsed=(b.QuadPart-a.QuadPart)*10000000LL/f.QuadPart;
    line("  Sleep UTC delta=%lld, QPC delta=%lld (100ns)\n",wall,elapsed);
    check("Clock follows elapsed counter time across sleep",wall>1500000&&wall<15000000&&wall-elapsed<500000&&elapsed-wall<500000);
    if(GetProcessAffinityMask(GetCurrentProcess(),&mask,&sysmask)&&(mask&(mask-1))){
        DWORD_PTR first=mask&(~mask+1),rest=mask&~first,second=rest&(~rest+1);
        old=SetThreadAffinityMask(GetCurrentThread(),first);
        if(old){
            p0=precise(fn);Sleep(1);
            if(SetThreadAffinityMask(GetCurrentThread(),second)){
                p1=precise(fn);check("Cross-CPU precise UTC remains coherent",p1>=p0&&p1<=coarse()+1000000);
            }else check("Switch to second CPU",FALSE);
            SetThreadAffinityMask(GetCurrentThread(),old);
        }else check("Switch to first CPU",FALSE);
    }else{line("  Cross-CPU test not applicable to single visible CPU\n");}
done:
    line("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:0;
}

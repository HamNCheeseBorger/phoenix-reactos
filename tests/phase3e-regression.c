/* Phoenix 3E: genuine AMD64 backing-page discard and failure atomicity. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>

typedef DWORD (WINAPI *discard_fn)(PVOID,SIZE_T);
typedef LONG (NTAPI *ntdiscard_fn)(PVOID,SIZE_T);
typedef BOOL (WINAPI *ws_fn)(HANDLE,PVOID,DWORD);
typedef struct {PVOID Address; ULONG_PTR Flags;} WS;
static FILE *report;
static unsigned pass,fail,skip;
static SIZE_T page;
static discard_fn discard;
static ws_fn ws;
static void line(const char *fmt,...){
    char s[512];va_list a;va_start(a,fmt);vsnprintf(s,sizeof(s),fmt,a);va_end(a);
    fputs(s,stdout);fflush(stdout);fputs(s,report);fflush(report);
}
static void check(const char *name,BOOL ok){
    line("%-56s %s\n",name,ok?"PASS":"FAIL");if(ok)pass++;else fail++;
}
static BOOL resident(void *p){
    WS e={p,~(ULONG_PTR)0};
    return ws(GetCurrentProcess(),&e,sizeof(e)) && (e.Flags&1)!=0;
}
static BOOL rwcommitted(void *p,void *base){
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery(p,&m,sizeof(m))==sizeof(m) && m.State==MEM_COMMIT &&
           m.Protect==PAGE_READWRITE && m.Type==MEM_PRIVATE && m.AllocationBase==base;
}
static void memory_tests(ntdiscard_fn native,ntdiscard_fn zw){
    volatile BYTE *p=VirtualAlloc(NULL,4*page,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    DWORD err,old,ignored; BOOL ok; unsigned i;
    check("Allocate 4 committed RW private pages",p!=NULL);if(!p)return;
    p[0]=0x12;p[page]=0x34;p[page*2]=0x56;p[page*3]=0x78;
    check("Touched pages resident before discard",resident((void*)p)&&resident((void*)(p+page))&&resident((void*)(p+2*page))&&resident((void*)(p+3*page)));
    err=discard((void*)(p+page),page*2);line("  Discard middle pages error=%lu\n",err);
    check("Discard middle pages succeeds",err==ERROR_SUCCESS);
    check("Discarded pages no longer resident",!resident((void*)(p+page))&&!resident((void*)(p+2*page)));
    check("Neighboring pages stay resident and unchanged",resident((void*)p)&&resident((void*)(p+3*page))&&p[0]==0x12&&p[3*page]==0x78);
    check("Discarded range still committed RW, same allocation",rwcommitted((void*)(p+page),(void*)p)&&rwcommitted((void*)(p+2*page),(void*)p));
    check("Phoenix demand-zero backing observed on re-access",p[page]==0&&p[2*page]==0);
    p[page]=0x91;p[2*page]=0x92;
    check("Discarded pages writable and resident again",p[page]==0x91&&p[2*page]==0x92&&resident((void*)(p+page))&&resident((void*)(p+2*page)));
    err=discard((void*)(p+1),page);check("Reject unaligned address without changing data",err!=0&&p[0]==0x12);
    err=discard((void*)p,page-1);check("Reject non-page-multiple size, preserve data",err!=0&&p[0]==0x12);
    check("Reject zero-size range",discard((void*)p,0)!=0);
    check("Reject overflow/invalid range",discard((void*)(ULONG_PTR)~(ULONG_PTR)(page-1),2*page)!=0);
    ok=VirtualProtect((void*)(p+2*page),page,PAGE_READONLY,&old);
    check("Set one page read-only",ok);
    if(ok){
        err=discard((void*)(p+page),2*page);
        check("Mixed protection rejected for entire range",err!=0&&resident((void*)(p+page))&&p[page]==0x91&&p[2*page]==0x92);
        VirtualProtect((void*)(p+2*page),page,old,&ignored);
    }
    ok=VirtualLock((void*)(p+2*page),page);check("Lock one page in memory",ok);
    if(ok){
        err=discard((void*)(p+page),2*page);
        check("Locked page rejects whole discard atomically",err!=0&&resident((void*)(p+page))&&p[page]==0x91&&p[2*page]==0x92);
        check("Original VirtualLock can still be released",VirtualUnlock((void*)(p+2*page),page));
    }
    check("Native syscall works on own private page",native((void*)p,page)==0&&!resident((void*)p));
    p[0]=0xaa;
    check("Native Zw alias discards backing",zw((void*)p,page)==0&&!resident((void*)p));
    ok=TRUE;
    for(i=0;i<16;i++){p[0]=(BYTE)(i+1);if(discard((void*)p,page)||resident((void*)p)){ok=FALSE;break;}}
    check("Repeated write/discard cycles reclaim residency",ok);
    check("Release allocation after discarded pages",VirtualFree((void*)p,0,MEM_RELEASE));
}
static void reserve_tests(void){
    volatile BYTE *p=VirtualAlloc(NULL,4*page,MEM_RESERVE,PAGE_READWRITE);
    DWORD err;
    check("Reserve uncommitted private allocation",p!=NULL);if(!p)return;
    check("Commit only middle two pages",VirtualAlloc((void*)(p+page),2*page,MEM_COMMIT,PAGE_READWRITE)==(void*)(p+page));
    p[page]=0x23;p[2*page]=0x45;
    err=discard((void*)(p+page),3*page);
    check("Uncommitted tail rejects discard atomically",err!=0&&resident((void*)(p+page))&&p[page]==0x23&&p[2*page]==0x45);
    err=discard((void*)(p+page),2*page);
    check("Explicitly committed partial reservation discards",err==0&&!resident((void*)(p+page))&&!resident((void*)(p+2*page)));
    check("Partial commitment survives discard",rwcommitted((void*)(p+page),(void*)p)&&rwcommitted((void*)(p+2*page),(void*)p));
    p[page]=0x65;
    check("Refault explicit committed page",p[page]==0x65&&resident((void*)(p+page)));
    check("Release partial reservation",VirtualFree((void*)p,0,MEM_RELEASE));
}
static void untouched_tests(void){
    volatile BYTE *p=VirtualAlloc(NULL,4*page,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    check("Allocate untouched committed region",p!=NULL);if(!p)return;
    check("Untouched committed page stays nonresident",!resident((void*)p)&&discard((void*)p,page)==0&&!resident((void*)p));
    p[page]=0x88;
    check("Mixed resident/untouched discard succeeds",discard((void*)p,2*page)==0&&!resident((void*)p)&&!resident((void*)(p+page)));
    VirtualFree((void*)p,0,MEM_RELEASE);
}
static void mapped_tests(void){
    HANDLE map=CreateFileMappingA(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,(DWORD)page,NULL);
    volatile BYTE *p=map?MapViewOfFile(map,FILE_MAP_WRITE,0,0,page):NULL;
    check("Map shared memory view",p!=NULL);
    if(p){p[0]=0x42;check("Mapped view rejected and content unchanged",discard((void*)p,page)!=0&&p[0]==0x42);UnmapViewOfFile((void*)p);}
    if(map)CloseHandle(map);
}
static void boundary_tests(void){
    SIZE_T bytes=6*1024*1024;
    volatile BYTE *p=VirtualAlloc(NULL,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    SIZE_T i;BOOL ok=TRUE;
    check("Allocate range spanning multiple page tables",p!=NULL);if(!p)return;
    for(i=0;i<bytes;i+=page)p[i]=0x6b;
    check("Discard across paging-table boundaries",discard((void*)p,bytes)==0);
    for(i=0;i<bytes;i+=page)if(resident((void*)(p+i))){ok=FALSE;break;}
    check("All discarded pages are nonresident",ok);
    for(i=0;i<bytes;i+=page)p[i]=0x96;
    check("Refault across page tables and release",p[0]==0x96&&p[bytes-page]==0x96&&VirtualFree((void*)p,0,MEM_RELEASE));
}
int main(int argc,char **argv){
    HMODULE k=GetModuleHandleA("kernel32.dll"),nt=GetModuleHandleA("ntdll.dll");
    SYSTEM_INFO info;ntdiscard_fn native,zw;
    report=fopen(argc>1?argv[1]:"A:\\PHX3E.TXT","w");if(!report)return 2;
    line("PHOENIX PHASE 3E (process %u-bit)\n",(unsigned)(sizeof(void*)*8));
    GetSystemInfo(&info);page=info.dwPageSize;
    discard=(discard_fn)(void*)GetProcAddress(k,"DiscardVirtualMemory");
    ws=(ws_fn)(void*)GetProcAddress(k,"K32QueryWorkingSetEx");
    native=(ntdiscard_fn)(void*)GetProcAddress(nt,"NtDiscardVirtualMemory");
    zw=(ntdiscard_fn)(void*)GetProcAddress(nt,"ZwDiscardVirtualMemory");
    check("DiscardVirtualMemory export",discard!=NULL);
    check("Native Nt/Zw discard exports",native!=NULL&&zw!=NULL);
    check("Working set query export",ws!=NULL);
    if(discard&&ws&&native&&zw){
        memory_tests(native,zw);reserve_tests();untouched_tests();mapped_tests();boundary_tests();
    }
    line("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:0;
}

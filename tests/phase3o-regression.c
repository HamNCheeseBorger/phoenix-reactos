/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native AMD64 elapsed-clock interpolation and real object identity. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
typedef VOID (WINAPI *CLOCK)(PULONGLONG);
typedef BOOL (WINAPI *COMPARE)(HANDLE,HANDLE);
typedef LONG (NTAPI *NCLOCK)(PULONGLONG,ULONG);
typedef LONG (NTAPI *NCOMPARE)(HANDLE,HANDLE);
typedef LONG (NTAPI *QUERYOBJ)(HANDLE,ULONG,PVOID,ULONG,PULONG);
#define NT_AV ((LONG)0xc0000005)
#define NT_INVALID_HANDLE ((LONG)0xc0000008)
#define NT_INVALID_PARAMETER ((LONG)0xc000000d)
#define NT_DIFFERENT ((LONG)0xc00001ac)
static FILE *out;
static unsigned pass,fail;
static COMPARE cmp;
#define CHECK(label,expr) do { int ok=!!(expr); fprintf(out,"%s %s\n",ok?"PASS":"FAIL",label); if(ok)++pass;else++fail;fflush(out); } while(0)
static ULONGLONG sample(CLOCK f)
{
    ULONGLONG n=0;f(&n);return n;
}
/* In the pinned ReactOS AMD64 KUSER_SHARED_DATA, InterruptTime is a
 * KSYSTEM_TIME at offset 8. Read its published coarse value independently. */
static ULONGLONG coarse(void)
{
    volatile const ULONG *t=(volatile const ULONG *)(ULONG_PTR)0x7ffe0008;
    ULONG hi,lo;
    do {hi=t[1];lo=t[0];} while(hi!=t[2]);
    return ((ULONGLONG)hi<<32)|lo;
}
static void clocks(CLOCK f,CLOCK u,NCLOCK native,NCLOCK zw)
{
    ULONGLONG c0,c1,p,p0,p1,previous=0,uprev=0,uv,raw=0;
    LONGLONG slept,qpc;
    LARGE_INTEGER a,b,freq;
    unsigned i,stable=0,advanced=0,back=0,uback=0,outside=0;
    LONG status;
    c0=coarse();p=sample(f);c1=coarse();
    CHECK("interrupt time near authoritative boot-relative counter",p>=c0&&p<=c1+1000000&&p>0);
    uv=sample(u);
    CHECK("unbiased active-state clock is positive and near interrupt time",uv>0&&uv>=p&&uv-p<1000000);
    CHECK("native biased query writes actual time",native(&raw,0)==0&&raw>=coarse()-1000000&&raw<=coarse()+1000000);
    CHECK("native Zw alias queries unbiased clock",zw(&raw,1)==0&&raw>0&&raw<=coarse()+1000000);
    raw=0x1234567812345678ULL;
    CHECK("native invalid mode rejects before writing",native(&raw,2)==NT_INVALID_PARAMETER&&raw==0x1234567812345678ULL);
    CHECK("native null output rejected",native(NULL,0)==NT_AV);
    CHECK("native high/kernel-range output rejected",native((PULONGLONG)(ULONG_PTR)-1,1)==NT_AV);
    {
        PULONGLONG inaccessible=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
        CHECK("allocate inaccessible output page",inaccessible!=NULL);
        if(inaccessible){
            status=native(inaccessible,0);CHECK("native inaccessible output fails",status==NT_AV);
            VirtualFree(inaccessible,0,MEM_RELEASE);
        }
        PULONGLONG readonly=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READONLY);
        CHECK("allocate read-only output page",readonly!=NULL);
        if(readonly){
            status=native(readonly,1);CHECK("native read-only output fails",status==NT_AV);
            VirtualFree(readonly,0,MEM_RELEASE);
        }
    }
    for(i=0;i<20000;i++){
        c0=coarse();p0=sample(f);p1=sample(f);uv=sample(u);c1=coarse();
        if(c0==c1){stable++;if(p1>p0)advanced++;}
        if(p0<previous||p1<p0)back++;
        if(uv<uprev)uback++;
        if(p0<c0||p1>c1+1000000||uv>c1+1000000)outside++;
        previous=p1;uprev=uv;
    }
    fprintf(out,"INFO same-tick=%u advanced=%u backward=%u unbiased-backward=%u outside=%u\n",stable,advanced,back,uback,outside);
    CHECK("precise interrupt time actually advances inside a coarse tick",stable>100&&advanced>100);
    CHECK("precise interrupt clock monotonic in tight loop",back==0);
    CHECK("unbiased active-state clock monotonic in tight loop",uback==0);
    CHECK("interpolation remains bounded near actual coarse clock",outside==0);
    CHECK("QPC backed by a calibrated frequency",QueryPerformanceFrequency(&freq)&&freq.QuadPart>0);
    if(freq.QuadPart>0){
        QueryPerformanceCounter(&a);p0=sample(f);Sleep(250);p1=sample(f);QueryPerformanceCounter(&b);
        qpc=(b.QuadPart-a.QuadPart)*10000000LL/freq.QuadPart;slept=p1-p0;
        fprintf(out,"INFO elapsed wait interrupt=%lld QPC=%lld 100ns\n",slept,qpc);
        CHECK("interrupt elapsed matches QPC over ordinary wait",slept>1500000&&slept<15000000&&llabs(slept-qpc)<600000);
        QueryPerformanceCounter(&a);p0=sample(u);Sleep(100);p1=sample(u);QueryPerformanceCounter(&b);
        qpc=(b.QuadPart-a.QuadPart)*10000000LL/freq.QuadPart;slept=p1-p0;
        CHECK("unbiased clock advances during ordinary thread sleep",slept>500000&&llabs(slept-qpc)<600000);
    }
}
typedef struct {HANDLE a,b,c; BOOL ok;} WORK;
static DWORD WINAPI worker(LPVOID arg)
{
    WORK *w=arg;unsigned i;w->ok=TRUE;
    for(i=0;i<1000;i++)if(!cmp(w->a,w->b)||cmp(w->a,w->c)){w->ok=FALSE;break;}
    return 0;
}
typedef union { struct {ULONG attr,access,handles,pointers;} counts; ULONGLONG align; BYTE bytes[56];} BASIC;
static BOOL querybasic(QUERYOBJ q,HANDLE h,BASIC *b)
{
    ULONG got=0;ZeroMemory(b,sizeof(*b));return q&&q(h,0,b,sizeof(*b),&got)>=0;
}
static void handles(NCOMPARE n,NCOMPARE z,QUERYOBJ q)
{
    HANDLE proc=GetCurrentProcess(),thread=GetCurrentThread(),a=0,b=0,c=0,zero=0,named=0,dp=0,dt=0,closed=0;
    HANDLE file1=INVALID_HANDLE_VALUE,file2=INVALID_HANDLE_VALUE,filedup=0,t[2]={0};DWORD i;
    BASIC before,after;
    WORK w[2];
    CHECK("process pseudohandle equals itself",cmp(proc,proc));
    CHECK("thread pseudohandle equals itself",cmp(thread,thread));
    SetLastError(1234);
    CHECK("process and thread are distinct; valid negative preserves last error",!cmp(proc,thread)&&GetLastError()==1234);
    CHECK("native distinct-object status",n(proc,thread)==NT_DIFFERENT);
    CHECK("native same-object status",n(proc,proc)==0&&z(thread,thread)==0);
    CHECK("native null first handle invalid",n(NULL,proc)==NT_INVALID_HANDLE);
    CHECK("native null second handle invalid",n(proc,NULL)==NT_INVALID_HANDLE);
    CHECK("native equal invalid handles rejected",n(NULL,NULL)==NT_INVALID_HANDLE);
    CHECK("user-mode kernel-handle-like value rejected",n((HANDLE)(LONG_PTR)-128,proc)==NT_INVALID_HANDLE);
    SetLastError(0);CHECK("Win32 invalid handle returns false and error",!cmp(NULL,proc)&&GetLastError()==ERROR_INVALID_HANDLE);
    a=CreateEventW(NULL,TRUE,FALSE,L"Local\\Phoenix3OIdentityEvent");
    c=CreateEventW(NULL,TRUE,FALSE,NULL);
    CHECK("two independently created event objects",a&&c);
    if(!a||!c)goto cleanup;
    CHECK("duplicate event handle",DuplicateHandle(proc,a,proc,&b,0,FALSE,DUPLICATE_SAME_ACCESS)&&b&&b!=a);
    CHECK("duplicate without requested access",DuplicateHandle(proc,a,proc,&zero,0,FALSE,0)&&zero&&zero!=a);
    named=OpenEventW(EVENT_MODIFY_STATE,FALSE,L"Local\\Phoenix3OIdentityEvent");
    CHECK("reopen named event with different granted access",named!=NULL);
    CHECK("same event numeric handle",cmp(a,a));
    CHECK("duplicate event same kernel identity",b&&cmp(a,b)&&cmp(b,a));
    CHECK("zero-access handle same kernel identity",zero&&cmp(a,zero));
    CHECK("zero-access duplicate really has zero granted access",zero&&querybasic(q,zero,&before)&&before.counts.access==0);
    CHECK("named event reopened same kernel identity",named&&cmp(a,named));
    CHECK("separately created event differs",!cmp(a,c)&&!cmp(c,a));
    CHECK("different object types differ",!cmp(a,proc));
    CHECK("compare neither signals nor consumes event",WaitForSingleObject(a,0)==WAIT_TIMEOUT);
    {
        BOOL good=DuplicateHandle(proc,proc,proc,&dp,0,FALSE,0);
        CHECK("duplicate process pseudohandle into zero-access real handle",good&&dp&&dp!=proc);
        CHECK("process pseudo and real handle identical object",good&&cmp(proc,dp)&&cmp(dp,proc));
        good=DuplicateHandle(proc,thread,proc,&dt,0,FALSE,0);
        CHECK("duplicate thread pseudohandle into zero-access real handle",good&&dt&&dt!=thread);
        CHECK("thread pseudo and real handle identical object",good&&cmp(thread,dt)&&cmp(dt,thread));
        CHECK("real process and thread handles distinct",dp&&dt&&!cmp(dp,dt));
    }
    if(b){
        BOOL captured=querybasic(q,a,&before);
        CHECK("query actual handle and pointer counts",captured);
        if(captured){
            BOOL all=TRUE;
            for(i=0;i<1000;i++)if(!cmp(a,b)||cmp(a,c)||n(a,NULL)!=NT_INVALID_HANDLE){all=FALSE;break;}
            CHECK("repeat native comparisons including second-lookup failure",all);
            CHECK("no object reference or handle leaks over repeated comparisons",
               querybasic(q,a,&after)&&before.counts.handles==after.counts.handles&&before.counts.pointers==after.counts.pointers);
        }
        for(i=0;i<2;i++){w[i].a=a;w[i].b=b;w[i].c=c;w[i].ok=FALSE;t[i]=CreateThread(NULL,0,worker,&w[i],0,NULL);}
        CHECK("two concurrent comparison threads created",t[0]&&t[1]);
        if(t[0]&&t[1]){
            BOOL good=TRUE;
            for(i=0;i<200;i++){
                HANDLE temporary=0;
                if(!DuplicateHandle(proc,a,proc,&temporary,0,FALSE,DUPLICATE_SAME_ACCESS)||!cmp(temporary,b)){good=FALSE;if(temporary)CloseHandle(temporary);break;}
                CloseHandle(temporary);
            }
            CHECK("independent duplicate/compare/close while other threads compare",good);
            CHECK("concurrent stable-handle identity preserved",WaitForMultipleObjects(2,t,TRUE,10000)==WAIT_OBJECT_0&&w[0].ok&&w[1].ok);
        }
        for(i=0;i<2;i++)if(t[i]){WaitForSingleObject(t[i],10000);CloseHandle(t[i]);}
    }
    file1=CreateFileW(L"A:\\PHX3O.DAT",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    file2=CreateFileW(L"A:\\PHX3O.DAT",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK("two independent opens of same path",file1!=INVALID_HANDLE_VALUE&&file2!=INVALID_HANDLE_VALUE);
    if(file1!=INVALID_HANDLE_VALUE&&file2!=INVALID_HANDLE_VALUE){
        CHECK("separate opens are distinct file objects",!cmp(file1,file2));
        CHECK("duplicate file handle same file object",DuplicateHandle(proc,file1,proc,&filedup,0,FALSE,DUPLICATE_SAME_ACCESS)&&cmp(file1,filedup));
    }
    closed=CreateEventW(NULL,FALSE,FALSE,NULL);
    CHECK("create independent handle for close test",closed!=NULL);
    if(closed){
        CloseHandle(closed);
        CHECK("equal closed numeric values are not object identity",!cmp(closed,closed));
        CHECK("second closed handle yields native validation failure",n(a,closed)==NT_INVALID_HANDLE);
    }
    if(b){CloseHandle(a);a=0;CHECK("duplicated handle retains identity after original closes",named&&cmp(b,named));}
cleanup:
    if(filedup)CloseHandle(filedup);
    if(file1!=INVALID_HANDLE_VALUE)CloseHandle(file1);
    if(file2!=INVALID_HANDLE_VALUE)CloseHandle(file2);
    DeleteFileW(L"A:\\PHX3O.DAT");
    if(a)CloseHandle(a);
    if(b)CloseHandle(b);
    if(c)CloseHandle(c);
    if(zero)CloseHandle(zero);
    if(named)CloseHandle(named);
    if(dp)CloseHandle(dp);
    if(dt)CloseHandle(dt);
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleW(L"kernel32.dll"),nt=GetModuleHandleW(L"ntdll.dll"),r,h,other,mod;
    CLOCK clock,unbiased;NCLOCK nc,nz;NCOMPARE nh,nzh;QUERYOBJ q;
    out=fopen(argc>1?argv[1]:"A:\\PHX3O.TXT","w");if(!out)return 2;
    CHECK("native 64-bit process",sizeof(void*)==8);
    CHECK("set current directory to synthetic shadow",SetCurrentDirectoryW(L"A:\\shadow"));
    r=LoadLibraryW(L"API-MS-WIN-CORE-REALTIME-L1-1-1.DLL");
    h=LoadLibraryW(L"api-ms-win-core-handle-l1-1-0");
    CHECK("realtime alias resolves to already loaded kernel32",r&&r==k);
    CHECK("handle alias resolves to same kernel32",h&&h==k);
    CHECK("curated alias bypasses poison DLL",r&&h&&!GetProcAddress(r,"PoisonMarker")&&!GetProcAddress(h,"PoisonMarker"));
    CHECK("unmapped adjacent realtime contract not guessed",!(other=LoadLibraryW(L"api-ms-win-core-realtime-l9-9-9.dll")));if(other)FreeLibrary(other);
    SetCurrentDirectoryW(L"A:\\");
    clock=(CLOCK)GetProcAddress(r,"QueryInterruptTimePrecise");unbiased=(CLOCK)GetProcAddress(r,"QueryUnbiasedInterruptTimePrecise");
    cmp=(COMPARE)GetProcAddress(h,"CompareObjectHandles");
    nc=(NCLOCK)GetProcAddress(nt,"NtPhoenixQueryInterruptTimePrecise");nz=(NCLOCK)GetProcAddress(nt,"ZwPhoenixQueryInterruptTimePrecise");
    nh=(NCOMPARE)GetProcAddress(nt,"NtPhoenixCompareObjectHandles");nzh=(NCOMPARE)GetProcAddress(nt,"ZwPhoenixCompareObjectHandles");
    q=(QUERYOBJ)GetProcAddress(nt,"NtQueryObject");
    CHECK("all real Win32 exports",clock&&unbiased&&cmp);
    CHECK("all native transport exports",nc&&nz&&nh&&nzh);
    if(clock&&unbiased&&nc&&nz)clocks(clock,unbiased,nc,nz);else CHECK("clock suite prerequisites",FALSE);
    if(cmp&&nh&&nzh)handles(nh,nzh,q);else CHECK("handle suite prerequisites",FALSE);
    mod=LoadLibraryW(L"A:\\PHXSTAT.DLL");CHECK("static imports from both exact API sets",mod!=NULL);
    if(mod){BOOL(WINAPI *run)(void)=(void*)GetProcAddress(mod,"RunStatic");CHECK("static imports execute actual clock and comparison",run&&run());FreeLibrary(mod);}
    mod=LoadLibraryW(L"A:\\PHXFW.DLL");CHECK("forwarded fixture loads",mod!=NULL);
    if(mod){
        CLOCK fc=(CLOCK)GetProcAddress(mod,"ForwardTime");COMPARE fh=(COMPARE)GetProcAddress(mod,"ForwardCompare");
        CHECK("forward through realtime contract",fc&&sample(fc)>0&&fc==clock);
        CHECK("forward through handle contract",fh&&fh(GetCurrentThread(),GetCurrentThread())&&fh==cmp);
        FreeLibrary(mod);
    }
    if(h)FreeLibrary(h);
    if(r)FreeLibrary(r);
    fprintf(out,"SUMMARY pass=%u fail=%u\nCOMPLETE\n",pass,fail);fclose(out);return fail?1:0;
}

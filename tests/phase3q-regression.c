/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native AMD64 logical DPI and process registration; disposable guest only. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef HRESULT (WINAPI *MON)(HMONITOR,int,UINT*,UINT*);
typedef HRESULT (WINAPI *SCALE)(HMONITOR,int*);
typedef HRESULT (WINAPI *SET)(int);
typedef HRESULT (WINAPI *QUERY)(HANDLE,int*);
typedef UINT (WINAPI *SYS)(void);
typedef UINT (WINAPI *WND)(HWND);
typedef BOOL (WINAPI *LEGACY)(void);
typedef BOOL (WINAPI *CTX)(HANDLE);
typedef BOOL (WINAPI *INTERNALSET)(int);
static MON mon;static SCALE scale;static SET set;static QUERY query;
static SYS sys;static WND wnd;static LEGACY legset,legquery;static CTX ctx;
static INTERNALSET internalset;
static FILE *out;static unsigned pass,fail;
#define CHECK(label,expr) do { int check_ok=!!(expr);fprintf(out,"%s %s\n",check_ok?"PASS":"FAIL",label);if(check_ok)++pass;else ++fail;fflush(out); } while(0)
#define HR(e) HRESULT_FROM_WIN32(e)
#define FP(mod,typ,name) ((typ)(void*)GetProcAddress(mod,name))
static BOOL load_functions(HMODULE sh,HMODULE u)
{
    mon=FP(sh,MON,"GetDpiForMonitor");scale=FP(sh,SCALE,"GetScaleFactorForMonitor");
    set=FP(sh,SET,"SetProcessDpiAwareness");query=FP(sh,QUERY,"GetProcessDpiAwareness");
    sys=FP(u,SYS,"GetDpiForSystem");wnd=FP(u,WND,"GetDpiForWindow");
    legset=FP(u,LEGACY,"SetProcessDPIAware");legquery=FP(u,LEGACY,"IsProcessDPIAware");
    ctx=FP(u,CTX,"SetProcessDpiAwarenessContext");internalset=FP(u,INTERNALSET,"SetProcessDpiAwarenessInternal");
    return mon&&scale&&set&&query&&sys&&wnd&&legset&&legquery&&ctx&&internalset;
}
static HWND own_window(void)
{
    return CreateWindowExW(0,L"STATIC",L"Phoenix DPI regression",WS_POPUP,0,0,32,32,NULL,NULL,GetModuleHandleW(NULL),NULL);
}
static int child(const char *mode)
{
    HWND w;int aware=-1;HMODULE u=GetModuleHandleW(L"user32.dll"),sh=LoadLibraryW(L"shcore.dll"),shim;
    SYS shim_sys;WND shim_wnd;
    if(!load_functions(sh,u)||query(NULL,&aware)!=S_OK||aware!=1||!legquery())return 10;
    if(!strcmp(mode,"late")){
        w=own_window();if(!w||!DestroyWindow(w))return 11;
        if(set(1)!=E_ACCESSDENIED)return 12;
        SetLastError(0);if(legset()||GetLastError()!=ERROR_ACCESS_DENIED)return 13;
        return 0;
    }
    if(!strcmp(mode,"legacy")){
        if(!legset())return 14;
        return set(1)==E_ACCESSDENIED?0:15;
    }
    if(!strcmp(mode,"context")){
        if(!ctx((HANDLE)(LONG_PTR)-2))return 16;
        return set(1)==E_ACCESSDENIED?0:17;
    }
    if(!strcmp(mode,"shim")){
        shim=LoadLibraryW(L"user32_vista.dll");if(!shim)return 18;
        shim_sys=FP(shim,SYS,"GetDpiForSystem");shim_wnd=FP(shim,WND,"GetDpiForWindow");
        if(!shim_sys||!shim_wnd||shim_sys()!=sys())return 19;
        w=own_window();if(!w||shim_wnd(w)!=wnd(w)||!DestroyWindow(w))return 20;
        return 0;
    }
    if(!strcmp(mode,"fresh")){
        if(set(1)!=S_OK||set(1)!=E_ACCESSDENIED)return 21;
        return 0;
    }
    return 22;
}
static void child_check(const char *mode,BOOL rights)
{
    STARTUPINFOA si;PROCESS_INFORMATION pi;char arg[128];DWORD code=999,wait;
    HANDLE restricted;int a=-2;BOOL ok;
    ZeroMemory(&si,sizeof(si));si.cb=sizeof(si);ZeroMemory(&pi,sizeof(pi));
    snprintf(arg,sizeof(arg),"A:\\PHX3Q.EXE child %s",mode);
    ok=CreateProcessA(NULL,arg,NULL,NULL,FALSE,CREATE_SUSPENDED,NULL,NULL,&si,&pi);
    fprintf(out,"INFO child mode=%s create=%d\n",mode,ok);
    CHECK("child process created independently",ok);
    if(!ok)return;
    if(rights){
        CHECK("query real process handle with access",query(pi.hProcess,&a)==S_OK&&a==1);
        restricted=OpenProcess(SYNCHRONIZE,FALSE,pi.dwProcessId);
        CHECK("restricted process handle opened",restricted!=NULL);
        if(restricted){a=-7;CHECK("restricted process handle denied and output unchanged",query(restricted,&a)==E_ACCESSDENIED&&a==-7);CloseHandle(restricted);}
    }
    CHECK("resume child",ResumeThread(pi.hThread)!=(DWORD)-1);
    wait=WaitForSingleObject(pi.hProcess,20000);
    CHECK("child completed",wait==WAIT_OBJECT_0);
    if(wait!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,99);WaitForSingleObject(pi.hProcess,5000);}
    GetExitCodeProcess(pi.hProcess,&code);fprintf(out,"INFO child mode=%s exit=%lu\n",mode,(unsigned long)code);
    CHECK("child mode contract verified",code==0);
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
}
static HANDLE gate;
static volatile LONG wins,denials,unexpected;
static DWORD WINAPI racer(void *unused)
{
    HRESULT hr;(void)unused;
    if(WaitForSingleObject(gate,10000)!=WAIT_OBJECT_0){InterlockedIncrement(&unexpected);return 1;}
    hr=set(1);
    if(hr==S_OK)InterlockedIncrement(&wins);
    else if(hr==E_ACCESSDENIED)InterlockedIncrement(&denials);
    else InterlockedIncrement(&unexpected);
    return 0;
}
static int expected_factor(UINT x)
{
    static const int factors[]={100,120,125,140,150,160,175,180,200,225,250,300,350,400,450,500};
    unsigned i;int result=100,best=2147483647;
    for(i=0;i<sizeof(factors)/sizeof(factors[0]);++i){
        int n=abs((int)x*100-factors[i]*96);
        if(n<best){best=n;result=factors[i];}
    }
    return result;
}
int main(int argc,char **argv)
{
    HMODULE sh,u,alias,other,stat,fw;
    HMONITOR h;HDC dc,mdc;MONITORINFOEXW mi;POINT pt={0,0};
    UINT x=0,y=0,gx=0,gy=0,mx=0,my=0;int a=-1,factor=0,expected=0;
    HANDLE ev,threads[8];DWORD i,n=0,old;SYSTEM_INFO si;BYTE *pages;
    HWND w;HRESULT hr;
    if(argc>2&&!strcmp(argv[1],"child"))return child(argv[2]);
    out=fopen(argc>1?argv[1]:"A:\\PHX3Q.TXT","w");if(!out)return 2;
    CHECK("native AMD64 process",sizeof(void*)==8);
    CHECK("set current directory to poison shadow",SetCurrentDirectoryW(L"A:\\shadow"));
    alias=LoadLibraryW(L"API-MS-WIN-SHCORE-SCALING-L1-1-1.DLL");sh=LoadLibraryW(L"shcore.dll");
    CHECK("exact alias maps to real shcore",alias&&alias==sh);
    CHECK("alias bypasses poison",alias&&!GetProcAddress(alias,"PoisonMarker"));
    other=LoadLibraryW(L"api-ms-win-shcore-scaling-l1-1-9.dll");
    CHECK("unknown version not guessed",!other);if(other)FreeLibrary(other);
    SetCurrentDirectoryW(L"A:\\");
    u=GetModuleHandleW(L"user32.dll");
    CHECK("all DPI entry points resolve",load_functions(sh,u));
    if(!mon||!scale||!set||!query||!sys||!wnd||!legset||!legquery||!ctx||!internalset)goto done;
    CHECK("initial native coordinate model is system aware",query(NULL,&a)==S_OK&&a==1&&legquery());
    a=-1;CHECK("pseudo process handle works",query(GetCurrentProcess(),&a)==S_OK&&a==1);
    a=-1;CHECK("invalid handle rejected without output change",FAILED(query((HANDLE)(LONG_PTR)0x7ffffffc,&a))&&a==-1);
    ev=CreateEventW(NULL,FALSE,FALSE,NULL);
    CHECK("wrong object handle rejected",ev&&FAILED(query(ev,&a))&&a==-1);if(ev)CloseHandle(ev);
    CHECK("null awareness output rejected",query(NULL,NULL)==E_INVALIDARG);
    CHECK("invalid awareness enum rejected",set(77)==E_INVALIDARG);
    CHECK("negative awareness enum rejected",set(-1)==E_INVALIDARG);
    CHECK("unaware explicitly unsupported",set(0)==HR(ERROR_NOT_SUPPORTED));
    CHECK("per-monitor awareness explicitly unsupported",set(2)==HR(ERROR_NOT_SUPPORTED));
    SetLastError(0);CHECK("invalid context rejected",!ctx((HANDLE)(LONG_PTR)-99)&&GetLastError()==ERROR_INVALID_PARAMETER);
    SetLastError(0);CHECK("per-monitor v2 context explicitly unsupported",!ctx((HANDLE)(LONG_PTR)-4)&&GetLastError()==ERROR_NOT_SUPPORTED);
    SetLastError(0);CHECK("internal unaware explicitly unsupported",!internalset(0)&&GetLastError()==ERROR_NOT_SUPPORTED);
    dc=GetDC(NULL);CHECK("real screen DC",dc!=NULL);
    if(dc){gx=GetDeviceCaps(dc,LOGPIXELSX);gy=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(NULL,dc);}
    CHECK("screen GDI logical DPI nonzero",gx&&gy);
    CHECK("system DPI matches native screen GDI",sys()==gx&&gx);
    h=MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY);CHECK("primary monitor exists",h!=NULL);
    ZeroMemory(&mi,sizeof(mi));mi.cbSize=sizeof(mi);
    CHECK("native monitor info valid",h&&GetMonitorInfoW(h,(MONITORINFO*)&mi)&&(mi.dwFlags&MONITORINFOF_PRIMARY));
    mdc=CreateDCW(L"DISPLAY",mi.szDevice,NULL,NULL);CHECK("real monitor DC",mdc!=NULL);
    if(mdc){mx=GetDeviceCaps(mdc,LOGPIXELSX);my=GetDeviceCaps(mdc,LOGPIXELSY);DeleteDC(mdc);}
    CHECK("monitor DC logical DPI nonzero",mx&&my);
    expected=expected_factor(mx);
    CHECK("effective monitor DPI equals screen logical DPI",mon(h,0,&x,&y)==S_OK&&x==gx&&y==gy);
    CHECK("monitor scale matches actual logical DPI",scale(h,&factor)==S_OK&&factor==expected&&mx);
    fprintf(out,"INFO screen=%u,%u monitor=%u,%u scale=%d\n",gx,gy,mx,my,factor);
    x=111;y=222;CHECK("invalid monitor does not write outputs",FAILED(mon((HMONITOR)(LONG_PTR)1,0,&x,&y))&&x==111&&y==222);
    CHECK("null monitor rejected",FAILED(mon(NULL,0,&x,&y))&&x==111&&y==222);
    CHECK("angular DPI explicitly unsupported",mon(h,1,&x,&y)==HR(ERROR_NOT_SUPPORTED)&&x==111&&y==222);
    CHECK("raw DPI explicitly unsupported",mon(h,2,&x,&y)==HR(ERROR_NOT_SUPPORTED)&&x==111&&y==222);
    CHECK("invalid DPI type rejected",mon(h,3,&x,&y)==E_INVALIDARG&&x==111&&y==222);
    CHECK("null first output rejected",mon(h,0,NULL,&y)==E_INVALIDARG&&y==222);
    CHECK("null second output rejected",mon(h,0,&x,NULL)==E_INVALIDARG&&x==111);
    CHECK("overlapping output rejected",mon(h,0,&x,&x)==E_INVALIDARG&&x==111);
    factor=777;CHECK("invalid monitor scale rejected without write",FAILED(scale((HMONITOR)(LONG_PTR)1,&factor))&&factor==777);
    CHECK("null scale output rejected",scale(h,NULL)==E_INVALIDARG);
    GetSystemInfo(&si);
    pages=VirtualAlloc(NULL,2*si.dwPageSize,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    CHECK("allocate two pages",pages!=NULL);
    if(pages){
        CHECK("make second page noaccess",VirtualProtect(pages+si.dwPageSize,si.dwPageSize,PAGE_NOACCESS,&old));
        CHECK("noaccess awareness output rejected",query(NULL,(int*)(pages+si.dwPageSize))==E_INVALIDARG);
        CHECK("noaccess second DPI output leaves first unchanged",mon(h,0,&x,(UINT*)(pages+si.dwPageSize))==E_INVALIDARG&&x==111);
        CHECK("cross-page scale output rejected",scale(h,(int*)(pages+si.dwPageSize-2))==E_INVALIDARG);
        CHECK("cross-page monitor output rejected",mon(h,0,(UINT*)(pages+si.dwPageSize-2),&y)==E_INVALIDARG&&y==222);
        CHECK("make second page readonly",VirtualProtect(pages+si.dwPageSize,si.dwPageSize,PAGE_READONLY,&old));
        CHECK("readonly output rejected",scale(h,(int*)(pages+si.dwPageSize))==E_INVALIDARG);
        CHECK("free test pages",VirtualFree(pages,0,MEM_RELEASE));
    }
    stat=LoadLibraryW(L"A:\\PHXSTAT.DLL");CHECK("static contract fixture loads",stat!=NULL);
    if(stat){BOOL(WINAPI *f)(HMONITOR,UINT,UINT,int)=(void*)GetProcAddress(stat,"RunStatic");CHECK("static imports execute native DPI and unsupported mode",f&&f(h,gx,gy,expected));FreeLibrary(stat);}
    fw=LoadLibraryW(L"A:\\PHXFW.DLL");CHECK("forwarder fixture loads",fw!=NULL);
    if(fw){MON f=FP(fw,MON,"ForwardDpi");CHECK("forwarder reaches identical implementation",f&&f==mon&&f(h,0,&x,&y)==S_OK&&x==gx&&y==gy);FreeLibrary(fw);}
    gate=CreateEventW(NULL,TRUE,FALSE,NULL);CHECK("create registration race gate",gate!=NULL);
    if(gate){
        for(i=0;i<8;++i){HANDLE t=CreateThread(NULL,0,racer,NULL,0,NULL);if(t)threads[n++]=t;}
        CHECK("eight racing threads created",n==8);
        CHECK("release race gate",SetEvent(gate));
        CHECK("all racers completed",n&&WaitForMultipleObjects(n,threads,TRUE,20000)==WAIT_OBJECT_0);
        fprintf(out,"INFO race wins=%ld denied=%ld unexpected=%ld\n",wins,denials,unexpected);
        CHECK("exactly one registration wins",wins==1&&denials==7&&!unexpected);
        for(i=0;i<n;++i)CloseHandle(threads[i]);
        CloseHandle(gate);
    }
    CHECK("second setter denied",set(1)==E_ACCESSDENIED);
    SetLastError(0);CHECK("legacy setter shares registration state",!legset()&&GetLastError()==ERROR_ACCESS_DENIED);
    SetLastError(0);CHECK("context setter shares registration state",!ctx((HANDLE)(LONG_PTR)-2)&&GetLastError()==ERROR_ACCESS_DENIED);
    SetLastError(0);CHECK("invalid HWND returns zero",wnd((HWND)(LONG_PTR)1)==0&&GetLastError()==ERROR_INVALID_WINDOW_HANDLE);
    w=own_window();CHECK("real HWND created",w!=NULL);
    if(w){CHECK("window DPI equals native system",wnd(w)==gx);CHECK("real HWND destroyed",DestroyWindow(w));}
    child_check("fresh",TRUE);child_check("late",FALSE);child_check("legacy",FALSE);child_check("context",FALSE);child_check("shim",FALSE);
    hr=query(NULL,&a);CHECK("final awareness remains system native",hr==S_OK&&a==1&&legquery());
done:
    fprintf(out,"SUMMARY pass=%u fail=%u\nCOMPLETE\n",pass,fail);fclose(out);return fail?1:0;
}

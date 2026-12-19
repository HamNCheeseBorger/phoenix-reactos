/* SPDX-License-Identifier: GPL-2.0-or-later
 * Real native AMD64 imports: dynamic, static, forwarded, wait lifecycle. */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <winstring.h>
#include <roapi.h>
#include <stdio.h>
#include <wchar.h>
typedef BOOL (WINAPI *WAIT)(volatile VOID*,PVOID,SIZE_T,DWORD);
typedef VOID (WINAPI *WAKE)(PVOID);
typedef LONG (WINAPI *RTWAIT)(const volatile VOID*,PVOID,SIZE_T,PLARGE_INTEGER);
typedef HRESULT (WINAPI *CREATE)(PCWSTR,UINT32,HSTRING*);
typedef HRESULT (WINAPI *REF)(PCWSTR,UINT32,HSTRING_HEADER*,HSTRING*);
typedef PCWSTR (WINAPI *RAW)(HSTRING,UINT32*);
typedef HRESULT (WINAPI *DELSTRING)(HSTRING);
typedef HRESULT (WINAPI *INIT)(RO_INIT_TYPE);
typedef VOID (WINAPI *UNINIT)(void);
typedef HRESULT (WINAPI *FACTORY)(HSTRING,REFIID,void**);
typedef HRESULT (WINAPI *ACTIVATE)(HSTRING,IInspectable**);
static FILE *out;
static int pass,fail;
static WAIT waitaddr;
static WAKE wakeone,wakeall;
#define CHECK(label,expr) do { int ok=!!(expr); fprintf(out,"%s %s\n",ok?"PASS":"FAIL",label); if(ok)++pass;else++fail;fflush(out); } while(0)
static const WCHAR synch[]=L"api-ms-win-core-synch-l1-2-0.dll";
static const WCHAR strings[]=L"api-ms-win-core-winrt-string-l1-1-0.dll";
static const WCHAR runtime[]=L"api-ms-win-core-winrt-l1-1-0.dll";
static BOOL trusted(HMODULE h,PCWSTR name)
{
    WCHAR p[MAX_PATH],sys[MAX_PATH];
    if(!h||!GetModuleFileNameW(h,p,MAX_PATH)||!GetSystemDirectoryW(sys,MAX_PATH))return FALSE;
    wcscat(sys,L"\\");wcscat(sys,name);
    fprintf(out,"INFO host %ls\n",p);
    return !_wcsicmp(p,sys);
}
typedef struct {HANDLE ready; volatile DWORD *a; BOOL ok; DWORD error; } WORK;
static DWORD WINAPI worker(LPVOID arg)
{
    WORK *w=arg; DWORD same=0;
    SetEvent(w->ready);
    w->ok=waitaddr(w->a,&same,4,3000);
    w->error=GetLastError();
    return 0;
}
static void waits(void)
{
    ULONGLONG a=1,b=2;
    UINT sizes[]={1,2,4,8};
    unsigned i;
    DWORD start;
    volatile DWORD x=0,y=0;
    HANDLE t[3],ready[3];
    WORK w[3];
    HMODULE nativeModule=GetModuleHandleW(L"ntdll.dll"), shim=GetModuleHandleW(L"ntdll_vista.dll");
    WAKE nativeWake=(WAKE)GetProcAddress(nativeModule,"RtlWakeAddressSingle");
    CHECK("Vista shim and native wait share the same exported implementation",shim && GetProcAddress(shim,"RtlWaitOnAddress")==GetProcAddress(nativeModule,"RtlWaitOnAddress"));
    CHECK("Vista shim and native wakes share the same exported implementation",shim && GetProcAddress(shim,"RtlWakeAddressSingle")==GetProcAddress(nativeModule,"RtlWakeAddressSingle") && GetProcAddress(shim,"RtlWakeAddressAll")==GetProcAddress(nativeModule,"RtlWakeAddressAll"));
    for(i=0;i<4;i++){char label[80];sprintf(label,"mismatch immediate size %u",sizes[i]);CHECK(label,waitaddr(&a,&b,sizes[i],0));}
    b=a;SetLastError(0);
    CHECK("equal zero timeout",!waitaddr(&a,&b,8,0)&&GetLastError()==ERROR_TIMEOUT);
    start=GetTickCount();
    CHECK("equal finite timeout",!waitaddr(&a,&b,8,100)&&GetLastError()==ERROR_TIMEOUT);
    CHECK("finite timeout actually waited",GetTickCount()-start>=70);
    CHECK("invalid size zero",!waitaddr(&a,&b,0,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("invalid size three",!waitaddr(&a,&b,3,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("invalid size sixteen",!waitaddr(&a,&b,16,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("invalid native-size high bits",!waitaddr(&a,&b,((SIZE_T)1<<32)|4,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("null address",!waitaddr(NULL,&b,4,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("null comparison",!waitaddr(&a,NULL,4,0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    CHECK("unreadable address",!waitaddr((void*)1,&b,4,0)&&GetLastError()==ERROR_NOACCESS);
    CHECK("unreadable comparison",!waitaddr(&a,(void*)1,4,0)&&GetLastError()==ERROR_NOACCESS);
    wakeone((void*)&a);wakeall((void*)&a);
    CHECK("wake not credited to future wait",!waitaddr(&a,&b,8,0)&&GetLastError()==ERROR_TIMEOUT);
    b=2;SetLastError(1234);
    CHECK("successful mismatch preserves last error",waitaddr(&a,&b,8,0)&&GetLastError()==1234);
    for(i=0;i<3;i++){
        ready[i]=CreateEventW(NULL,TRUE,FALSE,NULL);
        w[i].ready=ready[i];w[i].a=i==2?&y:&x;w[i].ok=FALSE;w[i].error=0;
        t[i]=CreateThread(NULL,0,worker,&w[i],0,NULL);
    }
    CHECK("all waiters started",WaitForMultipleObjects(3,ready,TRUE,1000)==WAIT_OBJECT_0);
    Sleep(150);
    CHECK("all waiters initially blocked",WaitForMultipleObjects(3,t,FALSE,0)==WAIT_TIMEOUT);
    if(nativeWake)nativeWake((void*)&x);else wakeone((void*)&x);Sleep(150);
    CHECK("native single wake releases exactly one wrapper waiter",
       (WaitForSingleObject(t[0],0)==WAIT_OBJECT_0) != (WaitForSingleObject(t[1],0)==WAIT_OBJECT_0));
    CHECK("single wake leaves other address blocked",WaitForSingleObject(t[2],0)==WAIT_TIMEOUT);
    wakeall((void*)&x);
    CHECK("wake all releases remaining matching waiter",WaitForMultipleObjects(2,t,TRUE,1000)==WAIT_OBJECT_0&&w[0].ok&&w[1].ok);
    CHECK("wake all leaves other address blocked",WaitForSingleObject(t[2],0)==WAIT_TIMEOUT);
    wakeone((void*)&y);
    CHECK("other address independently wakes",WaitForSingleObject(t[2],1000)==WAIT_OBJECT_0&&w[2].ok);
    for(i=0;i<3;i++){WaitForSingleObject(t[i],4000);CloseHandle(t[i]);CloseHandle(ready[i]);}
    {
        BOOL reused=TRUE;
        for(i=0;i<20;i++){
            DWORD equal=0;
            if(waitaddr(&x,&equal,4,1)||GetLastError()!=ERROR_TIMEOUT)reused=FALSE;
            wakeall((void*)&x);
        }
        CHECK("repeated timeout cleanup and wake on empty queue",reused);
    }
    b=a;CHECK("slot cleanup after wakes",!waitaddr(&a,&b,8,0)&&GetLastError()==ERROR_TIMEOUT);
    {
        RTWAIT native=(RTWAIT)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlWaitOnAddress");
        LARGE_INTEGER zero;zero.QuadPart=0;
        CHECK("native exports",native && GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlWakeAddressSingle") && GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlWakeAddressAll"));
        if(native){
            CHECK("native timeout status",native(&a,&b,8,&zero)==0x102);
            b=0;CHECK("native mismatch success",native(&a,&b,8,NULL)==0);
        }
    }
}
int main(int argc,char **argv)
{
    HMODULE s,h,r,k,staticmod,forwardmod,alias;
    CREATE create;REF ref;RAW raw;DELSTRING del;INIT init;UNINIT uninit;FACTORY factory;ACTIVATE activate;
    HSTRING str=NULL;HSTRING_HEADER header;UINT32 n=0;
    WCHAR chars[]={L'a',0,L'b',L'z'}, refchars[]=L"ref";
    PCWSTR data;HRESULT hr;void *obj=NULL;
    GUID iid={0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
    DWORD a=1,b=2;
    out=fopen(argc>1?argv[1]:"A:\\PHX3N.TXT","w");
    if(!out)return 2;
    CHECK("set poison current directory",SetCurrentDirectoryW(L"A:\\shadow"));
    s=LoadLibraryW(synch);h=LoadLibraryW(strings);r=LoadLibraryW(runtime);
    k=GetModuleHandleW(L"kernel32.dll");
    CHECK("synch routes to trusted kernel32",trusted(s,L"kernel32.dll")&&s==k);
    CHECK("HSTRING routes to trusted combase",trusted(h,L"combase.dll"));
    CHECK("runtime and string contracts share host",r&&r==h);
    CHECK("poison contract and host not selected",s&&h&&r&&!GetProcAddress(s,"PoisonMarker")&&!GetProcAddress(h,"PoisonMarker"));
    CHECK("case-insensitive suffixless alias", (alias=LoadLibraryW(L"API-MS-WIN-CORE-SYNCH-L1-2-0"))!=NULL&&alias==s);
    if(alias)FreeLibrary(alias);
    CHECK("known contract module handle identity",GetModuleHandleW(strings)==h&&GetModuleHandleW(runtime)==r);
    CHECK("unknown exact contract not guessed",!LoadLibraryW(L"api-ms-win-core-synch-l9-9-9.dll"));
    SetCurrentDirectoryW(L"A:\\");
    if(!s||!h||!r)goto finish;
    waitaddr=(WAIT)GetProcAddress(s,"WaitOnAddress");wakeone=(WAKE)GetProcAddress(s,"WakeByAddressSingle");wakeall=(WAKE)GetProcAddress(s,"WakeByAddressAll");
    create=(CREATE)GetProcAddress(h,"WindowsCreateString");ref=(REF)GetProcAddress(h,"WindowsCreateStringReference");
    raw=(RAW)GetProcAddress(h,"WindowsGetStringRawBuffer");del=(DELSTRING)GetProcAddress(h,"WindowsDeleteString");
    init=(INIT)GetProcAddress(r,"RoInitialize");uninit=(UNINIT)GetProcAddress(r,"RoUninitialize");
    factory=(FACTORY)GetProcAddress(r,"RoGetActivationFactory");activate=(ACTIVATE)GetProcAddress(r,"RoActivateInstance");
    CHECK("all three wait exports",waitaddr&&wakeone&&wakeall);
    CHECK("all four HSTRING exports",create&&ref&&raw&&del);
    CHECK("all four Ro exports",init&&uninit&&factory&&activate);
    CHECK("missing export remains missing",!GetProcAddress(h,"PhoenixNonexistentExport"));
    if(waitaddr&&wakeone&&wakeall)waits();
    if(create&&ref&&raw&&del){
        CHECK("creates copied embedded-NUL string",create(chars,3,&str)==S_OK&&str);
        chars[0]=L'X';data=raw(str,&n);
        CHECK("copy independent of original, exact length and terminator",data&&n==3&&data[0]==L'a'&&!data[1]&&data[2]==L'b'&&!data[3]);
        CHECK("delete copied string",del(str)==S_OK);
        str=(HSTRING)1;CHECK("empty string canonical NULL",create(NULL,0,&str)==S_OK&&!str);
        CHECK("null output rejected",create(L"x",1,NULL)==E_INVALIDARG);
        CHECK("null nonempty source rejected",create(NULL,1,&str)==E_POINTER);
        CHECK("reference string",ref(refchars,3,&header,&str)==S_OK&&str);
        data=raw(str,&n);CHECK("reference uses caller storage",data==refchars&&n==3);
        CHECK("delete reference",del(str)==S_OK);
        CHECK("nonterminated reference rejected",ref(chars,3,&header,&str)==E_INVALIDARG);
    }
    if(init&&uninit&&factory&&activate&&create&&del){
        hr=init(RO_INIT_SINGLETHREADED);CHECK("initialize STA",hr==S_OK);
        if(SUCCEEDED(hr)){
            hr=init(RO_INIT_SINGLETHREADED);CHECK("repeat STA increments apartment",hr==S_FALSE);
            if(SUCCEEDED(hr))uninit();
            CHECK("incompatible apartment rejected",init(RO_INIT_MULTITHREADED)==RPC_E_CHANGED_MODE);
            if(SUCCEEDED(create(L"Phoenix.NoSuchClass.Phase3N",26,&str))){
                hr=factory(str,&iid,&obj);CHECK("missing activation factory fails",FAILED(hr)&&!obj);
                hr=activate(str,(IInspectable**)&obj);CHECK("missing runtime class fails",FAILED(hr)&&!obj);
                del(str);
            }else CHECK("create class identifier",FALSE);
            uninit();
        }
        hr=init(RO_INIT_MULTITHREADED);CHECK("MTA after balanced STA teardown",SUCCEEDED(hr));
        if(SUCCEEDED(hr))uninit();
    }
    staticmod=LoadLibraryW(L"A:\\PHXSTAT.DLL");
    CHECK("static DLL import through three contracts",staticmod!=NULL);
    if(staticmod){BOOL(WINAPI *run)(void)=(void*)GetProcAddress(staticmod,"RunStatic");CHECK("static imports execute genuine APIs",run&&run());FreeLibrary(staticmod);}
    forwardmod=LoadLibraryW(L"A:\\PHXFW.DLL");
    CHECK("forward fixture loads",forwardmod!=NULL);
    if(forwardmod){
        WAIT fw=(WAIT)GetProcAddress(forwardmod,"ForwardWait");
        CREATE fc=(CREATE)GetProcAddress(forwardmod,"ForwardString");
        CHECK("forward through synch contract",fw&&fw(&a,&b,4,0));
        CHECK("forward through HSTRING contract",fc&&del&&fc(L"forward",7,&str)==S_OK&&str);
        if(fc&&del&&str)del(str);
        FreeLibrary(forwardmod);
    }
    FreeLibrary(h);CHECK("second alias retains host reference",GetModuleHandleW(runtime)==r);
    FreeLibrary(r);FreeLibrary(s);
finish:
    fprintf(out,"SUMMARY pass=%d fail=%d\nCOMPLETE\n",pass,fail);fclose(out);
    return fail?1:0;
}

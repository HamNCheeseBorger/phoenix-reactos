/* Phoenix 3F: real native DLL fixtures and fail-closed restricted paths. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#ifndef LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR
#define LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR 0x100
#define LOAD_LIBRARY_SEARCH_APPLICATION_DIR 0x200
#define LOAD_LIBRARY_SEARCH_USER_DIRS 0x400
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x800
#define LOAD_LIBRARY_SEARCH_DEFAULT_DIRS 0x1000
#endif
typedef BOOL (WINAPI *setdefault_fn)(DWORD);
typedef PVOID (WINAPI *add_fn)(PCWSTR);
typedef BOOL (WINAPI *remove_fn)(PVOID);
typedef BOOL (WINAPI *setdir_fn)(PCWSTR);
typedef int (*marker_fn)(void);
typedef LONG NTSTATUS_;
typedef struct {USHORT Length,MaximumLength; PWSTR Buffer;} US;
typedef NTSTATUS_ (NTAPI *native_fn)(PWSTR,PULONG,US*,PVOID*);
static FILE *report;
static unsigned pass,fail,skip;
static setdefault_fn setdefault;
static add_fn adddir;
static remove_fn removedir;
static setdir_fn setdir;
static volatile LONG concurrent_fail;
static WCHAR user[MAX_PATH],user2[MAX_PATH],cwd[MAX_PATH],pathdir[MAX_PATH],plugin[MAX_PATH],app[MAX_PATH];
static void line(const char *fmt,...){
    char s[512];va_list a;va_start(a,fmt);vsnprintf(s,sizeof(s),fmt,a);va_end(a);
    fputs(s,stdout);fflush(stdout);fputs(s,report);fflush(report);
}
static void check(const char *name,BOOL ok){
    line("%-59s %s\n",name,ok?"PASS":"FAIL");if(ok)pass++;else fail++;
}
static void dirpath(WCHAR *out,const WCHAR *root,const WCHAR *dir){
    lstrcpyW(out,root);lstrcatW(out,dir);
}
static BOOL marker(HMODULE dll,const char *name,int expect){
    marker_fn fn=dll?(marker_fn)(void*)GetProcAddress(dll,name):NULL;
    return fn && fn()==expect;
}
static BOOL expect_load(const WCHAR *name,DWORD flags,const char *symbol,int expected){
    HMODULE dll=LoadLibraryExW(name,NULL,flags); BOOL ok=marker(dll,symbol,expected);
    if(!ok)line("  Load/marker failed (error=%lu, handle=%p)\n",GetLastError(),dll);
    if(dll)FreeLibrary(dll);
    return ok;
}
static BOOL expect_fail(const WCHAR *name,DWORD flags){
    HMODULE dll=LoadLibraryExW(name,NULL,flags); DWORD err=GetLastError();
    if(dll){line("  Unexpected library handle=%p\n",dll);FreeLibrary(dll);return FALSE;}
    line("  Rejected load LastError=%lu\n",err);
    return err!=ERROR_SUCCESS;
}
static BOOL native_fail(native_fn fn,WCHAR *name){
    HMODULE dll=NULL;US us;
    us.Buffer=name;us.Length=(USHORT)(lstrlenW(name)*sizeof(WCHAR));us.MaximumLength=us.Length+sizeof(WCHAR);
    LONG status=fn(NULL,NULL,&us,(PVOID*)&dll);
    line("  Native load status=%08lx\n",(ULONG)status);
    if(dll)FreeLibrary(dll);
    return status<0 && dll==NULL;
}
static DWORD WINAPI churn(LPVOID arg){
    unsigned i; (void)arg;
    for(i=0;i<36;i++){
        PVOID cookie=adddir(user);
        if(!cookie){InterlockedIncrement(&concurrent_fail);continue;}
        Sleep(0);
        if(!removedir(cookie))InterlockedIncrement(&concurrent_fail);
    }
    return 0;
}
static DWORD WINAPI load_loop(LPVOID arg){
    unsigned i;(void)arg;
    for(i=0;i<36;i++){
        HMODULE dll=LoadLibraryExW(L"PHXCONC.DLL",NULL,LOAD_LIBRARY_SEARCH_USER_DIRS);
        if(dll){if(!marker(dll,"Magic",888))InterlockedIncrement(&concurrent_fail);FreeLibrary(dll);}
        Sleep(0);
    }
    return 0;
}
int main(int argc,char **argv){
    HMODULE k=GetModuleHandleA("kernel32.dll"),nt=GetModuleHandleA("ntdll.dll"),h;
    PVOID c,c2; WCHAR exe[MAX_PATH],root[4],full[MAX_PATH]; DWORD len;
    native_fn native=(native_fn)(void*)GetProcAddress(nt,"LdrLoadDll");
    HANDLE threads[2];
    report=fopen(argc>1?argv[1]:"A:\\PHX3F.TXT","w");if(!report)return 2;
    line("PHOENIX PHASE 3F (process %u-bit)\n",(unsigned)(sizeof(void*)*8));
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    setdefault=(setdefault_fn)(void*)GetProcAddress(k,"SetDefaultDllDirectories");
    adddir=(add_fn)(void*)GetProcAddress(k,"AddDllDirectory");
    removedir=(remove_fn)(void*)GetProcAddress(k,"RemoveDllDirectory");
    setdir=(setdir_fn)(void*)GetProcAddress(k,"SetDllDirectoryW");
    check("SetDefaultDllDirectories exported",setdefault!=NULL);
    check("Add/RemoveDllDirectory exported",adddir!=NULL&&removedir!=NULL);
    check("SetDllDirectoryW and native LdrLoadDll available",setdir!=NULL&&native!=NULL);
    if(!setdefault||!adddir||!removedir||!setdir||!native)goto done;
    len=GetModuleFileNameW(NULL,exe,MAX_PATH);
    check("Fixture executable started from absolute FAT path",len>3&&exe[1]==L':'&&exe[2]==L'\\');
    if(len<3)goto done;
    root[0]=exe[0];root[1]=L':';root[2]=L'\\';root[3]=0;
    dirpath(app,root,L"APP");dirpath(cwd,root,L"CWD");dirpath(pathdir,root,L"PATH");
    dirpath(user,root,L"USER");dirpath(user2,root,L"USER2");dirpath(plugin,root,L"PLUG");
    check("Set distinct current directory",SetCurrentDirectoryW(cwd));
    check("Set controlled PATH",SetEnvironmentVariableW(L"PATH",pathdir));
    check("Legacy search loads CWD fixture before opt-in",expect_load(L"PHXCWD.DLL",0,"Magic",301));
    check("Legacy search loads PATH fixture before opt-in",expect_load(L"PHXPATH.DLL",0,"Magic",401));
    check("CWD fixture unloaded before restricted tests",GetModuleHandleW(L"PHXCWD.DLL")==NULL);
    check("PATH fixture unloaded before restricted tests",GetModuleHandleW(L"PHXPATH.DLL")==NULL);
    check("Reject zero process policy flags",!setdefault(0)&&GetLastError()==ERROR_INVALID_PARAMETER);
    check("Reject dependency-only process flag",!setdefault(LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR)&&GetLastError()==ERROR_INVALID_PARAMETER);
    check("Reject unknown process flag",!setdefault(0x80000000)&&GetLastError()==ERROR_INVALID_PARAMETER);
    check("Enable user-directory-only policy with no directories",setdefault(LOAD_LIBRARY_SEARCH_USER_DIRS));
    check("Empty restricted search cannot load CWD fixture",expect_fail(L"PHXCWD.DLL",0));
    check("Empty restricted search cannot load PATH fixture",expect_fail(L"PHXPATH.DLL",0));
    check("Empty explicit datafile search cannot use CWD",expect_fail(L"PHXCWD.DLL",LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_SEARCH_USER_DIRS));
    check("Native default load observes empty restricted policy",native_fail(native,L"PHXCWD.DLL"));
    check("Reject relative AddDllDirectory",adddir(L"USER")==NULL);
    check("Reject invalid/null directory cookie",!removedir(NULL));
    check("Reject DLL_LOAD_DIR with bare filename",expect_fail(L"PHXUSR.DLL",LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR));
    check("Reject altered-search with modern flags",expect_fail(L"PHXUSR.DLL",LOAD_WITH_ALTERED_SEARCH_PATH|LOAD_LIBRARY_SEARCH_USER_DIRS));
    c=adddir(user);check("Add absolute user directory",c!=NULL);
    if(c){
        check("Default USER_DIRS finds user fixture",expect_load(L"PHXUSR.DLL",0,"Magic",210));
        check("Explicit APP_DIR excludes USER_DIRS",expect_fail(L"PHXUSR.DLL",LOAD_LIBRARY_SEARCH_APPLICATION_DIR));
        check("Explicit SYSTEM32 excludes CWD/PATH fixture",expect_fail(L"PHXCWD.DLL",LOAD_LIBRARY_SEARCH_SYSTEM32));
        check("Restricted LoadLibraryA obeys policy",expect_fail(L"PHXCWD.DLL",0) && LoadLibraryA("PHXCWD.DLL")==NULL);
        h=LoadLibraryExW(L"PHXDATA.DLL",NULL,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_SEARCH_USER_DIRS);
        check("Restricted datafile resolves in user directory",h!=NULL);if(h)FreeLibrary(h);
        check("Set process DEFAULT_DIRS policy",setdefault(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
        check("App directory takes precedence over user/CWD/PATH",expect_load(L"PHXSEL.DLL",0,"Magic",100));
        check("Explicit USER_DIRS overrides default precedence",expect_load(L"PHXSEL.DLL",LOAD_LIBRARY_SEARCH_USER_DIRS,"Magic",200));
        check("Default policy still excludes CWD",expect_fail(L"PHXCWD.DLL",0));
        check("Default policy still excludes PATH",expect_fail(L"PHXPATH.DLL",0));
        check("Native default loader excludes PATH",native_fail(native,L"PHXPATH.DLL"));
        check("Ordinary dependent DLL loaded from user directory",expect_load(L"PHXPAR.DLL",0,"Entry",333));
        check("Static forwarded import resolves permitted target",expect_load(L"PHXFPAR.DLL",0,"Entry",555));
        h=LoadLibraryW(L"PHXFBAD.DLL");
        check("Load forwarder-only library",h!=NULL);
        if(h){
            check("Dynamic forwarder cannot load CWD-only target",GetProcAddress(h,"Magic")==NULL);
            FreeLibrary(h);
        }
        lstrcpyW(full,plugin);lstrcatW(full,L"\\PHXPAR2.DLL");
        check("Absolute DLL_LOAD_DIR allows local dependency",expect_load(full,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32,"Entry",666));
        lstrcpyW(full,plugin);lstrcatW(full,L"\\PHXFPAR2.DLL");
        check("Explicit DLL_LOAD_DIR flows through static forwarder",expect_load(full,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32,"Entry",777));
        check("Remove user directory",removedir(c));
        check("Removed cookie cannot be reused",!removedir(c));
        check("Removed directory no longer contributes to search",expect_fail(L"PHXDATA.DLL",LOAD_LIBRARY_SEARCH_USER_DIRS));
    }
    check("SetDllDirectory participates in modern USER_DIRS",setdir(user2));
    check("SetDllDirectory fixture selected",expect_load(L"PHXUSER2.DLL",LOAD_LIBRARY_SEARCH_USER_DIRS,"Magic",250));
    check("Clear SetDllDirectory",setdir(NULL));
    check("Clearing SetDllDirectory removes user token",expect_fail(L"PHXUSER2.DLL",LOAD_LIBRARY_SEARCH_USER_DIRS));
    c2=adddir(user2);check("Add second directory produces fresh cookie",c2!=NULL&&c2!=c);
    if(c2)check("Remove second directory",removedir(c2));
    check("Reject zero reset after policy enabled",!setdefault(0));
    check("Failed reset does not restore legacy search",expect_fail(L"PHXCWD.DLL",0));
    threads[0]=CreateThread(NULL,0,churn,NULL,0,NULL);
    threads[1]=CreateThread(NULL,0,load_loop,NULL,0,NULL);
    check("Create concurrent add/remove and load threads",threads[0]&&threads[1]);
    if(threads[0]&&threads[1]){
        DWORD wait=WaitForMultipleObjects(2,threads,TRUE,10000);
        check("Concurrent search snapshots finish without wrong marker",wait==WAIT_OBJECT_0&&concurrent_fail==0);
    }
    if(threads[0])CloseHandle(threads[0]);if(threads[1])CloseHandle(threads[1]);
done:
    line("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:0;
}

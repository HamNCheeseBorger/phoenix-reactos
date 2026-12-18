/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native AMD64, dynamic API resolution. Crashes only isolated child processes. */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <reactos/phoenix_wer.h>
typedef HRESULT (WINAPI *WER)(PCWSTR,PVOID);
static WER reg, unreg;
static FILE *out;
static int pass, fail;
static const WCHAR path[] = L"A:\\PHXWER.DLL";
#define CTX(n) ((PVOID)(ULONG_PTR)(n))
#define CHECK(label,expr) do { int ok=!!(expr); fprintf(out,"%s %s\n",ok?"PASS":"FAIL",label); if(ok)++pass;else++fail;fflush(out); } while(0)
static LONG allow(DWORD type, BOOL remove)
{
    HKEY key;
    DWORD data = 0;
    LONG error = RegCreateKeyExW(HKEY_LOCAL_MACHINE, PHX_WER_KEY, 0, NULL, 0,
                                 KEY_SET_VALUE,NULL,&key,NULL);
    if(error) return error;
    error = remove ? RegDeleteValueW(key,path) : RegSetValueExW(key,path,0,type,(BYTE*)&data,sizeof(data));
    RegCloseKey(key);
    return error;
}
static BOOL run(const char *mode, DWORD *code)
{
    char command[MAX_PATH+64], image[MAX_PATH];
    STARTUPINFOA si={0};
    PROCESS_INFORMATION pi;
    DWORD wait;
    DeleteFileA("A:\\WERTRACE.TXT");
    lstrcpyA(image,"A:\\PHXCRASH.EXE");
    snprintf(command,sizeof(command),"\"%s\" %s",image,mode);
    si.cb=sizeof(si);
    if(!CreateProcessA(image,command,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)) return FALSE;
    wait=WaitForSingleObject(pi.hProcess,25000);
    if(wait!=WAIT_OBJECT_0)
    {
        TerminateProcess(pi.hProcess,99);
        WaitForSingleObject(pi.hProcess,2000);
    }
    GetExitCodeProcess(pi.hProcess,code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    fprintf(out,"INFO child %s wait=%lu exit=%08lx\n",mode,(unsigned long)wait,(unsigned long)*code);
    fflush(out);
    return wait==WAIT_OBJECT_0;
}
static BOOL trace(const char *expected)
{
    char buffer[512]={0};
    DWORD n=0;
    HANDLE file=CreateFileA("A:\\WERTRACE.TXT",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
                            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) return !expected && GetLastError()==ERROR_FILE_NOT_FOUND;
    if(!ReadFile(file,buffer,sizeof(buffer)-1,&n,NULL)) n=0;
    CloseHandle(file);
    fprintf(out,"INFO trace bytes=%lu: %s\n",(unsigned long)n,buffer); fflush(out);
    return expected && n==strlen(expected) && !strcmp(buffer,expected);
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleW(L"kernel32.dll");
    DWORD code=0,i;
    BOOL slots=TRUE;
    reg=(WER)GetProcAddress(k,"WerRegisterRuntimeExceptionModule");
    unreg=(WER)GetProcAddress(k,"WerUnregisterRuntimeExceptionModule");
    out=fopen(argc>1?argv[1]:"A:\\PHX3M.TXT","w");
    if(!out) return 2;
    CHECK("both runtime exception exports resolved",reg&&unreg);
    if(!reg||!unreg) goto finish;
    allow(REG_DWORD,TRUE);
    CHECK("not allowlisted",reg(path,NULL)==E_ACCESSDENIED);
    CHECK("null path",reg(NULL,NULL)==E_INVALIDARG);
    CHECK("unreadable path",reg((PCWSTR)1,NULL)==E_INVALIDARG);
    CHECK("relative path",reg(L"PHXWER.DLL",NULL)==E_INVALIDARG);
    CHECK("UNC path",reg(L"\\\\host\\dir\\PHXWER.DLL",NULL)==E_INVALIDARG);
    CHECK("parent traversal",reg(L"A:\\..\\PHXWER.DLL",NULL)==E_INVALIDARG);
    CHECK("alternate stream",reg(L"A:\\file:PHXWER.DLL",NULL)==E_INVALIDARG);
    CHECK("non DLL",reg(L"A:\\PHX3M.EXE",NULL)==E_INVALIDARG);
    CHECK("wrong registry type written",allow(REG_BINARY,FALSE)==ERROR_SUCCESS);
    CHECK("wrong registry type rejected",reg(path,NULL)==E_ACCESSDENIED);
    CHECK("allowlist value created",allow(REG_DWORD,FALSE)==ERROR_SUCCESS);
    CHECK("register null context",reg(path,NULL)==S_OK);
    CHECK("register idempotently with case variant",reg(L"a:\\phxwer.dll",NULL)==S_OK);
    CHECK("no DLL loaded during registration",GetModuleHandleW(L"PHXWER.DLL")==NULL);
    CHECK("wrong context cannot remove",unreg(path,CTX(4))==HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    CHECK("unregister case insensitively",unreg(L"a:\\phxwer.dll",NULL)==S_OK);
    CHECK("duplicate register did not add slot",unreg(path,NULL)==HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    for(i=0;i<PHX_WER_SLOTS;++i) if(reg(path,CTX(i+1))!=S_OK) slots=FALSE;
    CHECK("16 distinct registrations",slots);
    CHECK("bounded registration table",reg(path,CTX(99))==HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY));
    slots=TRUE;
    for(i=0;i<PHX_WER_SLOTS;++i) if(unreg(path,CTX(i+1))!=S_OK) slots=FALSE;
    CHECK("all registrations removed",slots);
    CHECK("table reusable",reg(path,CTX(99))==S_OK);
    CHECK("revoke allowlist",allow(REG_DWORD,TRUE)==ERROR_SUCCESS);
    CHECK("unregister revoked module",unreg(path,CTX(99))==S_OK);
    CHECK("restore allowlist",allow(REG_DWORD,FALSE)==ERROR_SUCCESS);
    CHECK("normal child exits",run("normal",&code)&&code==0);
    CHECK("normal exit does not dispatch",trace(NULL));
    CHECK("unhandled exception exits",run("crash",&code)&&code==0xe1234567);
    CHECK("actual out of process event, signatures, debugger, first claimant",
          trace("decline\nclaim\nsignature0\nsignature1\ndebugger\n"));
    CHECK("unregistered child exception exits",run("unregister",&code)&&code==0xe1234567);
    CHECK("unregistered child does not dispatch",trace(NULL));
    CHECK("revoked child exception exits",run("revoked",&code)&&code==0xe1234567);
    CHECK("allowlist revalidated at dispatch",trace(NULL));
    CHECK("restore allowlist for additional cases",allow(REG_DWORD,FALSE)==ERROR_SUCCESS);
    CHECK("secondary thread unhandled exception terminates process",run("thread",&code)&&code==0xe1234567);
    CHECK("secondary thread dispatched real callbacks",trace("decline\nclaim\nsignature0\nsignature1\ndebugger\n"));
    CHECK("custom top-level filter retains disposition",run("filter",&code)&&code==0xe1234567);
    CHECK("custom top-level filter prevents dispatch",trace(NULL));
    CHECK("restricted process exits with original exception",run("restricted",&code)&&code==0xe1234567);
    CHECK("restricted process cannot dispatch unrestricted helper",trace(NULL));
    CHECK("hung callback is bounded and faulting child exits",run("timeout",&code)&&code==0xe1234567);
    CHECK("timeout prevents further callbacks",trace("hang\n"));
    allow(REG_DWORD,TRUE);
finish:
    fprintf(out,"SUMMARY pass=%d fail=%d\n",pass,fail);
    fclose(out);
    return fail?1:0;
}

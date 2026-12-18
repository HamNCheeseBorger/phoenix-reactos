/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native entry point, no CRT exception filter. Crash only the disposable child.
 */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <reactos/phoenix_wer.h>
typedef HRESULT (WINAPI *WER)(PCWSTR,PVOID);
typedef BOOL (WINAPI *SET_MITIGATION)(DWORD,PVOID,SIZE_T);
#define CTX(n) ((PVOID)(ULONG_PTR)(n))
static const WCHAR path[] = L"A:\\PHXWER.DLL";
static LONG WINAPI AppFilter(EXCEPTION_POINTERS *Info)
{
    return Info->ExceptionRecord->ExceptionCode == 0xe1234567 ?
           EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
static DWORD WINAPI CrashThread(void *Unused)
{
    (void)Unused;
    RaiseException(0xe1234567, EXCEPTION_NONCONTINUABLE, 0, NULL);
    return 75;
}
void WINAPI CrashEntry(void)
{
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    WER reg = (WER)GetProcAddress(k, "WerRegisterRuntimeExceptionModule");
    WER unreg = (WER)GetProcAddress(k, "WerUnregisterRuntimeExceptionModule");
    const char *mode = GetCommandLineA(), *p = mode;
    HKEY key;
    HANDLE thread;
    DWORD flags=1;
    SET_MITIGATION set;
    while (*p) { if (*p == ' ') mode = p + 1; ++p; }
    SetUnhandledExceptionFilter(NULL);
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    if (!reg || !unreg) ExitProcess(69);
    if (reg(path,CTX(0x44)) != S_OK || reg(path,CTX(0x55)) != S_OK ||
        reg(path,CTX(0x66)) != S_OK) ExitProcess(70);
    if (GetModuleHandleW(L"PHXWER.DLL")) ExitProcess(71);
    if (!lstrcmpA(mode,"unregister"))
    {
        if (unreg(path,CTX(0x44)) || unreg(path,CTX(0x55)) || unreg(path,CTX(0x66)))
            ExitProcess(72);
    }
    else if (!lstrcmpA(mode,"revoked"))
    {
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,PHX_WER_KEY,0,KEY_SET_VALUE,&key))
            ExitProcess(73);
        if (RegDeleteValueW(key,path)) ExitProcess(73);
        RegCloseKey(key);
    }
    else if (!lstrcmpA(mode,"normal")) ExitProcess(0);
    else if (!lstrcmpA(mode,"filter"))
        SetUnhandledExceptionFilter(AppFilter);
    else if (!lstrcmpA(mode,"thread"))
    {
        thread=CreateThread(NULL,0,CrashThread,NULL,0,NULL);
        if (!thread) ExitProcess(76);
        WaitForSingleObject(thread, INFINITE);
        ExitProcess(77);
    }
    else if (!lstrcmpA(mode,"restricted"))
    {
        set=(SET_MITIGATION)GetProcAddress(k,"SetProcessMitigationPolicy");
        if (!set || !set(4,&flags,sizeof(flags))) ExitProcess(78);
    }
    else if (!lstrcmpA(mode,"timeout"))
    {
        if (unreg(path,CTX(0x44)) || unreg(path,CTX(0x55)) ||
            unreg(path,CTX(0x66)) || reg(path,CTX(0x77))) ExitProcess(79);
    }
    RaiseException(0xe1234567, EXCEPTION_NONCONTINUABLE, 0, NULL);
    ExitProcess(74);
}

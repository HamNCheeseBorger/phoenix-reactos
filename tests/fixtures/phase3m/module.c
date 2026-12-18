/* SPDX-License-Identifier: GPL-2.0-or-later
 * Synthetic callback DLL. Writes only to the disposable test floppy. */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <reactos/phoenix_wer.h>

static BOOL Mark(const char *Text)
{
    HANDLE File = CreateFileA("A:\\WERTRACE.TXT", GENERIC_WRITE, FILE_SHARE_READ,
                             NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD Written, Len = lstrlenA(Text);
    BOOL Ok;
    if (File == INVALID_HANDLE_VALUE) return FALSE;
    SetFilePointer(File, 0, NULL, FILE_END);
    Ok = WriteFile(File, Text, Len, &Written, NULL) && Written == Len;
    FlushFileBuffers(File);
    CloseHandle(File);
    return Ok;
}
static BOOL Valid(const PHX_WER_INFO *Info)
{
    return Info && Info->dwSize == sizeof(*Info) && Info->bIsFatal &&
           !Info->dwReserved && Info->exceptionRecord.ExceptionCode == 0xe1234567 &&
           Info->exceptionRecord.ExceptionRecord == NULL &&
           Info->context.Rip != 0 && GetProcessId(Info->hProcess) != 0 &&
           GetProcessId(Info->hProcess) != GetCurrentProcessId() &&
           GetThreadId(Info->hThread) != 0 &&
           GetProcessIdOfThread(Info->hThread) == GetProcessId(Info->hProcess);
}
__declspec(dllexport) HRESULT WINAPI OutOfProcessExceptionEventCallback(
    PVOID Context, const PHX_WER_INFO *Info, BOOL *Claim, PWSTR Name, PDWORD Length, PDWORD Count)
{
    if (!Valid(Info)) { Mark("bad-info\n"); return E_FAIL; }
    if ((ULONG_PTR)Context == 0x44)
    {
        *Claim = FALSE;
        return Mark("decline\n") ? S_OK : E_FAIL;
    }
    if ((ULONG_PTR)Context == 0x77)
    {
        Mark("hang\n");
        Sleep(60000);
        return E_FAIL;
    }
    if ((ULONG_PTR)Context != 0x55) { Mark("unexpected-context\n"); return E_FAIL; }
    if (*Length < 8) return E_FAIL;
    lstrcpyW(Name, L"Phoenix");
    *Length = 8;
    *Count = 2;
    *Claim = TRUE;
    return Mark("claim\n") ? S_OK : E_FAIL;
}
__declspec(dllexport) HRESULT WINAPI OutOfProcessExceptionEventSignatureCallback(
    PVOID Context, const PHX_WER_INFO *Info, DWORD Index, PWSTR Name, PDWORD NameLength,
    PWSTR Value, PDWORD ValueLength)
{
    if ((ULONG_PTR)Context != 0x55 || !Valid(Info) || Index > 1 ||
        *NameLength < 4 || *ValueLength < 4) return E_FAIL;
    lstrcpyW(Name, L"Key");
    lstrcpyW(Value, L"Val");
    *NameLength = *ValueLength = 4;
    return Mark(Index ? "signature1\n" : "signature0\n") ? S_OK : E_FAIL;
}
__declspec(dllexport) HRESULT WINAPI OutOfProcessExceptionEventDebuggerLaunchCallback(
    PVOID Context, const PHX_WER_INFO *Info, PBOOL Custom, PWSTR Command, PDWORD Length, PBOOL Auto)
{
    if ((ULONG_PTR)Context != 0x55 || !Valid(Info)) return E_FAIL;
    *Custom = TRUE; *Auto = TRUE;
    if (*Length < 23) return E_FAIL;
    lstrcpyW(Command, L"A:\\DO-NOT-EXECUTE.EXE");
    *Length = lstrlenW(Command) + 1;
    return Mark("debugger\n") ? S_OK : E_FAIL;
}

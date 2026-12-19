/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
__declspec(dllimport) VOID WINAPI QueryInterruptTimePrecise(PULONGLONG);
__declspec(dllimport) VOID WINAPI QueryUnbiasedInterruptTimePrecise(PULONGLONG);
__declspec(dllimport) BOOL WINAPI CompareObjectHandles(HANDLE,HANDLE);
__declspec(dllexport) BOOL WINAPI RunStatic(void)
{
    ULONGLONG a=0,b=0;
    QueryInterruptTimePrecise(&a);
    QueryUnbiasedInterruptTimePrecise(&b);
    return a && b && CompareObjectHandles(GetCurrentProcess(),GetCurrentProcess()) &&
        !CompareObjectHandles(GetCurrentProcess(),GetCurrentThread());
}

/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
__declspec(dllimport) LONG WINAPI CallNtPowerInformation(ULONG,void*,ULONG,void*,ULONG);
__declspec(dllimport) ULONG WINAPI PowerDeterminePlatformRoleEx(ULONG);
__declspec(dllexport) BOOL WINAPI RunStatic(ULONG role, ULONG state)
{
    ULONG flags=~0U;
    return CallNtPowerInformation(16,NULL,0,&flags,sizeof(flags))==0 &&
           flags==state && PowerDeterminePlatformRoleEx(2)==role &&
           PowerDeterminePlatformRoleEx(999)==0;
}

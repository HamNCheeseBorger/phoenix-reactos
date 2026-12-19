/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
__declspec(dllimport) DWORD WINAPI PowerGetActiveScheme(HKEY,GUID **);
__declspec(dllimport) DWORD WINAPI PowerReadACValue(HKEY,const GUID*,const GUID*,const GUID*,PULONG,PUCHAR,LPDWORD);
__declspec(dllimport) DWORD WINAPI PowerReadDCValue(HKEY,const GUID*,const GUID*,const GUID*,PULONG,PUCHAR,LPDWORD);
static const GUID vg={0x7516b95f,0xf776,0x4464,{0x8c,0x53,0x06,0x16,0x7f,0x40,0xcc,0x99}};
static const GUID vi={0x3c0bc021,0xc8a8,0x4e07,{0xa9,0x73,0x6b,0x14,0xcb,0xcb,0x2b,0x7e}};
__declspec(dllexport) BOOL WINAPI RunStatic(void)
{
    GUID *g=NULL;DWORD a=0,d=0,size=4;BOOL ok;
    if(PowerGetActiveScheme(NULL,&g)||!g)return FALSE;
    ok=!PowerReadACValue(NULL,g,&vg,&vi,NULL,(BYTE*)&a,&size)&&size==4;
    size=4;
    ok=ok&&!PowerReadDCValue(NULL,g,&vg,&vi,NULL,(BYTE*)&d,&size)&&a==101&&d==102;
    LocalFree(g);return ok;
}

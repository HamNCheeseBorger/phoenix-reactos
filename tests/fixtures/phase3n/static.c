/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
#include <winstring.h>
#include <roapi.h>
__declspec(dllimport) BOOL WINAPI WaitOnAddress(volatile VOID *,PVOID,SIZE_T,DWORD);
__declspec(dllexport) BOOL WINAPI RunStatic(void)
{
    DWORD a=1,b=2;
    HSTRING s=NULL;
    UINT32 n=0;
    HRESULT hr;
    BOOL ok=WaitOnAddress(&a,&b,4,0);
    if(FAILED(WindowsCreateString(L"static",6,&s))) return FALSE;
    ok=ok && WindowsGetStringRawBuffer(s,&n)[0]==L's' && n==6;
    ok=ok && SUCCEEDED(WindowsDeleteString(s));
    hr=RoInitialize(RO_INIT_SINGLETHREADED);
    if(SUCCEEDED(hr)) RoUninitialize();
    return ok && SUCCEEDED(hr);
}

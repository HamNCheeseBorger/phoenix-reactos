/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
__declspec(dllimport) HRESULT WINAPI GetDpiForMonitor(HMONITOR, int, UINT*, UINT*);
__declspec(dllimport) HRESULT WINAPI GetScaleFactorForMonitor(HMONITOR, int*);
__declspec(dllimport) HRESULT WINAPI SetProcessDpiAwareness(int);
__declspec(dllexport) BOOL WINAPI RunStatic(HMONITOR h, UINT x, UINT y, int factor)
{
    UINT a=0,b=0;int scale=0;
    return GetDpiForMonitor(h,0,&a,&b)==S_OK && a==x && b==y &&
           GetScaleFactorForMonitor(h,&scale)==S_OK && scale==factor &&
           SetProcessDpiAwareness(2)==HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

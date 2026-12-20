/* SPDX-License-Identifier: GPL-2.0-or-later
 * Phase 3S. Run only on disposable AMD64 QEMU LiveCD with the COM2 adapter.
 * No window messages are synthesized by the fixture. */
#define WIN32_LEAN_AND_MEAN
#define __USE_MINGW_ANSI_STDIO 1
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef HANDLE (WINAPI *REGISTER)(HANDLE, DWORD);
typedef BOOL (WINAPI *REMOVE)(HANDLE);
typedef BOOL (WINAPI *ARRANGED)(HWND);
typedef DWORD (WINAPI *PREGISTER)(DWORD, HANDLE, HANDLE *);
typedef DWORD (WINAPI *PREMOVE)(HANDLE);
typedef ULONG (__cdecl *TRACE)(const char *, ...);
static REGISTER subscribe;
static REMOVE cancel;
static ARRANGED arranged;
static TRACE trace;
static FILE *report;
static unsigned passed, failed;
static HWND windows[4];
static unsigned sleeps[4], wakes[4], unexpected;
static BOOL pending, suspended[4];

static void check(BOOL ok, const char *name)
{
    fprintf(report, "%s %s\n", ok ? "PASS" : "FAIL", name);
    if (ok) ++passed;
    else
    {
        trace("PHXAPP FAIL %s\n", name);
        ++failed;
    }
}

static LRESULT CALLBACK proc(HWND window, UINT msg, WPARAM wp, LPARAM lp)
{
    unsigned i;
    if (msg != WM_POWERBROADCAST)
        return DefWindowProcA(window, msg, wp, lp);
    for (i = 0; i < 4 && windows[i] != window; ++i) {}
    if (i == 4 || lp) ++unexpected;
    else if (wp == PBT_APMSUSPEND)
    {
        if (suspended[i]) ++unexpected;
        suspended[i] = TRUE;
        ++sleeps[i];
        if (!i)
        {
            SetLastError(0);
            pending = !subscribe(window, 0) && GetLastError() == ERROR_BUSY;
        }
    }
    else if (wp == PBT_APMRESUMEAUTOMATIC)
    {
        if (!suspended[i]) ++unexpected;
        suspended[i] = FALSE;
        ++wakes[i];
    }
    else ++unexpected;
    return TRUE;
}

static void pump(DWORD ms)
{
    MSG m;
    DWORD start = GetTickCount();
    do
    {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        Sleep(10);
    } while (GetTickCount() - start < ms);
}

static BOOL received(unsigned *counter, unsigned target)
{
    DWORD start = GetTickCount();
    while (*counter < target && GetTickCount() - start < 10000) pump(25);
    pump(120);
    return *counter == target;
}

static BOOL stale(HANDLE cookie)
{
    SetLastError(0);
    return !cancel(cookie) && GetLastError() == ERROR_INVALID_HANDLE;
}

static BOOL rejected(HWND w, DWORD flags, DWORD error)
{
    SetLastError(0);
    return !subscribe(w, flags) && GetLastError() == error;
}

static BOOL foreign(HWND w, HANDLE cookie)
{
    char exe[MAX_PATH], command[2 * MAX_PATH];
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi;
    DWORD status = 99;
    si.cb = sizeof(si);
    if (!GetModuleFileNameA(NULL, exe, MAX_PATH)) return FALSE;
    snprintf(command, sizeof(command), "\"%s\" child %llu %llu", exe,
             (unsigned long long)(ULONG_PTR)w, (unsigned long long)(ULONG_PTR)cookie);
    if (!CreateProcessA(exe, command, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return FALSE;
    if (WaitForSingleObject(pi.hProcess, 12000) == WAIT_OBJECT_0)
        GetExitCodeProcess(pi.hProcess, &status);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return status == 0;
}

static HANDLE go;
static DWORD WINAPI worker(void *cookie)
{
    if (WaitForSingleObject(go, 5000) != WAIT_OBJECT_0) return 99;
    if (cancel(cookie)) return 1;
    return GetLastError() == ERROR_INVALID_HANDLE ? 0 : 99;
}

static BOOL race(HANDLE cookie)
{
    HANDLE t[2];
    DWORD a = 99, b = 99;
    go = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!go) return FALSE;
    t[0] = CreateThread(NULL, 0, worker, cookie, 0, NULL);
    t[1] = CreateThread(NULL, 0, worker, cookie, 0, NULL);
    SetEvent(go);
    if (t[0] && t[1] && WaitForMultipleObjects(2, t, TRUE, 8000) == WAIT_OBJECT_0)
    {
        GetExitCodeThread(t[0], &a);
        GetExitCodeThread(t[1], &b);
    }
    if (t[0]) CloseHandle(t[0]);
    if (t[1]) CloseHandle(t[1]);
    CloseHandle(go);
    return a + b == 1;
}

static void snap(HWND w)
{
    RECT work;
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    pump(150);
    check(!arranged(w), "ordinary window is not snapped");
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    MoveWindow(w, work.left, work.top, (work.right-work.left)/2, work.bottom-work.top, TRUE);
    check(!arranged(w), "manual half-screen placement is not snap state");
    MoveWindow(w, 50, 50, 360, 250, TRUE);
    keybd_event(VK_LWIN, 0x5b, KEYEVENTF_EXTENDEDKEY, 0);
    pump(90);
    keybd_event(VK_LEFT, 0x4b, KEYEVENTF_EXTENDEDKEY, 0);
    pump(180);
    keybd_event(VK_LEFT, 0x4b, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
    keybd_event(VK_LWIN, 0x5b, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
    pump(160);
    check(arranged(w), "native Win+Left snap sets arranged state");
    ShowWindow(w, SW_MINIMIZE);
    check(!arranged(w), "minimized window excluded");
    ShowWindow(w, SW_MAXIMIZE);
    check(!arranged(w), "maximized window excluded");
    ShowWindow(w, SW_RESTORE);
    pump(100);
}

int main(int argc, char **argv)
{
    HMODULE u = GetModuleHandleA("user32.dll"), powr;
    PREGISTER psub;
    PREMOVE poff;
    SC_HANDLE scm = NULL, svc = NULL;
    SERVICE_STATUS ss;
    WNDCLASSA cls = {0};
    HANDLE group[64], a, b, c, d, e, once, sentinel = (HANDLE)(ULONG_PTR)0x1234;
    unsigned i;
    DWORD start;
    BOOL ok;
    subscribe = (REGISTER)(void *)GetProcAddress(u, "RegisterSuspendResumeNotification");
    cancel = (REMOVE)(void *)GetProcAddress(u, "UnregisterSuspendResumeNotification");
    arranged = (ARRANGED)(void *)GetProcAddress(u, "IsWindowArranged");
    trace = (TRACE)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "DbgPrint");
    if (argc == 4 && !strcmp(argv[1], "child"))
    {
        HWND other = (HWND)(ULONG_PTR)strtoull(argv[2], NULL, 10);
        HANDLE cookie = (HANDLE)(ULONG_PTR)strtoull(argv[3], NULL, 10);
        return subscribe && cancel && IsWindow(other) &&
               rejected(other, 0, ERROR_ACCESS_DENIED) && stale(cookie) ? 0 : 1;
    }
    if (!trace || argc != 2 || !(report = fopen(argv[1], "w"))) return 2;
    trace("PHXAPP START\n");
    check(sizeof(void *) == 8, "native AMD64");
    check(subscribe && cancel && arranged, "three USER32 entry points");
    if (!subscribe || !cancel || !arranged) goto done;
    powr = LoadLibraryA("powrprof.dll");
    psub = (PREGISTER)(void *)GetProcAddress(powr, "PowerRegisterSuspendResumeNotification");
    poff = (PREMOVE)(void *)GetProcAddress(powr, "PowerUnregisterSuspendResumeNotification");
    check(psub && poff, "POWRPROF entry points");
    check(psub && psub(2, (HANDLE)1, &sentinel) == ERROR_NOT_SUPPORTED &&
          sentinel == (HANDLE)(ULONG_PTR)0x1234, "callback path fails without touching output");
    check(poff && poff(sentinel) == ERROR_NOT_SUPPORTED, "callback removal unsupported");
    cls.lpfnWndProc = proc;
    cls.hInstance = GetModuleHandleA(NULL);
    cls.lpszClassName = "Phx3STest";
    check(RegisterClassA(&cls) != 0, "register test window class");
    for (i = 0; i < 4; ++i)
        windows[i] = CreateWindowA(cls.lpszClassName, "Phoenix 3S", WS_OVERLAPPEDWINDOW,
                                   50, 50, 360, 250, i == 1 ? HWND_MESSAGE : NULL,
                                   NULL, cls.hInstance, NULL);
    check(windows[0] && windows[1] && windows[2] && windows[3], "own visible, message-only and control windows");
    if (!windows[0] || !windows[1] || !windows[2] || !windows[3]) goto done;
    check(rejected(NULL, 0, ERROR_INVALID_WINDOW_HANDLE), "reject null window");
    check(rejected(HWND_BROADCAST, 0, ERROR_INVALID_WINDOW_HANDLE), "reject broadcast handle");
    check(rejected((HWND)1, 2, ERROR_NOT_SUPPORTED), "callback descriptor never dereferenced");
    check(rejected(windows[0], 1, ERROR_INVALID_PARAMETER), "reject service flag");
    check(rejected(windows[0], 0xffffffff, ERROR_INVALID_PARAMETER), "reject unknown flags");
    check(stale(NULL), "reject null cookie");
    check(stale((HANDLE)(ULONG_PTR)0xdeadbeef), "reject old placeholder cookie");
    check(rejected(windows[0], 0, ERROR_NOT_SUPPORTED), "no provider fails explicitly");
    SetLastError(0);
    check(!arranged((HWND)(ULONG_PTR)0x12345678) && GetLastError() == ERROR_INVALID_WINDOW_HANDLE,
          "invalid arrangement query reports error");
    snap(windows[0]);
    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
    check(scm != NULL, "open guest service manager");
    if (!scm) goto done;
    svc = CreateServiceA(scm, "PhxVmPower", "Phoenix VM power", SERVICE_START | SERVICE_STOP | DELETE,
                         SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
                         "A:\\PHXVM.SYS", NULL, NULL, NULL, NULL, NULL);
    check(svc != NULL, "create one demand-start guest adapter");
    if (!svc) goto done;
    ok = StartServiceA(svc, 0, NULL);
    check(ok, "start adapter");
    if (!ok) goto done;
    start = GetTickCount();
    do
    {
        once = subscribe(windows[0], 0);
        if (once || GetLastError() != ERROR_NOT_SUPPORTED) break;
        pump(50);
    } while (GetTickCount() - start < 18000);
    check(once && once != (HANDLE)(ULONG_PTR)0xdeadbeef, "provider attached and issued a real cookie");
    if (!once) goto done;
    check(foreign(windows[0], once), "child cannot subscribe foreign window or remove parent cookie");
    check(race(once), "two simultaneous removers have exactly one winner");
    check(stale(once), "raced cookie stays invalid");
    for (i = 0; i < 64; ++i)
        if (!(group[i] = subscribe(windows[3], 0))) break;
    check(i == 64, "per-process capacity");
    check(rejected(windows[3], 0, ERROR_NO_SYSTEM_RESOURCES), "reject over quota");
    check(DestroyWindow(windows[3]), "destroy multiply registered window");
    ok = TRUE;
    while (i) if (!stale(group[--i])) ok = FALSE;
    check(ok, "destroy invalidates every cookie");
    check(rejected(windows[3], 0, ERROR_INVALID_WINDOW_HANDLE), "no registration on destroyed window");
    a = subscribe(windows[0], 0);
    b = subscribe(windows[0], 0);
    c = subscribe(windows[1], 0);
    d = subscribe(windows[2], 0);
    check(a && b && c && d && a != b && a != once, "distinct subscriptions after quota recovery");
    check(cancel(d) && stale(d), "unregister before delivery and reject double removal");
    check(!sleeps[0] && !wakes[0] && !unexpected, "no notifications on attachment");
    trace("PHXAPP READY 1\n");
    check(received(sleeps, 1), "first suspend once for two subscriptions");
    check(sleeps[1] == 1 && !wakes[1], "message-only recipient suspended");
    check(pending, "registration while preparing rejected");
    check(cancel(a) && stale(a), "remove one duplicate during suspend");
    check(cancel(c), "remove message-only recipient before resume");
    trace("PHXAPP SUSPEND 1\n");
    check(received(wakes, 1), "first automatic resume for survivor");
    check(wakes[1] == 0, "removed recipient received no resume");
    trace("PHXAPP RESUME 1\n");
    suspended[1] = FALSE; /* The previous recipient unsubscribed mid-cycle. */
    e = subscribe(windows[1], 0);
    check(e && e != c && stale(c), "register again without stale alias");
    pending = FALSE;
    trace("PHXAPP READY 2\n");
    check(received(sleeps, 2) && sleeps[1] == 2, "second suspend reaches both live windows");
    check(pending, "second preparation enforces lifecycle");
    trace("PHXAPP SUSPEND 2\n");
    check(received(wakes, 2) && wakes[1] == 1, "second resume reaches both live windows");
    trace("PHXAPP RESUME 2\n");
    check(!sleeps[2] && !wakes[2], "unsubscribed control received no broadcasts");
    check(!unexpected, "correct message order, event type and zero payload");
    check(cancel(b), "remove surviving registration");
    trace("PHXAPP DETACH\n");
    start = GetTickCount();
    do
    {
        once = subscribe(windows[0], 0);
        if (!once) break;
        cancel(once);
        pump(50);
    } while (GetTickCount() - start < 5000);
    check(!once && GetLastError() == ERROR_NOT_SUPPORTED, "detach disables new registrations");
    check(stale(e), "detach invalidates live cookie");
    check(ControlService(svc, SERVICE_CONTROL_STOP, &ss), "stop and unload adapter");
done:
    if (svc)
    {
        check(DeleteService(svc), "delete temporary service");
        CloseServiceHandle(svc);
    }
    if (scm) CloseServiceHandle(scm);
    for (i = 0; i < 3; ++i) if (windows[i]) DestroyWindow(windows[i]);
    fprintf(report, "SUMMARY pass=%u fail=%u\nCOMPLETE\n", passed, failed);
    fclose(report);
    printf("Phase 3S pass=%u fail=%u\n", passed, failed);
    trace("PHXAPP COMPLETE\n");
    return failed ? 1 : 0;
}

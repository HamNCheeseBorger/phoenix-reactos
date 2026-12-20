/* SPDX-License-Identifier: GPL-2.0-or-later
 * Optional AMD64 QEMU guest power adapter. Only load in the diskless VM
 * with a private emulated COM2 attached to the matching local controller.
 * No device interface, IOCTL dispatcher, physical port access or commands
 * from guest applications. The controller owns the stop/continue sequence.
 */
#include <ntddk.h>
#include <ntddser.h>
#include <phoenix_sleep.h>
NTSYSAPI NTSTATUS NTAPI ZwWaitForSingleObject(HANDLE, BOOLEAN, PLARGE_INTEGER);

static PCALLBACK_OBJECT Channel;
static HANDLE Worker;
static KEVENT Stopping;

static NTSTATUS Emit(ULONG Command)
{
    PHX_SLEEP_PACKET p = {sizeof(p), Command, STATUS_NOT_SUPPORTED};
    ExNotifyCallback(Channel, &Stopping, &p);
    return p.Status;
}

static VOID NTAPI Run(PVOID unused)
{
    UNICODE_STRING port = RTL_CONSTANT_STRING(L"\\DosDevices\\COM2");
    OBJECT_ATTRIBUTES attr;
    IO_STATUS_BLOCK io;
    SERIAL_TIMEOUTS limits = {0, 0, 300, 0, 1000};
    HANDLE file;
    NTSTATUS status;
    BOOLEAN attached = FALSE;
    unsigned int idle = 0;
    UCHAR c;
    UNREFERENCED_PARAMETER(unused);
    InitializeObjectAttributes(&attr, &port, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
                               NULL, NULL);
    status = ZwCreateFile(&file, GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE, &attr, &io,
                          NULL, 0, 0, FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0);
    if (!NT_SUCCESS(status)) goto done;
    status = ZwDeviceIoControlFile(file, NULL, NULL, NULL, &io, IOCTL_SERIAL_SET_TIMEOUTS,
                                   &limits, sizeof(limits), NULL, 0);
    if (!NT_SUCCESS(status)) goto close;
    DbgPrint("PHXVM LISTEN\n");
    /* Time out an unattended provider. No transition is generated on timeout. */
    while (!KeReadStateEvent(&Stopping) && idle < 400)
    {
        LARGE_INTEGER zero = {0};
        status = ZwReadFile(file, NULL, NULL, NULL, &io, &c, sizeof(c), &zero, NULL);
        if (status == STATUS_TIMEOUT || (NT_SUCCESS(status) && io.Information == 0))
        {
            ++idle;
            continue;
        }
        if (!NT_SUCCESS(status) || io.Information != 1) break;
        if (c == 'X') break;
        if (!attached)
        {
            if (c != 'H') break;
            status = Emit(PHX_SLEEP_ATTACH);
            attached = NT_SUCCESS(status);
        }
        else if (c == 'S') status = Emit(PHX_SLEEP_PREPARE);
        else if (c == 'R') status = Emit(PHX_SLEEP_RESUME);
        else if (c == 'C') status = Emit(PHX_SLEEP_ABORT);
        else break;
        DbgPrint("PHXVM ACK %c %08lx\n", c, status);
        if (!attached) break;
        idle = 0;
    }
    if (attached) Emit(PHX_SLEEP_DETACH);
close:
    ZwClose(file);
done:
    DbgPrint("PHXVM END %08lx\n", status);
    PsTerminateSystemThread(STATUS_SUCCESS);
}

static VOID NTAPI Unload(PDRIVER_OBJECT driver)
{
    KeSetEvent(&Stopping, IO_NO_INCREMENT, FALSE);
    ZwWaitForSingleObject(Worker, FALSE, NULL);
    ZwClose(Worker);
    ObDereferenceObject(Channel);
    IoDeleteDevice(driver->DeviceObject);
    DbgPrint("PHXVM UNLOADED\n");
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING key)
{
    UNICODE_STRING name = RTL_CONSTANT_STRING(PHX_SLEEP_OBJECT);
    OBJECT_ATTRIBUTES attr;
    NTSTATUS status;
    PDEVICE_OBJECT device;
    UNREFERENCED_PARAMETER(key);

    InitializeObjectAttributes(&attr, &name, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE,
                               NULL, NULL);
    status = ExCreateCallback(&Channel, &attr, FALSE, FALSE);
    if (!NT_SUCCESS(status)) return status;
    /* A legacy service needs a device object for SCM unload on this
     * kernel. Keep it unnamed, with no symbolic link or user dispatch. */
    status = IoCreateDevice(driver, 0, NULL, FILE_DEVICE_UNKNOWN, 0, FALSE, &device);
    if (!NT_SUCCESS(status))
    {
        ObDereferenceObject(Channel);
        return status;
    }
    KeInitializeEvent(&Stopping, NotificationEvent, FALSE);
    InitializeObjectAttributes(&attr, NULL, OBJ_KERNEL_HANDLE, NULL, NULL);
    status = PsCreateSystemThread(&Worker, SYNCHRONIZE, &attr, NULL, NULL, Run, NULL);
    if (!NT_SUCCESS(status))
    {
        IoDeleteDevice(device);
        ObDereferenceObject(Channel);
        return status;
    }
    device->Flags &= ~DO_DEVICE_INITIALIZING;
    driver->DriverUnload = Unload;
    return STATUS_SUCCESS;
}

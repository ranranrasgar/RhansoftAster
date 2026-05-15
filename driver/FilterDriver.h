#include <ntddk.h>
#include <wdf.h>
#include <hidport.h>

// Driver Entry
NTSTATUS DriverEntry(_In_ PDRIVER_OBJECT DriverObject, _In_ PUNICODE_STRING RegistryPath);

// Context for the filter device
typedef struct _DEVICE_CONTEXT {
    WDFDEVICE WdfDevice;
    WDFIOTARGET TargetToFilter;
} DEVICE_CONTEXT, *PDEVICE_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(DEVICE_CONTEXT, GetDeviceContext);

// EvtDeviceAdd callback
NTSTATUS EvtDeviceAdd(_In_ WDFDRIVER Driver, _In_ PWDFDEVICE_INIT DeviceInit);

// IRP Internal Device Control handler (where HID data lives)
VOID EvtInternalDeviceControl(_In_ WDFQUEUE Queue, _In_ WDFREQUEST Request, _In_ size_t OutputBufferLength, _In_ size_t InputBufferLength, _In_ ULONG IoControlCode);

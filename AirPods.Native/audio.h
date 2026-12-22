#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ApDevice {
    uint64_t address;
    wchar_t name[248];
} ApDevice;

// Result values are HRESULTs. The caller owns all input and output memory.
// Calls are synchronous and should be made from a background MTA thread.
__declspec(dllexport) uint32_t ap_get_api_version(void);
// Pass a null buffer with zero capacity to query the size. A short buffer
// returns HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) and the required count.
__declspec(dllexport) int32_t ap_get_devices(ApDevice* devices, uint32_t capacity, uint32_t* count);
__declspec(dllexport) int32_t ap_get_state(uint64_t address, int32_t* active);
__declspec(dllexport) int32_t ap_get_connection_state(uint64_t address, int32_t* playbackActive,
                                                     int32_t* bluetoothConnected);
__declspec(dllexport) int32_t ap_connect(uint64_t address);
// S_OK if Windows accepted the pause request, S_FALSE if there was nothing to pause.
__declspec(dllexport) int32_t ap_pause_current_media(void);
__declspec(dllexport) int32_t ap_disconnect(uint64_t address);

#ifdef __cplusplus
}
#endif

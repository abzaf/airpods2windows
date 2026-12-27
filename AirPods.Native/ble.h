#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ApBleMonitor ApBleMonitor;

typedef struct ApBlePart {
    int32_t battery;
    int32_t charging;
    int32_t inEar;
} ApBlePart;

typedef struct ApBleSnapshot {
    ApBlePart left;
    ApBlePart right;
    ApBlePart chargingCase;
} ApBleSnapshot;

// Supply caller-verified BLE advertiser addresses, separate from Classic pairing.
// All snapshot fields use -1 for missing or expired data. Case inEar is unused.
__declspec(dllexport) int32_t ap_ble_open(const uint64_t* members, uint32_t count, ApBleMonitor** monitor);
// Automatically associate advertisements with the selected paired Classic device.
__declspec(dllexport) int32_t ap_ble_open_for_device(uint64_t address, ApBleMonitor** monitor);
// Start with both earbuds in the closed case. Steps are open, close, reopen,
// matched, timed out, and ambiguous, in that order starting from zero.
__declspec(dllexport) int32_t ap_ble_open_for_verification(uint64_t address, ApBleMonitor** monitor);
__declspec(dllexport) int32_t ap_ble_get_verification_step(ApBleMonitor* monitor, int32_t* step);
// Store a 16-byte IRK for the paired address, or clear it with a null pointer and zero size.
__declspec(dllexport) int32_t ap_ble_save_irk(uint64_t address, const uint8_t* key, uint32_t size);
// Automatic association can query Windows. Read on an MTA worker.
__declspec(dllexport) int32_t ap_ble_read(ApBleMonitor* monitor, ApBleSnapshot* snapshot);
// Optional fallback when Windows cannot link the private advertiser to the pair.
__declspec(dllexport) int32_t ap_ble_begin_ear_check(ApBleMonitor* monitor);
__declspec(dllexport) int32_t ap_ble_get_ear_step(ApBleMonitor* monitor, int32_t* step);
// Call on an MTA worker. The caller must keep the monitor alive during reads.
__declspec(dllexport) void ap_ble_close(ApBleMonitor* monitor);

#ifdef __cplusplus
}
#endif

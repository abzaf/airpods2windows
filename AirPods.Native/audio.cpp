#define NOMINMAX
#include "audio.h"
#include <windows.h>
#include <bluetoothapis.h>
#include <winioctl.h>
#include <bthioctl.h>
#include <mmdeviceapi.h>
#include <devicetopology.h>
#include <functiondiscoverykeys_devpkey.h>
#include <ks.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Media.Control.h>
#include "device-identity.h"
#include "media-playback.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
using winrt::check_hresult;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr auto timeoutResult = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
static_assert(sizeof(ApDevice) == 504 && BLUETOOTH_MAX_NAME_SIZE == 248);

class Apartment {
public:
    Apartment() { winrt::init_apartment(winrt::apartment_type::multi_threaded); }
    ~Apartment() { winrt::uninit_apartment(); }
    Apartment(const Apartment&) = delete;
    Apartment& operator=(const Apartment&) = delete;
};

template<typename Work>
int32_t call(Work work) noexcept {
    try {
        Apartment apartment;
        work();
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

std::vector<BLUETOOTH_DEVICE_INFO> paired() {
    BLUETOOTH_DEVICE_SEARCH_PARAMS search{};
    search.dwSize = sizeof(search);
    search.fReturnAuthenticated = TRUE;
    search.fReturnRemembered = TRUE;
    BLUETOOTH_DEVICE_INFO info{};
    info.dwSize = sizeof(info);
    auto handle = BluetoothFindFirstDevice(&search, &info);
    if (!handle) {
        const auto error = GetLastError();
        if (error == ERROR_NO_MORE_ITEMS) return {};
        check_hresult(HRESULT_FROM_WIN32(error));
    }
    std::vector<BLUETOOTH_DEVICE_INFO> result;
    DWORD error = ERROR_SUCCESS;
    try {
        do { result.push_back(info); } while (BluetoothFindNextDevice(handle, &info));
        error = GetLastError();
    } catch (...) {
        BluetoothFindDeviceClose(handle);
        throw;
    }
    BluetoothFindDeviceClose(handle);
    if (error != ERROR_NO_MORE_ITEMS) check_hresult(HRESULT_FROM_WIN32(error));
    return result;
}

winrt::Windows::Devices::Bluetooth::BluetoothDevice pairedBluetoothDevice(
    uint64_t address, Clock::time_point deadline) {
    using namespace winrt::Windows::Devices;
    if (address == 0 || (address >> 48) != 0) check_hresult(E_INVALIDARG);
    const auto devices = paired();
    if (std::ranges::none_of(devices, [address](const auto& device) {
        return device.Address.ullLong == address;
    })) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));

    const auto device = airpods::awaitResult(Bluetooth::BluetoothDevice::FromBluetoothAddressAsync(address), deadline);
    if (!device) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    return device;
}

GUID container(uint64_t address, Clock::time_point deadline) {
    const auto device = pairedBluetoothDevice(address, deadline);
    return airpods::associationContainer(device.DeviceId(), deadline);
}

ComPtr<IMMDeviceEnumerator> enumerator() {
    ComPtr<IMMDeviceEnumerator> value;
    check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&value)));
    return value;
}

using Endpoints = std::vector<ComPtr<IMMDevice>>;

Endpoints endpoints(IMMDeviceEnumerator* enumerator, const GUID& target, EDataFlow flow = eRender) {
    ComPtr<IMMDeviceCollection> collection;
    check_hresult(enumerator->EnumAudioEndpoints(flow, DEVICE_STATEMASK_ALL, &collection));
    UINT count = 0;
    check_hresult(collection->GetCount(&count));
    Endpoints result;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        check_hresult(collection->Item(i, &device));
        ComPtr<IPropertyStore> properties;
        check_hresult(device->OpenPropertyStore(STGM_READ, &properties));
        PROPVARIANT value{};
        const auto status = properties->GetValue(PKEY_Device_ContainerId, &value);
        const bool match = SUCCEEDED(status) && value.vt == VT_CLSID && value.puuid &&
                           IsEqualGUID(*value.puuid, target);
        PropVariantClear(&value);
        if (match) result.push_back(device);
    }
    return result;
}

bool active(const Endpoints& devices) {
    return std::ranges::any_of(devices, [](const auto& device) {
        DWORD state = 0;
        check_hresult(device->GetState(&state));
        return state == DEVICE_STATE_ACTIVE;
    });
}

void requestEndpoint(IMMDeviceEnumerator* enumerator, IMMDevice* endpoint, ULONG operation) {
    ComPtr<IDeviceTopology> topology;
    check_hresult(endpoint->Activate(__uuidof(IDeviceTopology), CLSCTX_ALL, nullptr,
                                    reinterpret_cast<void**>(topology.GetAddressOf())));
    ComPtr<IConnector> connector, connected;
    check_hresult(topology->GetConnector(0, &connector));
    check_hresult(connector->GetConnectedTo(&connected));
    ComPtr<IPart> part;
    check_hresult(connected.As(&part));
    ComPtr<IDeviceTopology> adapterTopology;
    check_hresult(part->GetTopologyObject(&adapterTopology));
    LPWSTR id = nullptr;
    check_hresult(adapterTopology->GetDeviceId(&id));
    ComPtr<IMMDevice> adapter;
    const auto status = enumerator->GetDevice(id, &adapter);
    CoTaskMemFree(id);
    check_hresult(status);
    ComPtr<IKsControl> control;
    check_hresult(adapter->Activate(__uuidof(IKsControl), CLSCTX_ALL, nullptr,
                                   reinterpret_cast<void**>(control.GetAddressOf())));
    KSPROPERTY property{ KSPROPSETID_BtAudio, operation, KSPROPERTY_TYPE_GET };
    ULONG returned = 0;
    check_hresult(control->KsProperty(&property, sizeof(property), nullptr, 0, &returned));
}

void reconnectEndpoints(IMMDeviceEnumerator* enumerator, const Endpoints& devices,
                        Clock::time_point deadline) {
    bool accepted = false;
    HRESULT lastError = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    for (const auto& endpoint : devices) {
        if (Clock::now() >= deadline) check_hresult(timeoutResult);
        try {
            requestEndpoint(enumerator, endpoint.Get(), KSPROPERTY_ONESHOT_RECONNECT);
            accepted = true;
        } catch (const winrt::hresult_error& error) {
            lastError = error.code();
        }
    }
    if (!accepted) check_hresult(lastError);
}

int32_t connectPlayback(uint64_t address) {
    return call([&] {
        const auto deadline = Clock::now() + 30s;
        const auto target = container(address, deadline);
        const auto audio = enumerator();
        const auto render = endpoints(audio.Get(), target);
        if (active(render)) return;
        if (render.empty()) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
        // Capture is best effort. Begin playback without waiting for capture activation.
        try {
            reconnectEndpoints(audio.Get(), endpoints(audio.Get(), target, eCapture), deadline);
        } catch (const winrt::hresult_error&) {
        }
        reconnectEndpoints(audio.Get(), render, deadline);
        while (!active(endpoints(audio.Get(), target))) {
            if (Clock::now() >= deadline) check_hresult(timeoutResult);
            std::this_thread::sleep_for(100ms);
        }
    });
}

void disconnectDevice(uint64_t address) {
    if (address == 0 || (address >> 48) != 0) check_hresult(E_INVALIDARG);

    BLUETOOTH_FIND_RADIO_PARAMS params{sizeof(params)};
    HANDLE handle = nullptr;
    std::unique_ptr<void, decltype(&BluetoothFindRadioClose)> radios(
        BluetoothFindFirstRadio(&params, &handle), BluetoothFindRadioClose);
    if (!radios) check_hresult(HRESULT_FROM_WIN32(GetLastError()));

    const auto deadline = Clock::now() + 5s;
    bool pairedDevice = false;
    do {
        winrt::handle radio(handle);
        BLUETOOTH_DEVICE_INFO info{};
        info.dwSize = sizeof(info);
        info.Address.ullLong = address;
        const auto status = BluetoothGetDeviceInfo(radio.get(), &info);
        if (status == ERROR_NOT_FOUND) continue;
        check_hresult(HRESULT_FROM_WIN32(status));
        if (!info.fAuthenticated && !info.fRemembered) continue;
        pairedDevice = true;
        if (!info.fConnected) continue;

        // Disconnect the radio link, including playback and microphone profiles.
        BTH_ADDR remote = address;
        DWORD returned = 0;
        if (!DeviceIoControl(radio.get(), IOCTL_BTH_DISCONNECT_DEVICE, &remote, sizeof(remote),
                             nullptr, 0, &returned, nullptr)) {
            const auto error = GetLastError();
            if (error != ERROR_DEVICE_NOT_CONNECTED) check_hresult(HRESULT_FROM_WIN32(error));
        }
        while (true) {
            check_hresult(HRESULT_FROM_WIN32(BluetoothGetDeviceInfo(radio.get(), &info)));
            if (!info.fConnected) break;
            if (Clock::now() >= deadline) check_hresult(timeoutResult);
            std::this_thread::sleep_for(100ms);
        }
    } while (BluetoothFindNextRadio(radios.get(), &handle));
    const auto error = GetLastError();
    if (error != ERROR_NO_MORE_ITEMS) check_hresult(HRESULT_FROM_WIN32(error));
    if (!pairedDevice) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
}

void releaseAudio(uint64_t address, Clock::time_point deadline) {
    const auto target = container(address, deadline);
    const auto audio = enumerator();
    for (auto flow : {eCapture, eRender}) {
        for (const auto& endpoint : endpoints(audio.Get(), target, flow)) {
            DWORD state = 0;
            if (FAILED(endpoint->GetState(&state)) || state != DEVICE_STATE_ACTIVE) continue;
            try {
                requestEndpoint(audio.Get(), endpoint.Get(), KSPROPERTY_ONESHOT_DISCONNECT);
            } catch (const winrt::hresult_error&) {
                // The radio can still disconnect the device if an endpoint rejects the request.
            }
        }
    }
}
} // namespace

bool airpods::hasActivePlayback(uint64_t address, Clock::time_point deadline) {
    const auto device = pairedBluetoothDevice(address, deadline);
    if (device.ConnectionStatus() != winrt::Windows::Devices::Bluetooth::BluetoothConnectionStatus::Connected)
        return false;
    const auto target = associationContainer(device.DeviceId(), deadline);
    const auto audio = enumerator();
    return active(endpoints(audio.Get(), target));
}

uint32_t ap_get_api_version() { return 1; }

int32_t ap_get_devices(ApDevice* devices, uint32_t capacity, uint32_t* count) {
    if (!count || (!devices && capacity != 0)) return E_INVALIDARG;
    *count = 0;
    return call([&] {
        const auto found = paired();
        *count = static_cast<uint32_t>(found.size());
        if (!devices) return;
        if (capacity < *count) check_hresult(HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
        for (uint32_t index = 0; index < *count; ++index) {
            devices[index] = {};
            devices[index].address = found[index].Address.ullLong;
            std::copy_n(found[index].szName, BLUETOOTH_MAX_NAME_SIZE - 1, devices[index].name);
        }
    });
}

int32_t ap_get_state(uint64_t address, int32_t* state) {
    int32_t bluetoothConnected = 0;
    return ap_get_connection_state(address, state, &bluetoothConnected);
}

int32_t ap_get_connection_state(uint64_t address, int32_t* playbackActive, int32_t* bluetoothConnected) {
    if (!playbackActive || !bluetoothConnected) return E_POINTER;
    *playbackActive = 0;
    *bluetoothConnected = 0;
    return call([&] {
        const auto deadline = Clock::now() + 30s;
        const auto device = pairedBluetoothDevice(address, deadline);
        const auto target = airpods::associationContainer(device.DeviceId(), deadline);
        const auto audio = enumerator();
        *playbackActive = active(endpoints(audio.Get(), target)) ? 1 : 0;
        using winrt::Windows::Devices::Bluetooth::BluetoothConnectionStatus;
        *bluetoothConnected = device.ConnectionStatus() == BluetoothConnectionStatus::Connected ? 1 : 0;
    });
}

int32_t ap_connect(uint64_t address) { return connectPlayback(address); }

int32_t ap_pause_current_media() {
    using namespace winrt::Windows::Media::Control;
    bool paused = false;
    const auto result = call([&] {
        const auto deadline = Clock::now() + 1s;
        const auto manager = airpods::awaitResult(
            GlobalSystemMediaTransportControlsSessionManager::RequestAsync(), deadline);
        if (!manager) return;
        const auto session = manager.GetCurrentSession();
        if (!session) return;

        const auto playback = session.GetPlaybackInfo();
        if (!playback || playback.PlaybackStatus() !=
                GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing) return;
        const auto controls = playback.Controls();
        if (!controls || !controls.IsPauseEnabled() || Clock::now() >= deadline) return;

        paused = airpods::awaitResult(session.TryPauseAsync(), deadline);
    });
    return result == S_OK && !paused ? S_FALSE : result;
}

int32_t ap_disconnect(uint64_t address) {
    return call([&] {
        try {
            releaseAudio(address, Clock::now() + 5s);
        } catch (const winrt::hresult_error&) {
            // There may be a Bluetooth connection even when no audio endpoint is available.
        }
        disconnectDevice(address);
    });
}

#define NOMINMAX
#include "audio.h"
#include <windows.h>
#include <bluetoothapis.h>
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
#include <algorithm>
#include <chrono>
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

template<typename Operation>
auto awaitResult(const Operation& operation, Clock::time_point deadline) {
    const auto remaining = std::chrono::duration_cast<winrt::Windows::Foundation::TimeSpan>(
        std::max(Clock::duration::zero(), deadline - Clock::now()));
    if (operation.wait_for(remaining)
        == winrt::Windows::Foundation::AsyncStatus::Started) {
        operation.Cancel();
        check_hresult(timeoutResult);
    }
    return operation.GetResults();
}

GUID container(uint64_t address, Clock::time_point deadline) {
    using namespace winrt::Windows::Devices;
    if (address == 0 || (address >> 48) != 0) check_hresult(E_INVALIDARG);
    const auto devices = paired();
    if (std::ranges::none_of(devices, [address](const auto& device) {
        return device.Address.ullLong == address;
    })) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));

    const auto device = awaitResult(Bluetooth::BluetoothDevice::FromBluetoothAddressAsync(address), deadline);
    if (!device) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    const auto info = awaitResult(Enumeration::DeviceInformation::CreateFromIdAsync(
        device.DeviceId(), { L"System.Devices.Aep.ContainerId" },
        Enumeration::DeviceInformationKind::AssociationEndpoint), deadline);
    if (!info) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    const auto value = info.Properties().TryLookup(L"System.Devices.Aep.ContainerId");
    if (!value) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    if (auto property = value.try_as<winrt::Windows::Foundation::IPropertyValue>();
        property && property.Type() == winrt::Windows::Foundation::PropertyType::Guid)
        return winrt::unbox_value<winrt::guid>(value);
    GUID result{};
    check_hresult(CLSIDFromString(winrt::unbox_value<winrt::hstring>(value).c_str(), &result));
    return result;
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

void request(IMMDeviceEnumerator* enumerator, IMMDevice* endpoint, bool connect) {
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
    KSPROPERTY property{ KSPROPSETID_BtAudio,
        static_cast<ULONG>(connect ? KSPROPERTY_ONESHOT_RECONNECT : KSPROPERTY_ONESHOT_DISCONNECT),
        KSPROPERTY_TYPE_GET };
    ULONG returned = 0;
    check_hresult(control->KsProperty(&property, sizeof(property), nullptr, 0, &returned));
}

void requestEndpoints(IMMDeviceEnumerator* enumerator, const Endpoints& devices, bool connect,
                      Clock::time_point deadline) {
    bool accepted = false;
    HRESULT lastError = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    for (const auto& endpoint : devices) {
        if (Clock::now() >= deadline) check_hresult(timeoutResult);
        try {
            request(enumerator, endpoint.Get(), connect);
            accepted = true;
        } catch (const winrt::hresult_error& error) {
            lastError = error.code();
        }
    }
    if (!accepted) check_hresult(lastError);
}

int32_t switchPlayback(uint64_t address, bool connect) {
    return call([&] {
        const auto deadline = Clock::now() + 30s;
        const auto target = container(address, deadline);
        const auto audio = enumerator();
        const auto render = endpoints(audio.Get(), target);
        if (active(render) == connect) return;
        if (render.empty()) check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
        if (connect) {
            // Capture is best effort. Begin playback without waiting for capture activation.
            try {
                requestEndpoints(audio.Get(), endpoints(audio.Get(), target, eCapture), true, deadline);
            } catch (const winrt::hresult_error&) {
            }
        }
        requestEndpoints(audio.Get(), render, connect, deadline);
        while (active(endpoints(audio.Get(), target)) != connect) {
            if (Clock::now() >= deadline) check_hresult(timeoutResult);
            std::this_thread::sleep_for(100ms);
        }
    });
}
} // namespace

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
    if (!state) return E_POINTER;
    *state = 0;
    return call([&] {
        const auto target = container(address, Clock::now() + 30s);
        const auto audio = enumerator();
        *state = active(endpoints(audio.Get(), target)) ? 1 : 0;
    });
}

int32_t ap_connect(uint64_t address) { return switchPlayback(address, true); }
int32_t ap_disconnect(uint64_t address) { return switchPlayback(address, false); }

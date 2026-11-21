// Windows-only, single-file Bluetooth audio experiment. See README.md.
#define NOMINMAX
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
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cwctype>
#include <iomanip>
#include <iostream>
#include <io.h>
#include <fcntl.h>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "Bthprops.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "WindowsApp.lib")
#pragma comment(lib, "Uuid.lib")

using Microsoft::WRL::ComPtr;
using winrt::check_hresult;
using Clock = std::chrono::steady_clock;

// Absolute times show where a timeout occurs; deltas show each stage's cost.
class Trace {
    Clock::time_point started;
    Clock::time_point previous;
public:
    explicit Trace(Clock::time_point start) : started(start), previous(start) {}
    void mark(const wchar_t* stage) {
        const auto now = Clock::now();
        const auto total = std::chrono::duration_cast<std::chrono::milliseconds>(now - started).count();
        const auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(now - previous).count();
        std::wcout << std::dec << L"[" << total << L" ms, +" << delta << L" ms] "
                   << stage << L'\n' << std::flush;
        previous = now;
    }
};

// A process deadline also covers blocking COM/driver calls. This is a throwaway
// CLI: timeout ends the process, not necessarily a request already in the driver.
class Deadline {
    std::mutex mutex;
    std::condition_variable changed;
    bool done = false;
    std::thread worker;
public:
    explicit Deadline(std::chrono::seconds limit) : worker([this, limit] {
        std::unique_lock<std::mutex> lock(mutex);
        if (!changed.wait_for(lock, limit, [this] { return done; })) {
            std::cerr << "FAIL: " << limit.count()
                      << "-second deadline exceeded; driver request may still complete.\n" << std::flush;
            ExitProcess(2);
        }
    }) {}
    ~Deadline() {
        { std::lock_guard<std::mutex> lock(mutex); done = true; }
        changed.notify_one();
        worker.join();
    }
};

std::vector<BLUETOOTH_DEVICE_INFO> paired() {
    BLUETOOTH_DEVICE_SEARCH_PARAMS search{};
    search.dwSize = sizeof(search);
    search.fReturnAuthenticated = TRUE;
    search.fReturnRemembered = TRUE;
    BLUETOOTH_DEVICE_INFO info{};
    info.dwSize = sizeof(info);
    auto handle = BluetoothFindFirstDevice(&search, &info);
    if (!handle) {
        auto error = GetLastError();
        if (error == ERROR_NO_MORE_ITEMS) return {};
        check_hresult(HRESULT_FROM_WIN32(error));
    }
    std::vector<BLUETOOTH_DEVICE_INFO> result;
    DWORD error = ERROR_SUCCESS;
    try {
        do { result.push_back(info); } while (BluetoothFindNextDevice(handle, &info));
        error = GetLastError();
    } catch (...) { BluetoothFindDeviceClose(handle); throw; }
    BluetoothFindDeviceClose(handle);
    if (error != ERROR_NO_MORE_ITEMS) check_hresult(HRESULT_FROM_WIN32(error));
    return result;
}

unsigned long long address(const std::wstring& input) {
    std::wstring digits;
    for (auto c : input) {
        if (c == L':' || c == L'-') continue;
        if (!iswxdigit(c)) throw std::runtime_error("Address must contain 12 hexadecimal digits.");
        digits += c;
    }
    if (digits.size() != 12) throw std::runtime_error("Address must contain 12 hexadecimal digits.");
    return std::stoull(digits, nullptr, 16);
}

// DeviceInformation.Properties contains boxed values; inspect the type before
// reading it. Keep unsupported types explicit instead of guessing a conversion.
void printProperty(const winrt::Windows::Foundation::IInspectable& value) {
    using namespace winrt::Windows::Foundation;
    if (!value) { std::wcout << L"(null)"; return; }
    auto property = value.try_as<IPropertyValue>();
    if (!property) { std::wcout << L"(non-property object)"; return; }
    switch (property.Type()) {
    case PropertyType::Empty: std::wcout << L"(empty)"; break;
    case PropertyType::String: std::wcout << property.GetString().c_str(); break;
    case PropertyType::Boolean: std::wcout << (property.GetBoolean() ? L"true" : L"false"); break;
    case PropertyType::UInt8: std::wcout << static_cast<unsigned>(property.GetUInt8()); break;
    case PropertyType::Int16: std::wcout << property.GetInt16(); break;
    case PropertyType::UInt16: std::wcout << property.GetUInt16(); break;
    case PropertyType::Int32: std::wcout << property.GetInt32(); break;
    case PropertyType::UInt32: std::wcout << property.GetUInt32(); break;
    case PropertyType::Int64: std::wcout << property.GetInt64(); break;
    case PropertyType::UInt64: std::wcout << property.GetUInt64(); break;
    case PropertyType::Single: std::wcout << property.GetSingle(); break;
    case PropertyType::Double: std::wcout << property.GetDouble(); break;
    case PropertyType::Guid: std::wcout << winrt::to_hstring(property.GetGuid()).c_str(); break;
    case PropertyType::StringArray: {
        winrt::com_array<winrt::hstring> strings;
        property.GetStringArray(strings);
        std::wcout << L'[';
        bool first = true;
        for (const auto& text : strings) {
            if (!first) std::wcout << L", ";
            std::wcout << L'"' << text.c_str() << L'"';
            first = false;
        }
        std::wcout << L']';
        break;
    }
    default: std::wcout << L"(unsupported PropertyType " << static_cast<int>(property.Type()) << L')';
    }
}

void printDeviceInformation(unsigned long long target, Trace& trace) {
    using namespace winrt::Windows::Devices::Bluetooth;
    trace.mark(L"BluetoothDevice::FromBluetoothAddressAsync begin");
    auto bluetooth = BluetoothDevice::FromBluetoothAddressAsync(target).get();
    trace.mark(L"BluetoothDevice::FromBluetoothAddressAsync returned");
    if (!bluetooth) throw std::runtime_error("Cannot resolve paired Bluetooth device.");
    // Use the requested property directly, without creating a different device object.
    auto info = bluetooth.DeviceInformation();
    if (!info) throw std::runtime_error("Bluetooth DeviceInformation is unavailable.");
    std::wcout << L"Bluetooth address: " << std::hex << std::setfill(L'0') << std::setw(12)
               << bluetooth.BluetoothAddress() << std::dec
               << L"\nConnection status: "
               << (bluetooth.ConnectionStatus() == BluetoothConnectionStatus::Connected ? L"connected" : L"disconnected")
               << L"\nDeviceInformation:\n  Name: " << info.Name().c_str()
               << L"\n  Id: " << info.Id().c_str()
               << L"\n  Kind: " << static_cast<int>(info.Kind())
               << L"\n  IsEnabled: " << (info.IsEnabled() ? L"true" : L"false")
               << L"\n  IsDefault: " << (info.IsDefault() ? L"true" : L"false")
               << L"\n  Pairing.IsPaired: " << (info.Pairing().IsPaired() ? L"true" : L"false")
               << L"\n  Pairing.CanPair: " << (info.Pairing().CanPair() ? L"true" : L"false")
               << L"\n  Properties (" << info.Properties().Size() << L"):\n";
    for (const auto& entry : info.Properties()) {
        std::wcout << L"    " << entry.Key().c_str() << L" = ";
        printProperty(entry.Value());
        std::wcout << L'\n';
    }
    trace.mark(L"DeviceInformation printed");
}

// Close WinRT connection resources even when discovery throws or returns early.
struct CloseOnExit {
    winrt::Windows::Foundation::IClosable resource;
    ~CloseOnExit() noexcept {
        try { resource.Close(); } catch (...) { /* Do not mask a discovery error. */ }
    }
};

struct MaintainedGattSession {
    winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattSession session;
    ~MaintainedGattSession() noexcept {
        // Release this CLI's maintenance request on success, failure, or exception.
        try { session.MaintainConnection(false); } catch (...) {}
        try { session.Close(); } catch (...) {}
    }
};

template<typename Result>
bool printGattStatus(const wchar_t* stage, const Result& result) {
    using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCommunicationStatus;
    const auto status = result.Status();
    const wchar_t* label = status == GattCommunicationStatus::Success ? L"Success"
        : status == GattCommunicationStatus::Unreachable ? L"Unreachable"
        : status == GattCommunicationStatus::AccessDenied ? L"AccessDenied"
        : status == GattCommunicationStatus::ProtocolError ? L"ProtocolError" : L"Unknown";
    std::wcout << stage << L": " << label << L" (" << static_cast<int>(status) << L')';
    if (auto error = result.ProtocolError())
        std::wcout << L", ATT error 0x" << std::hex << static_cast<unsigned>(error.Value()) << std::dec;
    std::wcout << L'\n' << std::flush;
    return status == GattCommunicationStatus::Success;
}

void printGattProperties(
    winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCharacteristicProperties properties) {
    using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCharacteristicProperties;
    using P = GattCharacteristicProperties;
    const struct { P flag; const wchar_t* name; } flags[] = {
        { P::Broadcast, L"Broadcast" }, { P::Read, L"Read" },
        { P::WriteWithoutResponse, L"WriteWithoutResponse" }, { P::Write, L"Write" },
        { P::Notify, L"Notify" }, { P::Indicate, L"Indicate" },
        { P::AuthenticatedSignedWrites, L"AuthenticatedSignedWrites" },
        { P::ExtendedProperties, L"ExtendedProperties" },
        { P::ReliableWrites, L"ReliableWrites" }, { P::WritableAuxiliaries, L"WritableAuxiliaries" }
    };
    std::wcout << L"0x" << std::hex << static_cast<unsigned>(properties) << std::dec;
    for (const auto& flag : flags)
        if ((properties & flag.flag) != P::None) std::wcout << L' ' << flag.name;
}

void inspectAudioEndpoints(unsigned long long target, Trace& trace);
bool connectAudioFirst(unsigned long long target, Trace& trace);
bool printGattAttributes(const winrt::Windows::Devices::Bluetooth::BluetoothLEDevice& bluetooth,
                         winrt::Windows::Devices::Bluetooth::BluetoothCacheMode cacheMode, Trace& trace);

bool runGattCommand(unsigned long long target, const std::wstring& command, Trace& trace) {
    using namespace winrt::Windows::Devices::Bluetooth;
    using namespace winrt::Windows::Devices::Bluetooth::GenericAttributeProfile;
    std::wcout << L"\nGATT client discovery (Windows client, remote LE server):\n" << std::flush;
    trace.mark(L"BluetoothLEDevice::FromBluetoothAddressAsync begin");
    auto bluetooth = BluetoothLEDevice::FromBluetoothAddressAsync(target).get();
    trace.mark(L"BluetoothLEDevice::FromBluetoothAddressAsync returned");
    if (!bluetooth) {
        std::wcout << L"GATT unavailable: Windows cannot resolve this address as a Bluetooth LE device.\n"
                      L"Pair/discover its LE endpoint first and use its LE address; the classic address may differ.\n";
        return false;
    }
    CloseOnExit closeDevice{ bluetooth };
    std::wcout << L"  LE name: " << bluetooth.Name().c_str()
               << L"\n  LE device ID: " << bluetooth.DeviceId().c_str() << L'\n';
    // Previous connection logic: use uncached discovery to initiate connection.
    // trace.mark(L"GATT uncached service discovery begin");
    // auto services = bluetooth.GetGattServicesAsync(BluetoothCacheMode::Uncached).get();
    // trace.mark(L"GATT uncached service discovery returned");

    trace.mark(L"GattSession::FromDeviceIdAsync begin");
    auto session = GattSession::FromDeviceIdAsync(bluetooth.BluetoothDeviceId()).get();
    trace.mark(L"GattSession::FromDeviceIdAsync returned");
    if (!session) {
        std::wcout << L"GATT unavailable: Windows could not create a session.\n";
        return false;
    }
    MaintainedGattSession maintained{ session };
    const bool wasActive = session.SessionStatus() == GattSessionStatus::Active;
    if (command == L"disconnect" || (command == L"toggle" && wasActive)) {
        session.MaintainConnection(false);
        trace.mark(L"GATT maintenance request released for this process");
        std::wcout << L"Other apps or Windows may keep the device connected; this does not force a disconnect.\n";
        return true;
    }
    const bool canMaintain = session.CanMaintainConnection();
    std::wcout << L"  CanMaintainConnection: " << (canMaintain ? L"true" : L"false") << L'\n';
    if (!canMaintain) {
        std::wcout << L"GATT unavailable: session cannot maintain a connection.\n";
        return false;
    }
    // Only connection branches run audio preparation. Release commands returned
    // above and must never reconnect the device while trying to release it.
    if (!connectAudioFirst(target, trace)) return false;
    session.MaintainConnection(true);
    trace.mark(L"GattSession MaintainConnection=true; waiting up to 45 seconds for Active");
    // The setter is a request, not a completed connection. Observe session state
    // before attribute discovery. The separate 120-second process watchdog still applies.
    const auto connectionStarted = Clock::now();
    const auto connectionDeadline = connectionStarted + std::chrono::seconds(45);
    bool connected = session.SessionStatus() == GattSessionStatus::Active;
    while (!connected && Clock::now() < connectionDeadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        connected = session.SessionStatus() == GattSessionStatus::Active;
    }
    const auto connectionElapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - connectionStarted).count();
    std::wcout << L"GATT connection loop elapsed: " << std::dec << connectionElapsed
               << L" ms (limit 45000 ms); session " << (connected ? L"Active" : L"not Active")
               << L'\n' << std::flush;
    if (!connected) {
        trace.mark(L"GATT connection failed: session did not become Active within 45 seconds");
        return false;
    }
    trace.mark(L"GATT session Active; MaintainConnection=true");
    if (command != L"info") {
        std::wcout << L"Observed active BLE GATT session. This one-shot command releases its maintenance request on exit.\n";
        return true;
    }
    return printGattAttributes(bluetooth, BluetoothCacheMode::Uncached, trace);
}

bool printGattAttributes(const winrt::Windows::Devices::Bluetooth::BluetoothLEDevice& bluetooth,
                         winrt::Windows::Devices::Bluetooth::BluetoothCacheMode cacheMode, Trace& trace) {
    std::wcout << (cacheMode == winrt::Windows::Devices::Bluetooth::BluetoothCacheMode::Cached
        ? L"\nGATT inventory: cache-preferred (may be stale; Windows may query missing data)\n"
        : L"\nGATT inventory: live uncached discovery\n") << std::flush;
    trace.mark(L"GATT service discovery begin");
    auto services = bluetooth.GetGattServicesAsync(cacheMode).get();
    trace.mark(L"GATT service discovery returned");
    if (!printGattStatus(L"  Service discovery", services)) return false;
    std::wcout << L"  Services: " << services.Services().Size() << L'\n';
    bool complete = true;
    for (const auto& service : services.Services()) {
        CloseOnExit closeService{ service };
        std::wcout << L"\n  Service " << winrt::to_hstring(service.Uuid()).c_str()
                   << L" handle=" << service.AttributeHandle() << L'\n' << std::flush;
        try {
            trace.mark(L"GATT characteristic discovery begin");
            auto characteristics = service.GetCharacteristicsAsync(cacheMode).get();
            trace.mark(L"GATT characteristic discovery returned");
            if (!printGattStatus(L"    Characteristic discovery", characteristics)) {
                complete = false;
                continue;
            }
            std::wcout << L"    Characteristics: " << characteristics.Characteristics().Size() << L'\n';
            for (const auto& characteristic : characteristics.Characteristics()) {
                std::wcout << L"    Characteristic " << winrt::to_hstring(characteristic.Uuid()).c_str()
                           << L" handle=" << characteristic.AttributeHandle() << L"\n      Properties: ";
                printGattProperties(characteristic.CharacteristicProperties());
                std::wcout << L'\n' << std::flush;
                trace.mark(L"GATT descriptor discovery begin");
                auto descriptors = characteristic.GetDescriptorsAsync(cacheMode).get();
                trace.mark(L"GATT descriptor discovery returned");
                if (!printGattStatus(L"      Descriptor discovery", descriptors)) {
                    complete = false;
                    continue;
                }
                std::wcout << L"      Descriptors: " << descriptors.Descriptors().Size() << L'\n';
                for (const auto& descriptor : descriptors.Descriptors())
                    std::wcout << L"      Descriptor " << winrt::to_hstring(descriptor.Uuid()).c_str()
                               << L" handle=" << descriptor.AttributeHandle() << L'\n';
            }
        } catch (const winrt::hresult_error& error) {
            std::wcout << L"    GATT discovery HRESULT 0x" << std::hex
                       << static_cast<unsigned long>(error.code().value) << std::dec
                       << L": " << error.message().c_str() << L'\n' << std::flush;
            complete = false;
        }
    }
    trace.mark(complete ? L"GATT discovery complete" : L"GATT discovery incomplete; see errors above");
    return complete;
}

GUID container(unsigned long long target, Trace& trace) {
    using namespace winrt::Windows::Devices;
    trace.mark(L"BluetoothDevice::FromBluetoothAddressAsync begin");
    auto bluetooth = Bluetooth::BluetoothDevice::FromBluetoothAddressAsync(target).get();
    trace.mark(L"BluetoothDevice::FromBluetoothAddressAsync returned");
    if (!bluetooth) throw std::runtime_error("Cannot resolve paired Bluetooth device.");
    trace.mark(L"DeviceInformation::CreateFromIdAsync begin");
    auto info = Enumeration::DeviceInformation::CreateFromIdAsync(
        bluetooth.DeviceId(), { L"System.Devices.Aep.ContainerId" },
        Enumeration::DeviceInformationKind::AssociationEndpoint).get();
    trace.mark(L"DeviceInformation::CreateFromIdAsync returned");
    if (!info) throw std::runtime_error("Cannot resolve Bluetooth association endpoint.");
    auto value = info.Properties().TryLookup(L"System.Devices.Aep.ContainerId");
    if (!value) throw std::runtime_error("Bluetooth container ID is unavailable.");
    GUID result{};
    // Property providers can represent the container as a string or a GUID.
    if (auto text = value.try_as<winrt::Windows::Foundation::IPropertyValue>();
        text && text.Type() == winrt::Windows::Foundation::PropertyType::Guid) {
        result = winrt::unbox_value<winrt::guid>(value);
    } else {
        auto id = winrt::unbox_value<winrt::hstring>(value);
        check_hresult(CLSIDFromString(id.c_str(), &result));
    }
    return result;
}

std::vector<ComPtr<IMMDevice>> endpoints(IMMDeviceEnumerator* enumerator, const GUID& target,
                                       EDataFlow flow = eRender) {
    ComPtr<IMMDeviceCollection> collection;
    check_hresult(enumerator->EnumAudioEndpoints(flow, DEVICE_STATEMASK_ALL, &collection));
    UINT count = 0;
    check_hresult(collection->GetCount(&count));
    std::vector<ComPtr<IMMDevice>> result;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        check_hresult(collection->Item(i, &device));
        ComPtr<IPropertyStore> properties;
        check_hresult(device->OpenPropertyStore(STGM_READ, &properties));
        PROPVARIANT value{};
        auto status = properties->GetValue(PKEY_Device_ContainerId, &value);
        bool match = SUCCEEDED(status) && value.vt == VT_CLSID && value.puuid &&
                     IsEqualGUID(*value.puuid, target);
        PropVariantClear(&value);
        if (match) result.push_back(device);
    }
    return result;
}

// Inspect all registered audio endpoints for this container, including inactive
// playback and microphone endpoints. No connection request is sent.
void printEndpoints(const std::vector<ComPtr<IMMDevice>>& devices) {
    std::wcout << std::dec << L"Matching audio endpoints: " << devices.size() << L'\n';
    size_t index = 0;
    for (const auto& device : devices) {
        LPWSTR id = nullptr;
        check_hresult(device->GetId(&id));
        std::wcout << L"\nEndpoint " << ++index << L"\n  ID: " << id << L'\n';
        CoTaskMemFree(id);

        ComPtr<IPropertyStore> properties;
        check_hresult(device->OpenPropertyStore(STGM_READ, &properties));
        PROPVARIANT name{};
        const auto status = properties->GetValue(PKEY_Device_FriendlyName, &name);
        std::wcout << L"  Name: "
                   << (SUCCEEDED(status) && name.vt == VT_LPWSTR && name.pwszVal
                       ? name.pwszVal : L"(unavailable)") << L'\n';
        PropVariantClear(&name);

        ComPtr<IMMEndpoint> endpoint;
        check_hresult(device.As(&endpoint));
        EDataFlow flow;
        check_hresult(endpoint->GetDataFlow(&flow));
        DWORD state = 0;
        check_hresult(device->GetState(&state));
        const wchar_t* label = state == DEVICE_STATE_ACTIVE ? L"active"
            : state == DEVICE_STATE_DISABLED ? L"disabled"
            : state == DEVICE_STATE_NOTPRESENT ? L"not present"
            : state == DEVICE_STATE_UNPLUGGED ? L"unplugged" : L"unknown";
        std::wcout << L"  Direction: " << (flow == eRender ? L"playback" : L"capture (microphone)")
                   << L"\n  State: " << label << L" (0x" << std::hex << state << std::dec << L")\n";
    }
}

void inspectAudioEndpoints(unsigned long long target, Trace& trace) {
    const auto targetContainer = container(target, trace);
    ComPtr<IMMDeviceEnumerator> enumerator;
    check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   IID_PPV_ARGS(&enumerator)));
    printEndpoints(endpoints(enumerator.Get(), targetContainer, eAll));
}

// Audio reconnect is the preparation stage before the maintained GATT request.
bool active(const std::vector<ComPtr<IMMDevice>>& devices) {
    for (const auto& device : devices) {
        DWORD state = 0;
        check_hresult(device->GetState(&state));
        if (state == DEVICE_STATE_ACTIVE) return true;
    }
    return false;
}

void request(IMMDeviceEnumerator* enumerator, IMMDevice* endpoint, bool connect, Trace& trace) {
    trace.mark(L"Endpoint topology traversal begin");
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
    auto status = enumerator->GetDevice(id, &adapter);
    CoTaskMemFree(id);
    check_hresult(status);
    ComPtr<IKsControl> control;
    check_hresult(adapter->Activate(__uuidof(IKsControl), CLSCTX_ALL, nullptr,
                                   reinterpret_cast<void**>(control.GetAddressOf())));
    trace.mark(L"Endpoint topology traversal and IKsControl activation complete");
    KSPROPERTY property{ KSPROPSETID_BtAudio,
        static_cast<ULONG>(connect ? KSPROPERTY_ONESHOT_RECONNECT : KSPROPERTY_ONESHOT_DISCONNECT),
        KSPROPERTY_TYPE_GET };
    ULONG returned = 0;
    trace.mark(L"IKsControl::KsProperty begin");
    const auto propertyStatus = control->KsProperty(&property, sizeof(property), nullptr, 0, &returned);
    trace.mark(L"IKsControl::KsProperty returned");
    std::wcout << L"KsProperty HRESULT 0x" << std::hex
               << static_cast<unsigned long>(propertyStatus) << std::dec << L'\n' << std::flush;
    check_hresult(propertyStatus);
}

void printError(const wchar_t* stage, const winrt::hresult_error& error) {
    std::wcerr << stage << L" HRESULT 0x" << std::hex
               << static_cast<unsigned long>(error.code().value) << std::dec
               << L": " << error.message().c_str() << L'\n';
}

// Inspection is diagnostic: its failure must not prevent reconnect requests.
void inspectEndpoints(const std::vector<ComPtr<IMMDevice>>& devices,
                      const wchar_t* stage, bool warnIfActive = false) {
    try {
        printEndpoints(devices);
        if (warnIfActive && active(devices))
            std::wcout << L"WARNING: Playback already active; this is not a valid reconnect timing trial.\n" << std::flush;
    } catch (const winrt::hresult_error& error) {
        printError(stage, error);
    }
}

// Capture acceptance is diagnostic only; the caller separately requires a
// render request to succeed. Each failed endpoint leaves the others testable.
bool requestEndpoints(IMMDeviceEnumerator* enumerator,
                      const std::vector<ComPtr<IMMDevice>>& devices,
                      const wchar_t* direction, bool connect, Trace& trace) {
    bool accepted = false;
    size_t index = 0;
    for (const auto& endpoint : devices) {
        std::wcout << std::dec << direction << L" request " << ++index
                   << L"/" << devices.size() << L'\n' << std::flush;
        try {
            LPWSTR id = nullptr;
            check_hresult(endpoint->GetId(&id));
            std::wcout << L"  ID: " << id << L'\n' << std::flush;
            CoTaskMemFree(id);
            request(enumerator, endpoint.Get(), connect, trace);
            accepted = true;
        } catch (const winrt::hresult_error& error) {
            trace.mark(L"Endpoint request failed");
            printError((std::wstring(direction) + L" request").c_str(), error);
        }
    }
    return accepted;
}

// Request capture first, but never wait for its activation before playback.
void requestCaptureFirst(IMMDeviceEnumerator* enumerator, const GUID& target, Trace& trace) {
    trace.mark(L"Capture endpoint lookup begin");
    std::vector<ComPtr<IMMDevice>> capture;
    try {
        capture = endpoints(enumerator, target, eCapture);
        trace.mark(L"Capture endpoint lookup complete");
    } catch (const winrt::hresult_error& error) {
        printError(L"Capture lookup", error);
    }
    inspectEndpoints(capture, L"Capture inspection");
    if (capture.empty())
        std::wcout << L"No matching capture endpoints available; continuing with playback.\n" << std::flush;
    else if (!requestEndpoints(enumerator, capture, L"Capture", true, trace))
        std::wcout << L"No capture request accepted; continuing with playback.\n" << std::flush;
}

bool connectAudioFirst(unsigned long long target, Trace& trace) {
    const auto audioStarted = Clock::now();
    trace.mark(L"Audio preparation begin: capture request, playback request, playback activation");
    const auto targetContainer = container(target, trace);
    ComPtr<IMMDeviceEnumerator> enumerator;
    check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   IID_PPV_ARGS(&enumerator)));
    const auto audio = endpoints(enumerator.Get(), targetContainer, eRender);
    if (audio.empty()) throw std::runtime_error("No matching playback endpoint; cannot prepare audio before GATT.");
    inspectEndpoints(audio, L"Playback inspection", true);
    // Preserve the original HFP-first experiment: capture is best effort and
    // playback is requested immediately, without waiting for capture activation.
    requestCaptureFirst(enumerator.Get(), targetContainer, trace);
    trace.mark(L"Playback reconnect requests begin");
    if (!requestEndpoints(enumerator.Get(), audio, L"Render", true, trace))
        throw std::runtime_error("All playback reconnect requests failed; GATT maintenance not requested.");

    trace.mark(L"Playback activation wait begin (up to 30 seconds)");
    const auto waitStarted = Clock::now();
    const auto waitDeadline = waitStarted + std::chrono::seconds(30);
    bool playbackActive = active(endpoints(enumerator.Get(), targetContainer, eRender));
    while (!playbackActive && Clock::now() < waitDeadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        playbackActive = active(endpoints(enumerator.Get(), targetContainer, eRender));
    }
    const auto finished = Clock::now();
    std::wcout << L"Audio activation loop elapsed: " << std::dec
               << std::chrono::duration_cast<std::chrono::milliseconds>(finished - waitStarted).count()
               << L" ms; total audio preparation: "
               << std::chrono::duration_cast<std::chrono::milliseconds>(finished - audioStarted).count()
               << L" ms; playback " << (playbackActive ? L"active" : L"not active") << L'\n' << std::flush;
    trace.mark(playbackActive ? L"Playback active; proceeding to GATT MaintainConnection"
                             : L"Playback activation failed; GATT maintenance not requested");
    return playbackActive;
}

bool printEndpointInventory(unsigned long long target, Trace& trace) {
    using namespace winrt::Windows::Devices::Bluetooth;
    bool audioComplete = false;
    std::wcout << L"\nWindows audio endpoints (all states, playback and microphone):\n" << std::flush;
    try {
        inspectAudioEndpoints(target, trace);
        audioComplete = true;
    } catch (const winrt::hresult_error& error) { printError(L"Audio inventory", error); }
    catch (const std::exception& error) { std::cerr << "Audio inventory: " << error.what() << '\n'; }

    // Do not gate inventory on audio activation or the maintained-session wait:
    // cached attributes and independent discovery may still provide useful data.
    auto bluetooth = BluetoothLEDevice::FromBluetoothAddressAsync(target).get();
    if (!bluetooth) {
        std::wcout << L"GATT inventory unavailable: Windows cannot resolve the LE address.\n";
        return false;
    }
    CloseOnExit closeDevice{ bluetooth };
    std::wcout << L"\nLE device: " << bluetooth.Name().c_str()
               << L"\nLE ID: " << bluetooth.DeviceId().c_str() << L'\n' << std::flush;
    try { printGattAttributes(bluetooth, BluetoothCacheMode::Cached, trace); }
    catch (const winrt::hresult_error& error) { printError(L"Cache-preferred GATT inventory", error); }
    bool liveComplete = false;
    try { liveComplete = printGattAttributes(bluetooth, BluetoothCacheMode::Uncached, trace); }
    catch (const winrt::hresult_error& error) { printError(L"Live GATT inventory", error); }
    std::wcout << L"\nInventory summary: audio " << (audioComplete ? L"enumerated" : L"unavailable/incomplete")
               << L"; live GATT " << (liveComplete ? L"enumerated" : L"unavailable/incomplete") << L'\n'
               << L"A failed GATT query does not mean the device has zero services.\n" << std::flush;
    return audioComplete && liveComplete;
}

int wmain(int argc, wchar_t** argv) {
    // Windows' default C locale cannot print some device-name characters.
    // Keep stdout wide throughout; UTF-16 mode also supports redirected output.
    if (_setmode(_fileno(stdout), _O_U16TEXT) == -1) {
        std::cerr << "FAIL: Cannot configure Unicode output.\n";
        return 1;
    }
    if (argc != 2 && argc != 3) {
        std::wcerr << L"Usage: spike.exe list | info ADDRESS | endpoints ADDRESS | connect ADDRESS | connect-hfp-first ADDRESS | disconnect ADDRESS | toggle ADDRESS\n";
        return 1;
    }
    const auto started = Clock::now();
    try {
        const std::wstring command = argv[1];
        if (command != L"list" && command != L"info" && command != L"endpoints" && command != L"connect" && command != L"connect-hfp-first" && command != L"disconnect" && command != L"toggle")
            throw std::runtime_error("Unknown command.");
        if ((command == L"list") != (argc == 2)) throw std::runtime_error("Invalid argument count.");
        const auto target = command == L"list" ? 0ULL : address(argv[2]);
        Deadline deadline(std::chrono::seconds(command == L"list" ? 30 : 120));
        Trace trace(started);
        trace.mark(L"COM initialization begin");
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        trace.mark(L"COM initialization complete");
        if (command == L"endpoints") return printEndpointInventory(target, trace) ? 0 : 1;
        if (command == L"info") {
            // Classic inspection must not prevent discovery of an LE-only peer.
            try { printDeviceInformation(target, trace); }
            catch (const winrt::hresult_error& error) { printError(L"Classic device information", error); }
            catch (const std::exception& error) { std::cerr << "Classic device information: " << error.what() << '\n'; }
        }
        if (command == L"list") {
            using namespace winrt::Windows::Devices;
            trace.mark(L"BLE device enumeration begin");
            auto devices = Enumeration::DeviceInformation::FindAllAsync(
                Bluetooth::BluetoothLEDevice::GetDeviceSelector(),
                { L"System.Devices.Aep.DeviceAddress", L"System.Devices.Aep.IsConnected" },
                Enumeration::DeviceInformationKind::AssociationEndpoint).get();
            trace.mark(L"BLE device enumeration complete");
            for (const auto& device : devices) {
                printProperty(device.Properties().TryLookup(L"System.Devices.Aep.DeviceAddress"));
                std::wcout << L"  " << device.Name().c_str() << L"\n  LE ID: " << device.Id().c_str()
                           << L"\n  Connected: ";
                printProperty(device.Properties().TryLookup(L"System.Devices.Aep.IsConnected"));
                std::wcout << L'\n';
            }
            if (devices.Size() == 0) std::wcout << L"No Bluetooth LE devices found. Pair/discover the LE endpoint first.\n";
            return 0;
        }
        if (command == L"connect-hfp-first")
            std::wcout << L"Using capture-first audio preparation followed by BLE GATT, as with connect.\n";
        return runGattCommand(target, command, trace) ? 0 : 1;

        /* Previous classic Bluetooth audio dispatch, retained for comparison.
        trace.mark(L"Paired-device enumeration begin");
        auto devices = paired();
        trace.mark(L"Paired-device enumeration complete");
        if (command == L"list") {
            for (const auto& device : devices)
                std::wcout << std::hex << std::setfill(L'0') << std::setw(12)
                           << device.Address.ullLong << L"  " << device.szName << L'\n';
            if (devices.empty()) std::wcout << L"No paired classic Bluetooth devices found.\n";
            return 0;
        }
        bool found = false;
        for (const auto& device : devices) if (device.Address.ullLong == target) found = true;
        if (!found) throw std::runtime_error("Target is not paired/remembered. Pair it in Windows Settings first.");
        auto targetContainer = container(target, trace);
        trace.mark(L"Container lookup complete; audio endpoint lookup begin");
        ComPtr<IMMDeviceEnumerator> enumerator;
        check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                       IID_PPV_ARGS(&enumerator)));
        if (command == L"endpoints") {
            printEndpoints(endpoints(enumerator.Get(), targetContainer, eAll));
            return 0;
        }
        auto audio = endpoints(enumerator.Get(), targetContainer);
        trace.mark(L"Audio endpoint lookup complete");
        std::wcout << std::dec << L"Matching render endpoints: " << audio.size() << L'\n' << std::flush;
        if (audio.empty()) throw std::runtime_error("No matching render endpoint. Check pairing and the audio driver.");
        const bool hfpFirst = command == L"connect-hfp-first";
        const bool connect = command == L"connect" || hfpFirst || (command == L"toggle" && !active(audio));
        if (hfpFirst) {
            inspectEndpoints(audio, L"Render inspection", true);
            requestCaptureFirst(enumerator.Get(), targetContainer, trace);
        }
        std::wcout << (connect ? L"Requesting reconnect...\n" : L"Requesting disconnect...\n") << std::flush;
        if (!requestEndpoints(enumerator.Get(), audio, L"Render", connect, trace))
            throw std::runtime_error("All render endpoint requests failed.");
        trace.mark(L"Endpoint-state polling begin");
        while (active(endpoints(enumerator.Get(), targetContainer)) != connect)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        trace.mark(L"Requested endpoint state observed");
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
        std::wcout << L"Observed render endpoint " << (connect ? L"active" : L"inactive")
                   << L" after " << std::dec << elapsed << L" ms.\n"
                   << (connect ? L"Now verify laptop audio plays through the AirPods.\n"
                               : L"Now start iPhone playback to verify reclamation.\n");
        return 0;
        */
    } catch (const winrt::hresult_error& error) {
        printError(L"FAIL", error);
    } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; }
    return 1;
}

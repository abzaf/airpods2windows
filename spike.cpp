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
    Deadline() : worker([this] {
        std::unique_lock<std::mutex> lock(mutex);
        if (!changed.wait_for(lock, std::chrono::seconds(30), [this] { return done; })) {
            std::cerr << "FAIL: 30-second deadline exceeded; driver request may still complete.\n" << std::flush;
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

int wmain(int argc, wchar_t** argv) {
    // Windows' default C locale cannot print some device-name characters.
    // Keep stdout wide throughout; UTF-16 mode also supports redirected output.
    if (_setmode(_fileno(stdout), _O_U16TEXT) == -1) {
        std::cerr << "FAIL: Cannot configure Unicode output.\n";
        return 1;
    }
    if (argc != 2 && argc != 3) {
        std::wcerr << L"Usage: spike.exe list | status ADDRESS | endpoints ADDRESS | connect ADDRESS | "
                   << L"connect-hfp-first ADDRESS | disconnect ADDRESS | toggle ADDRESS\n";
        return 1;
    }
    const auto started = Clock::now();
    try {
        const std::wstring command = argv[1];
        if (command != L"list" && command != L"status" && command != L"endpoints" &&
            command != L"connect" && command != L"connect-hfp-first" &&
            command != L"disconnect" && command != L"toggle")
            throw std::runtime_error("Unknown command.");
        if ((command == L"list") != (argc == 2)) throw std::runtime_error("Invalid argument count.");
        const auto target = command == L"list" ? 0ULL : address(argv[2]);
        Deadline deadline;
        Trace trace(started);
        trace.mark(L"COM initialization begin");
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        trace.mark(L"COM initialization complete");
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
        const bool initiallyActive = active(audio);
        if (command == L"status") {
            std::wcout << L"Playback endpoint: " << (initiallyActive ? L"active" : L"inactive")
                       << L'\n' << std::flush;
            return 0;
        }
        if (audio.empty()) throw std::runtime_error("No matching render endpoint. Check pairing and the audio driver.");

        const bool hfpFirst = command == L"connect-hfp-first";
        const bool connect = command == L"toggle" ? !initiallyActive : command != L"disconnect";
        if (initiallyActive == connect) {
            trace.mark(L"Playback already in the requested state; no request sent");
        } else {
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
        }
        trace.mark(L"Requested endpoint state observed");
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
        std::wcout << L"Observed render endpoint " << (connect ? L"active" : L"inactive")
                   << L" after " << std::dec << elapsed << L" ms.\n"
                   << (connect ? L"Now verify laptop audio plays through the AirPods.\n"
                               : L"Now start iPhone playback to verify reclamation.\n");
        return 0;
    } catch (const winrt::hresult_error& error) {
        printError(L"FAIL", error);
    } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; }
    return 1;
}

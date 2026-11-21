// Standalone Windows 11 C++/WinRT BLE advertisement inspector. See README.md.
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <devicetopology.h>
#include <functiondiscoverykeys_devpkey.h>
#include <ks.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Storage.Streams.h>
#include <chrono>
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cwctype>
#include <fcntl.h>
#include <iomanip>
#include <io.h>
#include <iostream>
#include <memory>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "WindowsApp.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Uuid.lib")

using namespace winrt::Windows::Devices::Bluetooth;
using namespace winrt::Windows::Devices::Bluetooth::Advertisement;
using winrt::Windows::Foundation::Metadata::ApiInformation;
using Clock = std::chrono::steady_clock;
using Microsoft::WRL::ComPtr;
using winrt::check_hresult;

unsigned long long parseAddress(const std::wstring& input) {
    std::wstring digits;
    for (auto c : input) {
        if (c == L':' || c == L'-') continue;
        if (!iswxdigit(c)) throw std::runtime_error("Address must contain 12 hex digits.");
        digits += c;
    }
    if (digits.size() != 12) throw std::runtime_error("Address must contain 12 hex digits.");
    return std::stoull(digits, nullptr, 16);
}

const wchar_t* addressType(BluetoothAddressType type) {
    switch (type) {
    case BluetoothAddressType::Public: return L"Public";
    case BluetoothAddressType::Random: return L"Random";
    case BluetoothAddressType::Unspecified: return L"Unspecified";
    default: return L"Unknown";
    }
}

const wchar_t* advertisementType(BluetoothLEAdvertisementType type) {
    switch (type) {
    case BluetoothLEAdvertisementType::ConnectableUndirected: return L"ConnectableUndirected";
    case BluetoothLEAdvertisementType::ConnectableDirected: return L"ConnectableDirected";
    case BluetoothLEAdvertisementType::ScannableUndirected: return L"ScannableUndirected";
    case BluetoothLEAdvertisementType::NonConnectableUndirected: return L"NonConnectableUndirected";
    case BluetoothLEAdvertisementType::ScanResponse: return L"ScanResponse";
    case BluetoothLEAdvertisementType::Extended: return L"Extended";
    default: return L"Unknown";
    }
}

// DataReader copies the payload bytes into an owned vector for hex output.
void printBytes(std::wostream& out, const winrt::Windows::Storage::Streams::IBuffer& buffer) {
    using winrt::Windows::Storage::Streams::DataReader;
    std::vector<uint8_t> bytes(buffer.Length());
    if (!bytes.empty()) DataReader::FromBuffer(buffer).ReadBytes(bytes);
    out << std::dec << bytes.size() << L" bytes:" << std::hex << std::setfill(L'0');
    for (auto byte : bytes) out << L' ' << std::setw(2) << static_cast<unsigned>(byte);
    out << std::dec;
}

// PHY metadata is present only in newer SDKs/Windows versions. Both checks are
// needed: requires handles older headers; ApiInformation handles older Windows.
template<typename Event>
void printPhy(std::wostream& out, const Event& event) {
    constexpr auto eventClass = L"Windows.Devices.Bluetooth.Advertisement.BluetoothLEAdvertisementReceivedEventArgs";
    if constexpr (requires { event.PrimaryPhy(); event.SecondaryPhy(); }) {
        if (ApiInformation::IsPropertyPresent(eventClass, L"PrimaryPhy") &&
            ApiInformation::IsPropertyPresent(eventClass, L"SecondaryPhy")) {
            out << L"  Primary PHY (enum): " << static_cast<int>(event.PrimaryPhy())
                << L"\n  Secondary PHY (enum): " << static_cast<int>(event.SecondaryPhy()) << L'\n';
            return;
        }
    }
    out << L"  PHY metadata: unavailable in this SDK/Windows version\n";
}

void printAdvertisement(std::wostream& out, const BluetoothLEAdvertisementReceivedEventArgs& event) {
    auto advertisement = event.Advertisement();
    const auto ticks = event.Timestamp().time_since_epoch().count();
    ULARGE_INTEGER time{};
    time.QuadPart = static_cast<unsigned long long>(ticks);
    FILETIME fileTime{ time.LowPart, time.HighPart };
    SYSTEMTIME utc{};
    out << std::boolalpha << L"  Timestamp ticks (100 ns since 1601 UTC): " << ticks << L'\n';
    if (FileTimeToSystemTime(&fileTime, &utc)) {
        out << L"  Timestamp UTC: " << std::setfill(L'0') << std::setw(4) << utc.wYear
            << L'-' << std::setw(2) << utc.wMonth << L'-' << std::setw(2) << utc.wDay
            << L'T' << std::setw(2) << utc.wHour << L':' << std::setw(2) << utc.wMinute
            << L':' << std::setw(2) << utc.wSecond << L'.' << std::setw(3) << utc.wMilliseconds << L"Z\n";
    }
    out << L"  Address: " << std::hex << std::setfill(L'0') << std::setw(12)
        << event.BluetoothAddress() << std::dec
        << L"\n  Address type: " << addressType(event.BluetoothAddressType())
        << L"\n  Advertisement type: " << advertisementType(event.AdvertisementType())
        << L" (" << static_cast<int>(event.AdvertisementType()) << L')'
        << L"\n  RSSI: " << event.RawSignalStrengthInDBm() << L" dBm"
        << L"\n  Connectable: " << event.IsConnectable()
        << L"\n  Scannable: " << event.IsScannable()
        << L"\n  Directed: " << event.IsDirected()
        << L"\n  Scan response: " << event.IsScanResponse()
        << L"\n  Anonymous: " << event.IsAnonymous() << L'\n';
    if (auto power = event.TransmitPowerLevelInDBm())
        out << L"  Transmit power: " << power.Value() << L" dBm\n";
    else out << L"  Transmit power: not supplied\n";
    printPhy(out, event);
    out << L"  Local name: " << (advertisement.LocalName().empty() ? L"(not supplied)" : advertisement.LocalName().c_str())
        << L"\n  Advertisement flags: ";
    if (auto flags = advertisement.Flags()) out << L"0x" << std::hex << static_cast<unsigned>(flags.Value()) << std::dec;
    else out << L"(not supplied)";
    out << L"\n  Advertised service UUIDs: " << advertisement.ServiceUuids().Size() << L'\n';
    for (const auto& uuid : advertisement.ServiceUuids())
        out << L"    " << winrt::to_hstring(uuid).c_str() << L'\n';
    out << L"  Manufacturer sections: " << advertisement.ManufacturerData().Size() << L'\n';
    for (const auto& data : advertisement.ManufacturerData()) {
        out << L"    Company ID: 0x" << std::hex << std::setw(4) << data.CompanyId() << std::dec
            << (data.CompanyId() == 0x004c ? L" (Apple; not proof this is your AirPods)" : L"") << L"\n    ";
        printBytes(out, data.Data());
        out << L'\n';
    }
    // Includes service data, names, flags, and any unknown/vendor-specific AD
    // types. These sections intentionally overlap the decoded fields above.
    out << L"  All raw AD sections: " << advertisement.DataSections().Size() << L'\n';
    for (const auto& section : advertisement.DataSections()) {
        out << L"    AD type 0x" << std::hex << std::setw(2) << static_cast<unsigned>(section.DataType()) << std::dec << L": ";
        printBytes(out, section.Data());
        out << L'\n';
    }
}

// BEGIN PURE PODS LOGIC -- byte offsets exclude the two-byte company ID.
// Layout facts: AirPodsDesktop Source/Core/AppleCP.{h,cpp}; see README sources.
struct PodsReport {
    uint16_t model = 0;
    uint8_t color = 0, lidCounter = 0;
    bool fromLeft = false, bothInCase = false, lidOpen = false;
    std::array<std::optional<int>, 3> battery; // left, right, case; approximate percent
    std::array<bool, 3> charging{};
    std::array<bool, 2> inEar{};
};

const wchar_t* modelName(uint16_t model) {
    switch (model) {
    case 0x2002: return L"AirPods 1";
    case 0x200f: return L"AirPods 2";
    case 0x2013: return L"AirPods 3";
    case 0x2019: return L"AirPods 4";
    case 0x201b: return L"AirPods 4 ANC";
    case 0x200e: return L"AirPods Pro";
    case 0x2014: return L"AirPods Pro 2";
    case 0x2024: return L"AirPods Pro 2 USB-C";
    case 0x2027: return L"AirPods Pro 3";
    case 0x200a: return L"AirPods Max";
    case 0x201f: return L"AirPods Max USB-C";
    case 0x2012: return L"Beats Fit Pro";
    default: return L"Unknown model; field layout unverified";
    }
}

std::optional<PodsReport> decodePods(const std::vector<uint8_t>& data) {
    // Decode only the established 27-byte 07/19 format. Other 07 variants,
    // including the previously observed 07/11, must not be read at these offsets.
    if (data.size() != 27 || data[0] != 0x07 || data[1] != 0x19 || data[2] != 0x01) return std::nullopt;
    PodsReport report;
    report.model = static_cast<uint16_t>(data[3] | (static_cast<unsigned>(data[4]) << 8));
    report.color = data[9];
    report.fromLeft = (data[5] & 0x20) != 0;
    report.bothInCase = (data[5] & 0x04) != 0;
    report.lidOpen = (data[8] & 0x08) == 0;
    report.lidCounter = data[8] & 0x07;
    const size_t current = report.fromLeft ? 0 : 1, other = 1 - current;
    const auto percent = [](unsigned nibble) -> std::optional<int> {
        return nibble <= 10 ? std::optional<int>(static_cast<int>(nibble * 10)) : std::nullopt;
    };
    report.battery[current] = percent(data[6] & 0x0f);
    report.battery[other] = percent(data[6] >> 4);
    report.battery[2] = percent(data[7] & 0x0f);
    report.charging[current] = (data[7] & 0x10) != 0;
    report.charging[other] = (data[7] & 0x20) != 0;
    report.charging[2] = (data[7] & 0x40) != 0;
    // Ear bits can be set while charging; suppress those contradictory readings.
    report.inEar[current] = !report.charging[current] && (data[5] & 0x02) != 0;
    report.inEar[other] = !report.charging[other] && (data[5] & 0x08) != 0;
    return report;
}

struct PairSide {
    std::optional<int> battery;
    Clock::time_point batterySeen{}, statusSeen{};
    bool hasStatus = false, direct = false, charging = false, inEar = false;
};

struct PairState {
    std::optional<uint8_t> color;
    std::array<PairSide, 3> sides;
    std::set<unsigned long long> contributors;
    size_t conflicts = 0;
    // Membership is explicit: never merge different advertisers by model/RSSI.
    bool merge(unsigned long long address, const PodsReport& report,
               const std::set<unsigned long long>& members, Clock::time_point now) {
        if (!members.contains(address)) return false;
        if (report.model != 0x2027 || (color && *color != report.color)) {
            ++conflicts;
            return false;
        }
        color = report.color;
        contributors.insert(address);
        for (size_t i = 0; i < sides.size(); ++i) {
            auto& side = sides[i];
            const bool direct = i == 2 || (i == 0) == report.fromLeft;
            const bool freshDirect = side.hasStatus && side.direct &&
                now - side.statusSeen <= std::chrono::seconds(15);
            // Unknown values do not overwrite an earlier known battery. Its
            // original timestamp remains, so old battery data still expires.
            if (report.battery[i] && (direct || !freshDirect || !side.battery ||
                now - side.batterySeen > std::chrono::seconds(15))) {
                side.battery = report.battery[i];
                side.batterySeen = now;
            }
            if (!direct && freshDirect) continue;
            if (i == 2 && !report.battery[i]) continue;
            side.statusSeen = now;
            side.hasStatus = true;
            side.direct = direct;
            side.charging = report.charging[i];
            side.inEar = i < 2 ? report.inEar[i] : false;
        }
        return true;
    }
};
// END PURE PODS LOGIC

void printReport(std::wostream& out, const PodsReport& report) {
    out << std::boolalpha << modelName(report.model) << L" (0x" << std::hex
        << std::setw(4) << std::setfill(L'0') << report.model << std::dec << L"), color="
        << static_cast<unsigned>(report.color) << L", reporting ear=" << (report.fromLeft ? L"left" : L"right") << L'\n';
    const wchar_t* names[] = { L"Left", L"Right", L"Case" };
    for (size_t i = 0; i < 3; ++i) {
        out << L"  " << names[i] << L": battery=";
        if (report.battery[i]) out << L'~' << *report.battery[i] << L'%';
        else out << L"unknown";
        out << L", charging=" << report.charging[i];
        if (i < 2) out << L", in-ear=" << report.inEar[i];
        out << L'\n';
    }
    out << L"  Both in case=" << report.bothInCase << L", lid open=" << report.lidOpen
        << L", lid counter=" << static_cast<unsigned>(report.lidCounter) << L'\n';
}

void printPair(std::wostream& out, const PairState& pair, Clock::time_point now) {
    out << L"Merged pair (user-supplied membership; not authenticated): "
        << pair.contributors.size() << L" observed member address(es), conflicts=" << pair.conflicts << L'\n';
    const wchar_t* names[] = { L"Left", L"Right", L"Case" };
    for (size_t i = 0; i < 3; ++i) {
        const auto& side = pair.sides[i];
        out << L"  " << names[i] << L": battery=";
        if (side.battery && now - side.batterySeen <= std::chrono::seconds(15)) out << L'~' << *side.battery << L'%';
        else out << L"unknown/stale";
        if (side.hasStatus && now - side.statusSeen <= std::chrono::seconds(15)) {
            out << L", charging=" << std::boolalpha << side.charging;
            if (i < 2) out << L", in-ear=" << side.inEar << (side.direct ? L" (direct)" : L" (relayed)");
        } else out << L", state=unknown/stale";
        out << L'\n';
    }
}

struct AddressObservation {
    PodsReport latest;
    Clock::time_point first{}, last{};
    size_t count = 0;
    int rssi = 0;
};

struct UnsupportedObservation {
    size_t count = 0;
    Clock::time_point last{};
    std::vector<uint8_t> bytes;
};

struct ScanState {
    std::mutex mutex;
    std::condition_variable changed;
    Clock::time_point started = Clock::now();
    size_t received = 0, printed = 0, errors = 0;
    bool stopped = false;
    BluetoothError stopError = BluetoothError::Success;
    std::map<unsigned long long, AddressObservation> addresses;
    std::set<unsigned long long> members;
    PairState pair;
    size_t unsupportedPods = 0;
    std::map<unsigned long long, UnsupportedObservation> unsupportedAddresses;
};

// Capture-first audio reconnect helpers transferred from spike.cpp.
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
    explicit Deadline(std::chrono::seconds limit, const char* phase = "Audio reconnect") : worker([this, limit, phase] {
        std::unique_lock<std::mutex> lock(mutex);
        if (!changed.wait_for(lock, limit, [this] { return done; })) {
            std::cerr << "FAIL: " << phase << " exceeded its " << limit.count()
                      << "-second deadline; a Windows operation may still complete.\n" << std::flush;
            ExitProcess(2);
        }
    }) {}
    ~Deadline() {
        { std::lock_guard<std::mutex> lock(mutex); done = true; }
        changed.notify_one();
        worker.join();
    }
};

const wchar_t* pairingStatusName(winrt::Windows::Devices::Enumeration::DevicePairingResultStatus status) {
    using S = winrt::Windows::Devices::Enumeration::DevicePairingResultStatus;
    switch (status) {
    case S::Paired: return L"Paired";
    case S::AlreadyPaired: return L"AlreadyPaired";
    case S::NotReadyToPair: return L"NotReadyToPair";
    case S::NotPaired: return L"NotPaired";
    case S::ConnectionRejected: return L"ConnectionRejected";
    case S::TooManyConnections: return L"TooManyConnections";
    case S::HardwareFailure: return L"HardwareFailure";
    case S::AuthenticationTimeout: return L"AuthenticationTimeout";
    case S::AuthenticationNotAllowed: return L"AuthenticationNotAllowed";
    case S::AuthenticationFailure: return L"AuthenticationFailure";
    case S::NoSupportedProfiles: return L"NoSupportedProfiles";
    case S::ProtectionLevelCouldNotBeMet: return L"ProtectionLevelCouldNotBeMet";
    case S::AccessDenied: return L"AccessDenied";
    case S::InvalidCeremonyData: return L"InvalidCeremonyData";
    case S::PairingCanceled: return L"PairingCanceled";
    case S::OperationAlreadyInProgress: return L"OperationAlreadyInProgress";
    case S::RequiredHandlerNotRegistered: return L"RequiredHandlerNotRegistered";
    case S::RejectedByHandler: return L"RejectedByHandler";
    case S::RemoteDeviceHasAssociation: return L"RemoteDeviceHasAssociation";
    case S::Failed: return L"Failed";
    default: return L"Unknown";
    }
}

struct PairingDiscovery {
    std::mutex mutex;
    std::condition_variable changed;
    winrt::Windows::Devices::Enumeration::DeviceInformation device{ nullptr };
    bool stopped = false, ambiguous = false, callbackFailed = false;
};

struct StopDeviceDiscovery {
    winrt::Windows::Devices::Enumeration::DeviceWatcher watcher;
    ~StopDeviceDiscovery() noexcept {
        using winrt::Windows::Devices::Enumeration::DeviceWatcherStatus;
        try {
            const auto status = watcher.Status();
            if (status == DeviceWatcherStatus::Started || status == DeviceWatcherStatus::EnumerationCompleted)
                watcher.Stop();
        } catch (...) {}
    }
};

winrt::Windows::Devices::Enumeration::DeviceInformation findPairingDevice(
    unsigned long long target, Trace& trace) {
    using namespace winrt::Windows::Devices::Enumeration;
    const auto selector = BluetoothDevice::GetDeviceSelectorFromBluetoothAddress(target);
    trace.mark(L"Windows device enumeration: checking registered/discovered target");
    DeviceInformation known{ nullptr };
    // A registered Bluetooth ID lets us read pairing immediately rather than
    // waiting for a full FindAllAsync inquiry. Unknown targets use live discovery.
    try {
        if (auto bluetooth = BluetoothDevice::FromBluetoothAddressAsync(target).get()) {
            known = DeviceInformation::CreateFromIdAsync(bluetooth.DeviceId(),
                { L"System.Devices.Aep.IsPaired", L"System.Devices.Aep.CanPair" },
                DeviceInformationKind::AssociationEndpoint).get();
        }
    } catch (const winrt::hresult_error& error) {
        const auto code = error.code().value;
        if (code != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && code != HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) throw;
        trace.mark(L"Target has no registered Bluetooth ID; switching to Windows device discovery");
    }
    if (known && (known.Pairing().IsPaired() || known.Pairing().CanPair())) return known;

    auto state = std::make_shared<PairingDiscovery>();
    state->device = known;
    auto watcher = DeviceInformation::CreateWatcher(selector,
        { L"System.Devices.Aep.IsPaired", L"System.Devices.Aep.CanPair" },
        DeviceInformationKind::AssociationEndpoint);
    auto added = watcher.Added(winrt::auto_revoke, [state](auto const&, const DeviceInformation& device) {
        std::lock_guard lock(state->mutex);
        try {
            if (state->device && state->device.Id() != device.Id()) state->ambiguous = true;
            else state->device = device;
        } catch (...) { state->callbackFailed = true; }
        state->changed.notify_all();
    });
    auto updated = watcher.Updated(winrt::auto_revoke, [state](auto const&, const DeviceInformationUpdate& update) {
        std::lock_guard lock(state->mutex);
        try { if (state->device && state->device.Id() == update.Id()) state->device.Update(update); }
        catch (...) { state->callbackFailed = true; }
        state->changed.notify_all();
    });
    auto removed = watcher.Removed(winrt::auto_revoke, [state](auto const&, const DeviceInformationUpdate& update) {
        std::lock_guard lock(state->mutex);
        try { if (state->device && state->device.Id() == update.Id()) state->device = nullptr; }
        catch (...) { state->callbackFailed = true; }
        state->changed.notify_all();
    });
    auto stopped = watcher.Stopped(winrt::auto_revoke, [state](auto const&, auto const&) {
        std::lock_guard lock(state->mutex);
        state->stopped = true;
        state->changed.notify_all();
    });
    StopDeviceDiscovery stop{ watcher };
    trace.mark(L"Target not ready: discovering for up to 30 seconds; put it in Bluetooth pairing mode");
    watcher.Start();
    winrt::hstring id;
    {
        std::unique_lock lock(state->mutex);
        state->changed.wait_for(lock, std::chrono::seconds(30), [&] {
            return state->stopped || state->ambiguous || state->callbackFailed ||
                (state->device && (state->device.Pairing().IsPaired() || state->device.Pairing().CanPair()));
        });
        if (state->ambiguous) throw std::runtime_error("Multiple Windows endpoints matched the target; refusing ambiguous pairing.");
        if (state->callbackFailed) throw std::runtime_error("Windows device discovery callback failed.");
        if (state->stopped) throw std::runtime_error("Windows device discovery stopped before the target became ready.");
        if (!state->device ||
            (!state->device.Pairing().IsPaired() && !state->device.Pairing().CanPair()))
            throw std::runtime_error("Target not discoverable/pairable within 30 seconds. Check its address and pairing mode.");
        id = state->device.Id();
    }
    // Return a fresh object, separate from the watcher callback's mutable object.
    return DeviceInformation::CreateFromIdAsync(id, {}, DeviceInformationKind::AssociationEndpoint).get();
}

struct PairedDeviceChoice {
    unsigned long long address;
    winrt::hstring id, name;
};

std::vector<PairedDeviceChoice> enumeratePairedDevices() {
    using namespace winrt::Windows::Devices::Enumeration;
    Trace trace(Clock::now());
    Deadline deadline(std::chrono::seconds(30), "Paired device enumeration");
    trace.mark(L"Enumerating paired classic Bluetooth devices through Windows.Devices.Enumeration");
    auto devices = DeviceInformation::FindAllAsync(
        BluetoothDevice::GetDeviceSelectorFromPairingState(true),
        { L"System.Devices.Aep.DeviceAddress", L"System.Devices.Aep.IsPaired" },
        DeviceInformationKind::AssociationEndpoint).get();
    std::vector<PairedDeviceChoice> choices;
    for (const auto& device : devices) {
        if (!device.Pairing().IsPaired()) continue;
        auto property = device.Properties().TryLookup(L"System.Devices.Aep.DeviceAddress");
        auto value = property ? property.try_as<winrt::Windows::Foundation::IPropertyValue>() : nullptr;
        if (!value || value.Type() != winrt::Windows::Foundation::PropertyType::String) {
            std::wcout << L"Paired device has no usable address: " << device.Name().c_str() << L'\n';
            continue;
        }
        try {
            const auto address = parseAddress(value.GetString().c_str());
            choices.push_back({ address, device.Id(), device.Name() });
        } catch (const std::exception&) {
            std::wcout << L"Paired device has an invalid address: " << device.Name().c_str() << L'\n';
        }
    }
    std::sort(choices.begin(), choices.end(), [](const auto& left, const auto& right) {
        return left.address < right.address;
    });
    trace.mark(L"Paired classic Bluetooth enumeration complete");
    std::wcout << L"Paired devices with usable addresses: " << choices.size() << L'\n';
    for (size_t i = 0; i < choices.size(); ++i) {
        std::wcout << std::dec << i + 1 << L") " << choices[i].name.c_str()
                   << L"\n   Address: " << std::hex << std::setfill(L'0') << std::setw(12) << choices[i].address
                   << std::dec << L"\n   Windows ID: " << choices[i].id.c_str() << L'\n';
    }
    if (choices.empty()) std::wcout << L"No paired classic Bluetooth devices available. Pair one in Windows Settings,"
        L" or use --device ADDRESS to attempt pairing a known target.\n";
    std::wcout << std::flush;
    return choices;
}

std::optional<PairedDeviceChoice> choosePairedDevice(const std::vector<PairedDeviceChoice>& choices) {
    if (choices.empty()) throw std::runtime_error("No paired device can be selected; advertisement watcher not started.");
    for (;;) {
        std::wcout << L"Select device number (1-" << choices.size() << L", 0 to cancel): " << std::flush;
        std::wstring input;
        if (!std::getline(std::wcin, input)) {
            std::wcout << L"\nSelection canceled (no input). Use --list-devices and --device ADDRESS for noninteractive runs.\n";
            return std::nullopt;
        }
        if (input.empty() || input.find_first_not_of(L"0123456789") != std::wstring::npos) {
            std::wcout << L"Enter a device number.\n";
            continue;
        }
        try {
            const auto index = std::stoull(input);
            if (index == 0) {
                std::wcout << L"Selection canceled; advertisement watcher not started.\n";
                return std::nullopt;
            }
            if (index <= choices.size()) return choices[static_cast<size_t>(index - 1)];
        } catch (const std::exception&) {}
        std::wcout << L"Number is outside the listed range.\n";
    }
}

bool ensurePaired(unsigned long long target, Trace& trace, const winrt::hstring& selectedId = {}) {
    using namespace winrt::Windows::Devices::Enumeration;
    // Preserve the exact selected Windows endpoint rather than choosing by name
    // or re-resolving an address against a potentially different local adapter.
    auto device = selectedId.empty() ? findPairingDevice(target, trace)
        : DeviceInformation::CreateFromIdAsync(selectedId,
            { L"System.Devices.Aep.IsPaired", L"System.Devices.Aep.CanPair" },
            DeviceInformationKind::AssociationEndpoint).get();
    if (!device) throw std::runtime_error("Windows device information is unavailable.");
    std::wcout << L"Pairing target: " << device.Name().c_str() << L"\nWindows device ID: " << device.Id().c_str()
               << L"\nIsPaired: " << std::boolalpha << device.Pairing().IsPaired()
               << L"; CanPair: " << device.Pairing().CanPair() << L'\n' << std::flush;
    if (device.Pairing().IsPaired()) {
        trace.mark(L"Device already paired; no pairing request needed");
        return true;
    }
    if (!device.Pairing().CanPair()) {
        trace.mark(L"Device cannot pair in its current state; advertisement watcher not started");
        return false;
    }
    // Basic DeviceInformationPairing.PairAsync is unsupported in desktop apps.
    // Custom ConfirmOnly follows Microsoft's sample: Accept acknowledges the
    // ceremony; Windows still owns the desktop consent dialog. Do not lower the
    // default protection level or accept PIN/password ceremonies implicitly.
    auto custom = device.Pairing().Custom();
    struct CeremonyState {
        std::atomic<int> kind{ -1 };
        std::atomic<long> error{ S_OK };
    };
    auto ceremony = std::make_shared<CeremonyState>();
    auto requested = custom.PairingRequested(winrt::auto_revoke,
        [ceremony](auto const&, const DevicePairingRequestedEventArgs& args) {
            try {
                ceremony->kind = static_cast<int>(args.PairingKind());
                if (args.PairingKind() == DevicePairingKinds::ConfirmOnly) args.Accept();
                else ceremony->error = E_NOTIMPL; // Reject unsupported ceremonies.
            } catch (const winrt::hresult_error& error) { ceremony->error = error.code().value; }
            catch (...) { ceremony->error = E_FAIL; }
        });
    trace.mark(L"DeviceInformation.Pairing.Custom.PairAsync begin (ConfirmOnly); complete Windows consent");
    const auto result = custom.PairAsync(DevicePairingKinds::ConfirmOnly,
                                        DevicePairingProtectionLevel::Default).get();
    std::wcout << L"Windows pairing result: " << pairingStatusName(result.Status())
               << L" (" << static_cast<int>(result.Status()) << L"), requested ceremony=" << ceremony->kind.load()
               << L", ceremony HRESULT=0x" << std::hex << static_cast<unsigned long>(ceremony->error.load())
               << std::dec << L'\n' << std::flush;
    if (FAILED(ceremony->error.load()) ||
        (result.Status() != DevicePairingResultStatus::Paired && result.Status() != DevicePairingResultStatus::AlreadyPaired)) {
        trace.mark(L"Pairing failed/canceled; advertisement watcher not started");
        return false;
    }
    // A result status is not enough: re-query Windows' current registration state.
    const auto deadline = Clock::now() + std::chrono::seconds(5);
    do {
        auto current = DeviceInformation::CreateFromIdAsync(
            device.Id(), {}, DeviceInformationKind::AssociationEndpoint).get();
        if (current && current.Pairing().IsPaired()) {
            trace.mark(L"Windows pairing verified; advertisement scanning may proceed");
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    } while (Clock::now() < deadline);
    trace.mark(L"Pairing result was successful but registration was not observed; watcher not started");
    return false;
}

GUID container(unsigned long long target, Trace& trace) {
    using namespace winrt::Windows::Devices;
    trace.mark(L"BluetoothDevice::FromBluetoothAddressAsync begin");
    auto bluetooth = Bluetooth::BluetoothDevice::FromBluetoothAddressAsync(target).get();
    trace.mark(L"BluetoothDevice::FromBluetoothAddressAsync returned");
    if (!bluetooth) throw std::runtime_error("Cannot resolve the audio device. Pair it in Windows Settings first.");
    if (!bluetooth.DeviceInformation().Pairing().IsPaired())
        throw std::runtime_error("Audio target is not paired. Pair it in Windows Settings first.");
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

// Audio reconnect is the preparation stage before standalone advertisement scanning.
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
    if (audio.empty()) throw std::runtime_error("No matching playback endpoint; cannot prepare audio before scanning.");
    inspectEndpoints(audio, L"Playback inspection", true);
    // Preserve the original HFP-first experiment: capture is best effort and
    // playback is requested immediately, without waiting for capture activation.
    requestCaptureFirst(enumerator.Get(), targetContainer, trace);
    trace.mark(L"Playback reconnect requests begin");
    if (!requestEndpoints(enumerator.Get(), audio, L"Render", true, trace))
        throw std::runtime_error("All playback reconnect requests failed; audio preparation stopped.");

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
    trace.mark(playbackActive ? L"Playback active; proceeding to advertisement scanning"
                             : L"Playback activation failed; scan will still run for diagnostics");
    return playbackActive;
}


int wmain(int argc, wchar_t** argv) {
    if (_setmode(_fileno(stdout), _O_U16TEXT) == -1) return 1;
    try {
        std::vector<std::wstring> arguments;
        std::optional<unsigned long long> audioTarget;
        std::optional<unsigned long long> deviceTarget;
        bool listDevices = false;
        for (int i = 1; i < argc; ++i) {
            const std::wstring argument = argv[i];
            if (argument == L"--connect") {
                if (audioTarget) throw std::runtime_error("--connect may be supplied only once.");
                if (++i >= argc) throw std::runtime_error("--connect requires the classic Bluetooth address.");
                audioTarget = parseAddress(argv[i]);
            } else if (argument == L"--device") {
                if (deviceTarget) throw std::runtime_error("--device may be supplied only once.");
                if (++i >= argc) throw std::runtime_error("--device requires the classic Bluetooth address.");
                deviceTarget = parseAddress(argv[i]);
            } else if (argument == L"--list-devices") {
                if (listDevices) throw std::runtime_error("--list-devices may be supplied only once.");
                listDevices = true;
            } else {
                if (argument.starts_with(L"--")) throw std::runtime_error("Unknown option.");
                arguments.push_back(argument);
            }
        }
        if (arguments.size() > 3) throw std::runtime_error("Usage: applePodsPro.exe [seconds:1-3600] [pods|all|apple|ADDRESS] [PAIR_ADDRESS,...] [--device ADDRESS | --connect ADDRESS], or applePodsPro.exe --list-devices");
        if (deviceTarget && audioTarget && *deviceTarget != *audioTarget)
            throw std::runtime_error("--device and --connect must select the same classic Bluetooth device.");
        if (!deviceTarget) deviceTarget = audioTarget;
        if (listDevices && (deviceTarget || !arguments.empty()))
            throw std::runtime_error("--list-devices cannot be combined with scan arguments, --device or --connect.");
        unsigned seconds = 30;
        if (!arguments.empty()) {
            const std::wstring input = arguments[0];
            if (input.empty() || input.find_first_not_of(L"0123456789") != std::wstring::npos)
                throw std::runtime_error("Seconds must be an integer from 1 to 3600.");
            const auto number = std::stoul(input);
            if (number < 1 || number > 3600) throw std::runtime_error("Seconds must be from 1 to 3600.");
            seconds = static_cast<unsigned>(number);
        }
        const std::wstring filter = arguments.size() >= 2 ? arguments[1] : L"pods";
        const bool podsMode = filter == L"pods";
        const bool byAddress = !podsMode && filter != L"all" && filter != L"apple";
        const auto target = byAddress ? parseAddress(filter) : 0ULL;
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        if (listDevices) {
            enumeratePairedDevices();
            return 0;
        }
        auto state = std::make_shared<ScanState>();
        if (arguments.size() == 3) {
            if (!podsMode) throw std::runtime_error("Pair membership is supported only in pods mode.");
            const std::wstring addresses = arguments[2];
            size_t begin = 0;
            do {
                const auto end = addresses.find(L',', begin);
                state->members.insert(parseAddress(addresses.substr(begin, end - begin)));
                if (end == std::wstring::npos) break;
                begin = end + 1;
            } while (true);
        }
        winrt::hstring selectedId;
        if (!deviceTarget) {
            auto selected = choosePairedDevice(enumeratePairedDevices());
            if (!selected) return 0;
            deviceTarget = selected->address;
            selectedId = selected->id;
            std::wcout << L"Selected paired device: " << selected->name.c_str() << L"; classic address "
                       << std::hex << std::setfill(L'0') << std::setw(12) << *deviceTarget << std::dec << L'\n' << std::flush;
        }
        // Pairing is a startup prerequisite for this application's selected target.
        // Enumerate Windows devices first; the BLE advertisement watcher is not yet created.
        {
            Trace trace(Clock::now());
            Deadline deadline(std::chrono::seconds(120), "Pairing/discovery");
            if (!ensurePaired(*deviceTarget, trace, selectedId)) return 1;
        }
        // All arguments have been validated before any pairing/audio request.
        // Scope the watchdog to the audio phase; ordinary scans keep their own timer.
        std::optional<bool> audioConnected;
        if (audioTarget) {
            Trace trace(Clock::now());
            Deadline deadline(std::chrono::seconds(60));
            std::wcout << L"Capture-first audio reconnect target: " << std::hex << std::setw(12)
                       << std::setfill(L'0') << *audioTarget << std::dec
                       << L"\nThis is the paired audio address, separate from BLE scan filters and pair membership.\n" << std::flush;
            audioConnected = false;
            try { audioConnected = connectAudioFirst(*audioTarget, trace); }
            catch (const winrt::hresult_error& error) { printError(L"Audio reconnect", error); }
            catch (const std::exception& error) { std::cerr << "Audio reconnect: " << error.what() << '\n'; }
            std::wcout << (*audioConnected
                ? L"Audio endpoint observed active. Verify audible routing separately.\n"
                : L"Audio reconnect failed. Continuing advertisement scan for diagnostics.\n") << std::flush;
        }
        BluetoothLEAdvertisementWatcher watcher;
        // Active scanning also requests scan responses from scannable devices;
        // it does not establish a GATT connection or pair devices.
        watcher.ScanningMode(BluetoothLEScanningMode::Active);
        watcher.AllowExtendedAdvertisements(true);
        if (podsMode) {
            // Manufacturer AD data includes the little-endian company ID, while
            // ManufacturerData.Data() below excludes it. Filter per packet.
            winrt::Windows::Storage::Streams::DataWriter prefix;
            prefix.WriteBytes(std::array<uint8_t, 3>{ 0x4c, 0x00, 0x07 });
            BluetoothLEAdvertisementFilter advertisementFilter;
            advertisementFilter.BytePatterns().Append(
                BluetoothLEAdvertisementBytePattern(0xff, 0, prefix.DetachBuffer()));
            watcher.AdvertisementFilter(advertisementFilter);
        }
        auto received = watcher.Received(winrt::auto_revoke,
            [state, filter, podsMode, byAddress, target](auto const&, const BluetoothLEAdvertisementReceivedEventArgs& event) {
                try {
                    if (podsMode) {
                        std::lock_guard lock(state->mutex);
                        ++state->received;
                        for (const auto& data : event.Advertisement().ManufacturerData()) {
                            if (data.CompanyId() != 0x004c) continue;
                            std::vector<uint8_t> bytes(data.Data().Length());
                            if (!bytes.empty()) winrt::Windows::Storage::Streams::DataReader::FromBuffer(data.Data()).ReadBytes(bytes);
                            if (bytes.empty() || bytes[0] != 0x07) continue;
                            const auto report = decodePods(bytes);
                            if (!report) {
                                ++state->unsupportedPods;
                                auto& unsupported = state->unsupportedAddresses[event.BluetoothAddress()];
                                ++unsupported.count;
                                unsupported.last = Clock::now();
                                unsupported.bytes = bytes;
                                std::wcout << L"Unsupported proximity variant from " << std::hex
                                           << std::setw(12) << std::setfill(L'0') << event.BluetoothAddress()
                                           << std::dec << L": ";
                                printBytes(std::wcout, data.Data());
                                std::wcout << L"; fields not decoded; reports at this address=" << unsupported.count;
                                if (bytes.size() == 19 && bytes[1] == 0x11 && bytes[2] == 0x06)
                                    std::wcout << L" (encrypted case-style format; decryption key unavailable)";
                                std::wcout << L'\n' << std::flush;
                                continue;
                            }
                            const auto now = Clock::now();
                            auto& observation = state->addresses[event.BluetoothAddress()];
                            if (observation.count == 0) observation.first = now;
                            observation.last = now;
                            observation.latest = *report;
                            observation.rssi = event.RawSignalStrengthInDBm();
                            ++observation.count;
                            ++state->printed;
                            std::wcout << L"\nAddress " << std::hex << std::setw(12) << std::setfill(L'0')
                                       << event.BluetoothAddress() << std::dec << L", reports=" << observation.count
                                       << L", RSSI=" << observation.rssi << L" dBm\n";
                            printReport(std::wcout, *report);
                            if (state->pair.merge(event.BluetoothAddress(), *report, state->members, now))
                                printPair(std::wcout, state->pair, now);
                            else if (state->members.contains(event.BluetoothAddress()))
                                std::wcout << L"Pair merge rejected: model is not Pro 3 or color conflicts with selected members.\n";
                            else std::wcout << L"Unassociated address; no ownership inferred from model or RSSI.\n";
                        }
                        std::wcout << std::flush;
                        return;
                    }
                    bool match = !byAddress || event.BluetoothAddress() == target;
                    if (filter == L"apple") {
                        match = false;
                        for (const auto& data : event.Advertisement().ManufacturerData())
                            if (data.CompanyId() == 0x004c) match = true;
                    }
                    std::wostringstream packet;
                    if (match) printAdvertisement(packet, event);
                    std::lock_guard lock(state->mutex);
                    ++state->received;
                    if (!match) return;
                    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - state->started).count();
                    std::wcout << L"\nAdvertisement " << ++state->printed << L" [" << ms << L" ms]\n"
                               << packet.str() << std::flush;
                } catch (const winrt::hresult_error& error) {
                    std::lock_guard lock(state->mutex);
                    ++state->errors;
                    std::wcout << L"Advertisement error HRESULT 0x" << std::hex
                               << static_cast<unsigned long>(error.code().value) << std::dec
                               << L": " << error.message().c_str() << L'\n' << std::flush;
                } catch (const std::exception& error) {
                    std::lock_guard lock(state->mutex);
                    ++state->errors;
                    std::wcout << L"Advertisement error: " << winrt::to_hstring(error.what()).c_str() << L'\n' << std::flush;
                }
            });
        auto stopped = watcher.Stopped(winrt::auto_revoke, [state](auto const&, auto const& event) {
            std::lock_guard lock(state->mutex);
            state->stopError = event.Error();
            state->stopped = true;
            state->changed.notify_all();
        });
        std::wcout << L"Scanning BLE advertisements for " << seconds << L" seconds; filter=" << filter
                   << L"\nActive scanning; extended advertisements enabled. Repeated packets are printed."
                   << L"\nSelected Windows device pairing was verified before scanning. No GATT connection is required."
                   << L"\nMissing advertised data is not proof of missing GATT services.\n" << std::flush;
        if (podsMode) {
            std::wcout << L"Filter: manufacturer AD prefix 4c 00 07; decoder: 27-byte 07 19 format."
                          L"\nBattery estimates use 10-percent steps. Pair fields expire after 15 seconds.\n";
            if (state->members.empty())
                std::wcout << L"No verified pair members supplied. Reports remain grouped by address."
                              L"\nAfter verifying addresses, use: applePodsPro.exe 30 pods ADDRESS1,ADDRESS2\n";
        }
        state->started = Clock::now();
        watcher.Start();
        {
            std::unique_lock lock(state->mutex);
            state->changed.wait_for(lock, std::chrono::seconds(seconds), [&] { return state->stopped; });
        }
        if (watcher.Status() == BluetoothLEAdvertisementWatcherStatus::Started) watcher.Stop();
        std::unique_lock lock(state->mutex);
        const bool cleanStop = state->changed.wait_for(lock, std::chrono::seconds(5), [&] { return state->stopped; });
        std::wcout << L"\nScan complete. Received=" << state->received << L", printed=" << state->printed
                   << L", packet errors=" << state->errors << L", watcher status=" << static_cast<int>(watcher.Status())
                   << L", stop BluetoothError=" << static_cast<int>(state->stopError) << L'\n';
        if (!cleanStop) std::wcout << L"FAIL: watcher did not acknowledge stopping within 5 seconds.\n";
        if (state->printed == 0) std::wcout << (podsMode
            ? L"No supported 07/19 reports decoded. Review unsupported variants or use apple for raw packets.\n"
            : L"No matching advertisements observed; try all or apple instead of a fixed address.\n");
        if (podsMode) {
            std::wcout << L"Unsupported proximity reports=" << state->unsupportedPods
                       << L"\nPer-address summary (latest report; age shown separately):\n";
            const auto now = Clock::now();
            for (const auto& [address, observation] : state->addresses) {
                std::wcout << L"  " << std::hex << std::setw(12) << std::setfill(L'0') << address << std::dec
                           << L": reports=" << observation.count << L", last RSSI=" << observation.rssi
                           << L", age=" << std::chrono::duration_cast<std::chrono::milliseconds>(now - observation.last).count()
                           << L" ms\n";
                printReport(std::wcout, observation.latest);
            }
            for (const auto& [address, observation] : state->unsupportedAddresses) {
                std::wcout << L"  " << std::hex << std::setw(12) << std::setfill(L'0') << address << std::dec
                           << L": unsupported/encrypted reports=" << observation.count << L", age="
                           << std::chrono::duration_cast<std::chrono::milliseconds>(now - observation.last).count()
                           << L" ms; model, battery, charging and ear-state unavailable\n    Latest payload: ";
                for (auto byte : observation.bytes)
                    std::wcout << std::hex << std::setw(2) << std::setfill(L'0') << static_cast<unsigned>(byte) << L' ';
                std::wcout << std::dec << L'\n';
            }
            if (!state->members.empty()) printPair(std::wcout, state->pair, now);
        }
        if (audioConnected) std::wcout << L"Audio reconnect result: "
            << (*audioConnected ? L"playback active before scan" : L"failed; scan results are independent") << L'\n';
        return cleanStop && state->stopError == BluetoothError::Success && state->errors == 0 &&
            (!audioConnected || *audioConnected) ? 0 : 1;
    } catch (const winrt::hresult_error& error) {
        std::wcerr << L"FAIL HRESULT 0x" << std::hex << static_cast<unsigned long>(error.code().value)
                   << std::dec << L": " << error.message().c_str() << L'\n';
    } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; }
    return 1;
}

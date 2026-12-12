#define NOMINMAX
#include "ble.h"
#include "pods-report.h"
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Storage.Streams.h>
#include <memory>
#include <mutex>

using namespace winrt::Windows::Devices::Bluetooth::Advertisement;
using namespace winrt::Windows::Storage::Streams;

namespace {
struct Observation {
    explicit Observation(std::set<unsigned long long> verified) : members(std::move(verified)) {}
    const std::set<unsigned long long> members;
    std::mutex mutex;
    airpods::PairState pair;
    bool stopped = false;
};

class Apartment {
public:
    Apartment() { winrt::init_apartment(winrt::apartment_type::multi_threaded); }
    ~Apartment() { winrt::uninit_apartment(); }
};

void receive(const std::weak_ptr<Observation>& weak, const BluetoothLEAdvertisementReceivedEventArgs& event) noexcept {
    try {
        const auto state = weak.lock();
        if (!state) return;
        const auto address = event.BluetoothAddress();
        if (!state->members.contains(address)) return;
        for (const auto& data : event.Advertisement().ManufacturerData()) {
            if (data.CompanyId() != 0x004c) continue;
            const auto buffer = data.Data();
            if (buffer.Length() != 27) continue;
            std::vector<uint8_t> bytes(buffer.Length());
            DataReader::FromBuffer(buffer).ReadBytes(bytes);
            if (const auto report = airpods::decodePods(bytes)) {
                const std::lock_guard lock(state->mutex);
                state->pair.merge(address, *report, state->members, airpods::Clock::now());
            }
        }
    } catch (...) {
        // Ignore malformed or unreadable advertisements. Previously read values still expire.
    }
}

ApBlePart snapshotPart(const airpods::PairSide& part, airpods::Clock::time_point now, bool earbud) {
    const bool statusFresh = part.hasStatusAt(now);
    return { part.batteryAt(now).value_or(-1),
             statusFresh ? static_cast<int32_t>(part.charging) : -1,
             statusFresh && earbud ? static_cast<int32_t>(part.inEar) : -1 };
}
} // namespace

struct ApBleMonitor {
    explicit ApBleMonitor(std::set<unsigned long long> members)
        : state(std::make_shared<Observation>(std::move(members))) {}

    void start() {
        watcher.ScanningMode(BluetoothLEScanningMode::Active);
        watcher.AllowExtendedAdvertisements(true);
        DataWriter prefix;
        prefix.WriteBytes(std::array<uint8_t, 3>{ 0x4c, 0x00, 0x07 });
        BluetoothLEAdvertisementFilter filter;
        filter.BytePatterns().Append(BluetoothLEAdvertisementBytePattern(0xff, 0, prefix.DetachBuffer()));
        watcher.AdvertisementFilter(filter);

        const std::weak_ptr<Observation> weak(state);
        received = watcher.Received(winrt::auto_revoke, [weak](auto const&, auto const& event) {
            receive(weak, event);
        });
        stopped = watcher.Stopped(winrt::auto_revoke, [weak](auto const&, auto const&) {
            if (const auto observation = weak.lock()) {
                const std::lock_guard lock(observation->mutex);
                observation->stopped = true;
            }
        });
        watcher.Start();
    }

    void stop() {
        received.revoke();
        stopped.revoke();
        watcher.Stop();
    }

    std::shared_ptr<Observation> state;
    BluetoothLEAdvertisementWatcher watcher;
    BluetoothLEAdvertisementWatcher::Received_revoker received;
    BluetoothLEAdvertisementWatcher::Stopped_revoker stopped;
};

int32_t ap_ble_open(const uint64_t* members, uint32_t count, ApBleMonitor** monitor) {
    if (!monitor) return E_POINTER;
    *monitor = nullptr;
    if (!members || count == 0) return E_INVALIDARG;
    try {
        std::set<unsigned long long> verified;
        for (uint32_t index = 0; index < count; ++index) {
            if (members[index] == 0 || members[index] >> 48) return E_INVALIDARG;
            verified.insert(members[index]);
        }
        Apartment apartment;
        auto candidate = std::make_unique<ApBleMonitor>(std::move(verified));
        candidate->start();
        *monitor = candidate.release();
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

int32_t ap_ble_read(ApBleMonitor* monitor, ApBleSnapshot* snapshot) {
    if (!monitor || !snapshot) return E_POINTER;
    try {
        const auto& state = monitor->state;
        const std::lock_guard lock(state->mutex);
        if (state->stopped) return HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_AVAILABLE);
        const auto now = airpods::Clock::now();
        const auto& sides = state->pair.sides;
        *snapshot = { snapshotPart(sides[0], now, true), snapshotPart(sides[1], now, true),
                      snapshotPart(sides[2], now, false) };
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

void ap_ble_close(ApBleMonitor* monitor) {
    if (!monitor) return;
    std::unique_ptr<ApBleMonitor> lifetime(monitor);
    try {
        Apartment apartment;
        try {
            lifetime->stop();
        } catch (...) {
            // Releasing an already stopped watcher is sufficient.
        }
        lifetime.reset();
    } catch (...) {
        // Revokers and the agile watcher still release their references.
    }
}

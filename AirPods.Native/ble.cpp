#define NOMINMAX
#include "ble.h"
#include "verification.h"
#include "pods-report.h"
#include "ear-check.h"
#include "irk.h"
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Storage.Streams.h>
#include "device-identity.h"
#include "media-playback.h"
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

using namespace winrt::Windows::Devices::Bluetooth::Advertisement;
using namespace winrt::Windows::Storage::Streams;
using winrt::Windows::Devices::Bluetooth::BluetoothDevice;
using winrt::Windows::Devices::Bluetooth::BluetoothLEDevice;
using winrt::Windows::Devices::Bluetooth::BluetoothAddressType;

namespace {
using namespace std::chrono_literals;
using Advertiser = std::pair<uint64_t, BluetoothAddressType>;

struct Candidate {
    airpods::PodsReport report;
    airpods::Clock::time_point seen;
    airpods::Clock::time_point retryAfter{};
    bool verified = false;
};

struct Observation {
    uint64_t selected = 0;
    std::optional<GUID> container;
    airpods::IdentityResolver identity;
    std::set<unsigned long long> members;
    std::map<Advertiser, Candidate> candidates;
    std::mutex mutex;
    std::condition_variable_any mediaChanged;
    airpods::EarCountCheck earCountCheck;
    airpods::EarAction mediaAction = airpods::EarAction::none;
    airpods::PairState pair;
    std::optional<airpods::Verification<Advertiser>> verification;
    std::set<Advertiser> verifiedSenders;
    std::condition_variable_any verificationChanged;
    airpods::EarCheck<Advertiser> earCheck;
    std::optional<Advertiser> confirmedSender;
    airpods::Clock::time_point lastMerge{};
    bool stopped = false;
};

int currentEarCount(const Observation& state, airpods::Clock::time_point now) {
    const auto& left = state.pair.sides[0];
    const auto& right = state.pair.sides[1];
    if (!left.hasStatusAt(now) || !right.hasStatusAt(now)) return -1;
    return static_cast<int>(left.inEar) + static_cast<int>(right.inEar);
}

void expireMediaAction(Observation& state, airpods::Clock::time_point now) {
    if (currentEarCount(state, now) >= 0) return;
    state.earCountCheck.accept(-1);
    state.mediaAction = airpods::EarAction::none;
}

void merge(Observation& state, uint64_t address, const airpods::PodsReport& report,
           airpods::Clock::time_point seen, bool live = true) {
    if (state.selected != 0) expireMediaAction(state, airpods::Clock::now());
    if (seen < state.lastMerge || !state.pair.merge(address, report, state.members, seen)) return;
    state.lastMerge = seen;
    // A cached report can populate the display after verification. Confirmation
    // counts only new advertisements that arrive from verified members.
    if (!live || state.selected == 0) return;
    const auto action = state.earCountCheck.accept(currentEarCount(state, airpods::Clock::now()));
    if (action != airpods::EarAction::none) {
        state.mediaAction = action;
        state.mediaChanged.notify_one();
    }
}

class Apartment {
public:
    Apartment() { winrt::init_apartment(winrt::apartment_type::multi_threaded); }
    ~Apartment() { winrt::uninit_apartment(); }
};

void runMedia(std::stop_token stop, const std::shared_ptr<Observation>& state) noexcept {
    using airpods::EarAction;
    try {
        Apartment apartment;
        airpods::MediaPlayback media;
        const auto ready = [&] { return state->stopped || state->mediaAction != EarAction::none; };
        for (;;) {
            EarAction action;
            {
                std::unique_lock lock(state->mutex);
                state->mediaChanged.wait(lock, stop, ready);
                if (stop.stop_requested() || state->stopped) return;
                expireMediaAction(*state, airpods::Clock::now());
                action = std::exchange(state->mediaAction, EarAction::none);
            }
            if (action == EarAction::none || (action == EarAction::resume && !media.ownsPause())) continue;

            try {
                if (!airpods::hasActivePlayback(state->selected, airpods::Clock::now() + 2s)) {
                    media.clear();
                    continue;
                }
                {
                    const std::lock_guard lock(state->mutex);
                    if (stop.stop_requested() || state->stopped) return;
                    const int count = currentEarCount(*state, airpods::Clock::now());
                    if (count < 0 || (action == EarAction::pause ? count == 2 : count != 2)) continue;
                }
                if (action == EarAction::pause) media.pause();
                else media.resume();
            } catch (...) {
                // Playback control is best effort. A Windows error leaves telemetry available.
                media.clear();
            }
        }
    } catch (...) {
        // A media worker failure leaves the advertisement watcher available.
    }
}

void runVerification(std::stop_token stop, const std::shared_ptr<Observation>& state) {
    std::unique_lock lock(state->mutex);
    auto& verification = *state->verification;
    while (!stop.stop_requested() && !state->stopped) {
        auto verified = verification.advance(airpods::Clock::now());
        if (!verified.empty()) {
            for (const auto& sender : verified) state->members.insert(sender.first);
            state->verifiedSenders = std::move(verified);
        }
        if (verification.step > airpods::VerificationStep::reopen) return;
        const auto wake = verification.nextWake();
        state->verificationChanged.wait_until(lock, stop, wake, [&] {
            return state->stopped || verification.step > airpods::VerificationStep::reopen ||
                verification.nextWake() != wake;
        });
    }
}

void observe(Observation& state, Advertiser sender, const airpods::PodsReport& report) {
    const std::lock_guard lock(state.mutex);
    if (state.stopped) return;
    const auto now = airpods::Clock::now();
    const auto [address, type] = sender;
    if (state.verification) {
        state.verification->observe(sender, report, now);
        state.verificationChanged.notify_one();
        if (report.model == 0x2027 && state.verifiedSenders.contains(sender))
            merge(state, address, report, now);
        return;
    }
    if (state.selected == 0) {
        merge(state, address, report, now);
        return;
    }
    if (address == state.selected && type == BluetoothAddressType::Public) {
        state.members.insert(address);
        merge(state, address, report, now);
        return;
    }
    if (report.model != 0x2027) return;
    auto candidate = state.candidates.find(sender);
    if (candidate == state.candidates.end()) {
        if (state.candidates.size() >= 64) return;
        candidate = state.candidates.emplace(sender, Candidate{ report, now }).first;
        if (state.confirmedSender == sender ||
            (type == BluetoothAddressType::Random && state.identity.matches(address))) {
            candidate->second.verified = true;
            state.members.insert(address);
        }
    }
    candidate->second.report = report;
    candidate->second.seen = now;
    state.earCheck.observe(sender, report, now);
    if (candidate->second.verified) merge(state, address, report, now);
}

void receive(const std::weak_ptr<Observation>& weak, const BluetoothLEAdvertisementReceivedEventArgs& event) noexcept {
    try {
        const auto state = weak.lock();
        if (!state) return;
        const Advertiser sender{ event.BluetoothAddress(), event.BluetoothAddressType() };
        if (sender.first == 0) return;
        for (const auto& data : event.Advertisement().ManufacturerData()) {
            if (data.CompanyId() != 0x004c) continue;
            const auto buffer = data.Data();
            if (buffer.Length() != 27) continue;
            std::vector<uint8_t> bytes(buffer.Length());
            DataReader::FromBuffer(buffer).ReadBytes(bytes);
            if (const auto report = airpods::decodePods(bytes)) observe(*state, sender, *report);
        }
    } catch (...) {
        // Ignore malformed or unreadable advertisements. Previously read values still expire.
    }
}

bool sameContainer(const Advertiser& sender, const GUID& selected) {
    try {
        Apartment apartment;
        const auto deadline = airpods::Clock::now() + 1200ms;
        const auto device = airpods::awaitResult(BluetoothLEDevice::FromBluetoothAddressAsync(
            sender.first, sender.second), deadline);
        return device && IsEqualGUID(airpods::associationContainer(device.DeviceId(), deadline), selected);
    } catch (const winrt::hresult_error&) {
        return false;
    }
}

void resolveAdvertisement(Observation& state) {
    if (state.selected == 0) return;
    std::optional<Advertiser> unresolved;
    {
        const std::lock_guard lock(state.mutex);
        const auto now = airpods::Clock::now();
        std::erase_if(state.candidates, [now](const auto& item) {
            return now - item.second.seen > airpods::readingLifetime;
        });
        for (auto it = state.pair.memberSeen.begin(); it != state.pair.memberSeen.end();) {
            if (now - it->second <= airpods::readingLifetime) {
                ++it;
                continue;
            }
            state.pair.reportingSides.erase(it->first);
            state.pair.contributors.erase(it->first);
            it = state.pair.memberSeen.erase(it);
        }
        // Only addresses associated by Windows or confirmed by the ear check can be merged.
        state.members.clear();
        if (const auto confirmed = state.earCheck.advance(now)) {
            const auto candidate = state.candidates.find(*confirmed);
            if (candidate != state.candidates.end()) {
                candidate->second.verified = true;
                state.confirmedSender = *confirmed;
                state.members.insert(confirmed->first);
                merge(state, confirmed->first, candidate->second.report, candidate->second.seen, false);
            }
        }
        for (auto& [sender, candidate] : state.candidates) {
            if (candidate.verified) {
                state.members.insert(sender.first);
            } else if (state.container && sender.second != BluetoothAddressType::Unspecified &&
                       !unresolved && now >= candidate.retryAfter) {
                unresolved = sender;
                candidate.retryAfter = now + 15s;
            }
        }
    }
    if (!unresolved || !sameContainer(*unresolved, *state.container)) return;
    const std::lock_guard lock(state.mutex);
    const auto candidate = state.candidates.find(*unresolved);
    if (candidate == state.candidates.end() ||
        airpods::Clock::now() - candidate->second.seen > airpods::readingLifetime) return;
    candidate->second.verified = true;
    state.members.insert(unresolved->first);
    merge(state, unresolved->first, candidate->second.report, candidate->second.seen, false);
}

ApBlePart snapshotPart(const airpods::PairSide& part, airpods::Clock::time_point now, bool earbud) {
    const bool statusFresh = part.hasStatusAt(now);
    return { part.batteryAt(now).value_or(-1),
             statusFresh ? static_cast<int32_t>(part.charging) : -1,
             statusFresh && earbud ? static_cast<int32_t>(part.inEar) : -1 };
}
} // namespace

struct ApBleMonitor {
    std::shared_ptr<Observation> state = std::make_shared<Observation>();

    void start() {
        watcher.ScanningMode(BluetoothLEScanningMode::Active);
        watcher.AllowExtendedAdvertisements(true);
        if (!state->verification) {
            DataWriter prefix;
            prefix.WriteBytes(std::array<uint8_t, 3>{ 0x4c, 0x00, 0x07 });
            BluetoothLEAdvertisementFilter filter;
            filter.BytePatterns().Append(BluetoothLEAdvertisementBytePattern(0xff, 0, prefix.DetachBuffer()));
            watcher.AdvertisementFilter(filter);
        }

        const std::weak_ptr<Observation> weak(state);
        received = watcher.Received(winrt::auto_revoke, [weak](auto const&, auto const& event) {
            receive(weak, event);
        });
        stopped = watcher.Stopped(winrt::auto_revoke, [weak](auto const&, auto const&) {
            if (const auto observation = weak.lock()) {
                const std::lock_guard lock(observation->mutex);
                observation->stopped = true;
                observation->mediaChanged.notify_one();
                observation->verificationChanged.notify_one();
            }
        });
        watcher.Start();
        if (state->verification) verificationWorker = std::jthread(runVerification, state);
        if (state->selected != 0) mediaWorker = std::jthread(runMedia, state);
    }

    void stop() {
        {
            const std::lock_guard lock(state->mutex);
            state->stopped = true;
        }
        mediaWorker.request_stop();
        verificationWorker.request_stop();
        received.revoke();
        stopped.revoke();
        watcher.Stop();
    }

    BluetoothLEAdvertisementWatcher watcher;
    BluetoothLEAdvertisementWatcher::Received_revoker received;
    BluetoothLEAdvertisementWatcher::Stopped_revoker stopped;
    std::jthread mediaWorker;
    std::jthread verificationWorker;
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
        auto candidate = std::make_unique<ApBleMonitor>();
        candidate->state->members = std::move(verified);
        candidate->start();
        *monitor = candidate.release();
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

int32_t ap_ble_open_for_device(uint64_t address, ApBleMonitor** monitor) {
    if (!monitor) return E_POINTER;
    *monitor = nullptr;
    if (address == 0 || address >> 48) return E_INVALIDARG;
    try {
        Apartment apartment;
        auto candidate = std::make_unique<ApBleMonitor>();
        candidate->state->selected = address;
        airpods::loadIdentityKey(address, candidate->state->identity);
        try {
            const auto deadline = airpods::Clock::now() + 1200ms;
            const auto device = airpods::awaitResult(BluetoothDevice::FromBluetoothAddressAsync(address), deadline);
            if (device) {
                const auto container = airpods::associationContainer(device.DeviceId(), deadline);
                if (!IsEqualGUID(container, GUID{})) candidate->state->container = container;
            }
        } catch (const winrt::hresult_error&) {
            // A matching public address can still be observed without a Windows container.
        }
        candidate->start();
        *monitor = candidate.release();
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

int32_t ap_ble_open_for_verification(uint64_t address, ApBleMonitor** monitor) {
    if (!monitor) return E_POINTER;
    *monitor = nullptr;
    if (address == 0 || address >> 48) return E_INVALIDARG;
    try {
        Apartment apartment;
        auto candidate = std::make_unique<ApBleMonitor>();
        candidate->state->selected = address;
        candidate->state->verification.emplace(airpods::Clock::now());
        std::array<wchar_t, 32768> tracePath{};
        const auto length = GetEnvironmentVariableW(L"AIRPODS_VERIFICATION_LOG", tracePath.data(),
            static_cast<DWORD>(tracePath.size()));
        if (length > 0 && length < tracePath.size())
            candidate->state->verification->enableTrace(tracePath.data());
        candidate->start();
        *monitor = candidate.release();
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

int32_t ap_ble_get_verification_step(ApBleMonitor* monitor, int32_t* step) {
    if (!monitor || !step) return E_POINTER;
    const auto& state = monitor->state;
    const std::lock_guard lock(state->mutex);
    if (!state->verification) return E_UNEXPECTED;
    *step = static_cast<int32_t>(state->verification->step);
    return S_OK;
}

int32_t ap_ble_save_irk(uint64_t address, const uint8_t* key, uint32_t size) {
    if (address == 0 || address >> 48 || (key ? size != 16 : size != 0)) return E_INVALIDARG;
    return airpods::saveIdentityKey(address, key);
}

int32_t ap_ble_read(ApBleMonitor* monitor, ApBleSnapshot* snapshot) {
    if (!monitor || !snapshot) return E_POINTER;
    try {
        const auto& state = monitor->state;
        if (!state->verification) resolveAdvertisement(*state);
        const std::lock_guard lock(state->mutex);
        if (state->stopped) return HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_AVAILABLE);
        const auto now = airpods::Clock::now();
        expireMediaAction(*state, now);
        const auto& sides = state->pair.sides;
        *snapshot = { snapshotPart(sides[0], now, true), snapshotPart(sides[1], now, true),
                      snapshotPart(sides[2], now, false) };
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

int32_t ap_ble_begin_ear_check(ApBleMonitor* monitor) {
    if (!monitor || monitor->state->selected == 0) return E_INVALIDARG;
    try {
        const auto& state = monitor->state;
        const std::lock_guard lock(state->mutex);
        state->earCheck.start(airpods::Clock::now());
        return S_OK;
    } catch (...) {
        return winrt::to_hresult();
    }
}

int32_t ap_ble_get_ear_step(ApBleMonitor* monitor, int32_t* step) {
    if (!monitor || !step) return E_POINTER;
    try {
        const auto& state = monitor->state;
        const std::lock_guard lock(state->mutex);
        *step = static_cast<int32_t>(state->earCheck.step());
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

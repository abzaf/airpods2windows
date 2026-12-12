#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace airpods {
using Clock = std::chrono::steady_clock;
inline constexpr auto readingLifetime = std::chrono::seconds(15);

// Byte offsets exclude the two-byte company ID.
// Layout facts: AirPodsDesktop Source/Core/AppleCP.{h,cpp}; see README sources.
struct PodsReport {
    uint16_t model = 0;
    uint8_t color = 0, lidCounter = 0;
    bool fromLeft = false, bothInCase = false, lidOpen = false;
    std::array<std::optional<int>, 3> battery; // left, right, case; approximate percent
    std::array<bool, 3> charging{};
    std::array<bool, 2> inEar{};
};

inline const wchar_t* modelName(uint16_t model) {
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

inline std::optional<PodsReport> decodePods(const std::vector<uint8_t>& data) {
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

    std::optional<int> batteryAt(Clock::time_point now) const {
        return now - batterySeen <= readingLifetime ? battery : std::nullopt;
    }

    bool hasStatusAt(Clock::time_point now) const {
        return hasStatus && now - statusSeen <= readingLifetime;
    }
};

struct PairState {
    // The selected Classic identity is the parent; BLE membership is supplied
    // by the user, and the reporting-side bit labels each observed child.
    std::optional<unsigned long long> classicAddress;
    std::map<unsigned long long, unsigned> reportingSides; // bit 0 left, bit 1 right
    std::map<unsigned long long, Clock::time_point> memberSeen;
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
        auto& roles = reportingSides[address];
        roles |= report.fromLeft ? 1U : 2U;
        memberSeen[address] = now;
        if (roles == 3U) {
            // Do not silently relabel an address that reports both sides.
            ++conflicts;
            return false;
        }
        color = report.color;
        contributors.insert(address);
        for (size_t i = 0; i < sides.size(); ++i) {
            auto& side = sides[i];
            const bool direct = i == 2 || (i == 0) == report.fromLeft;
            const bool freshDirect = side.direct && side.hasStatusAt(now);
            // Unknown values do not overwrite an earlier known battery. Its
            // original timestamp remains, so old battery data still expires.
            if (report.battery[i] && (direct || !freshDirect || !side.battery ||
                now - side.batterySeen > readingLifetime)) {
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
} // namespace airpods

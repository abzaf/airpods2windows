#include "pods-report.h"
#include "ear-check.h"
#include <cstdio>

int main() {
    using namespace airpods;
    using namespace std::chrono_literals;
    std::vector<uint8_t> bytes(27);
    bytes[0] = 0x07; bytes[1] = 0x19; bytes[2] = 0x01;
    bytes[3] = 0x27; bytes[4] = 0x20; bytes[5] = 0x2a;
    bytes[6] = 0x90; bytes[7] = 0x16;
    const auto report = decodePods(bytes);
    if (!report || report->model != 0x2027 || !report->fromLeft ||
        report->battery[0] != 0 || report->battery[1] != 90 || report->battery[2] != 60 ||
        !report->charging[0] || report->inEar[0] || !report->inEar[1]) {
        std::fputs("Battery, side, charging, or ear mapping failed.\n", stderr);
        return 1;
    }
    bytes[1] = 0x11; bytes[2] = 0x06;
    bytes.resize(19);
    if (decodePods(bytes)) {
        std::fputs("Unsupported 07/11 format was decoded.\n", stderr);
        return 2;
    }

    PairState pair;
    const std::set<unsigned long long> members{ 1, 2 };
    const auto now = Clock::now();
    if (pair.merge(3, *report, members, now) || !pair.merge(1, *report, members, now)) {
        std::fputs("Advertiser membership was not enforced.\n", stderr);
        return 3;
    }

    auto relayed = *report;
    relayed.fromLeft = false;
    relayed.battery[0] = 80;
    relayed.battery[2] = std::nullopt;
    if (!pair.merge(2, relayed, members, now + 1s) || pair.sides[0].batteryAt(now + 1s) != 0 ||
        pair.sides[0].batteryAt(now + 16s) || pair.sides[0].hasStatusAt(now + 16s) ||
        pair.sides[2].batteryAt(now + 16s) || pair.sides[2].hasStatusAt(now + 16s)) {
        std::fputs("Direct readings were replaced or stale readings survived.\n", stderr);
        return 4;
    }

    EarCheck<int> check;
    auto both = *report;
    both.charging = {};
    both.inEar = { true, true };
    auto leftOut = both;
    leftOut.inEar[0] = false;
    check.start(now);
    check.observe(1, both, now);
    check.observe(2, both, now);
    check.advance(now + 2s);
    check.observe(1, leftOut, now + 3s);
    check.advance(now + 5s);
    check.observe(2, both, now + 6s);
    check.observe(1, both, now + 6s);
    if (check.advance(now + 8s) != 1 || check.step() != EarStep::matched) {
        std::fputs("Ear check accepted a candidate that did not follow all steps.\n", stderr);
        return 5;
    }

    check.start(now);
    for (int device : {1, 2}) check.observe(device, both, now);
    check.advance(now + 2s);
    for (int device : {1, 2}) check.observe(device, leftOut, now + 3s);
    check.advance(now + 5s);
    for (int device : {1, 2}) check.observe(device, both, now + 6s);
    if (check.advance(now + 8s) || check.step() != EarStep::failed) {
        std::fputs("Ear check guessed between multiple matching devices.\n", stderr);
        return 6;
    }
    check.start(now);
    if (check.advance(now + 60s) || check.step() != EarStep::failed) {
        std::fputs("Ear check did not time out.\n", stderr);
        return 7;
    }
}

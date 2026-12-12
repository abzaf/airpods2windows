#include "aap-device-id.h"
#include <cstdio>

int main() {
    constexpr auto address = L"001122334455";
    constexpr auto service = L"BTHENUM\\{74EC2172-0BAD-4D01-8F77-997B2BE0722A}_VID&0001004C_PID&2027\\"
                             L"9&12345678&0&001122334455_C00000000";
    if (!airpods::isAapServiceFor(service, address)) {
        std::fputs("AAP service directly under the enumerator did not match.\n", stderr);
        return 1;
    }
    if (airpods::isAapServiceFor(service, L"001122334456") ||
        airpods::isAapServiceFor(L"BTHENUM\\DEV_001122334455\\9&1234&0&001122334455_C00000000", address) ||
        airpods::isAapServiceFor(L"BTHENUM\\{74EC2172-0BAD-4D01-8F77-997B2BE0722A}\\9&0&001122334455_GARBAGE", address)) {
        std::fputs("An unrelated or malformed AAP service instance matched.\n", stderr);
        return 2;
    }
}

#include "irk.h"
#include <cstdio>

int main() {
    // Bluetooth Core, Security Manager, Appendix D.7 (ah sample vector).
    constexpr std::array<uint8_t, 16> testKey{
        0xec, 0x02, 0x34, 0xa3, 0x57, 0xc8, 0xad, 0x05,
        0x34, 0x10, 0x10, 0xa6, 0x0a, 0x39, 0x7d, 0x9b
    };
    airpods::IdentityResolver resolver;
    if (resolver.matches(0x7081940dfbaa) || !resolver.setKey(testKey.data()) ||
        !resolver.matches(0x7081940dfbaa) || resolver.matches(0x7081940dfbab) ||
        resolver.matches(0xc081940dfbaa)) {
        std::fputs("Bluetooth identity resolution failed.\n", stderr);
        return 1;
    }
}

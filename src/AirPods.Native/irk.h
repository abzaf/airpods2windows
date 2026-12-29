#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <cstdint>

namespace airpods {
class IdentityResolver {
public:
    IdentityResolver() = default;
    IdentityResolver(const IdentityResolver&) = delete;
    IdentityResolver& operator=(const IdentityResolver&) = delete;
    ~IdentityResolver();
    bool setKey(const uint8_t* bytes);
    bool matches(uint64_t address) const;

private:
    BCRYPT_ALG_HANDLE algorithm_ = nullptr;
    BCRYPT_KEY_HANDLE key_ = nullptr;
};

void loadIdentityKey(uint64_t address, IdentityResolver& resolver);
HRESULT saveIdentityKey(uint64_t address, const uint8_t* key);
} // namespace airpods

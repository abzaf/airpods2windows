#define NOMINMAX
#include "irk.h"
#include <dpapi.h>
#include <cwchar>

namespace airpods {
namespace {
constexpr wchar_t keyPath[] = L"Software\\AirPods2Windows\\IdentityKeys";
constexpr DWORD secretSize = 16;

auto valueName(uint64_t address) {
    std::array<wchar_t, 13> name{};
    swprintf_s(name.data(), name.size(), L"%012llX", static_cast<unsigned long long>(address));
    return name;
}
} // namespace

IdentityResolver::~IdentityResolver() {
    if (key_) BCryptDestroyKey(key_);
    if (algorithm_) BCryptCloseAlgorithmProvider(algorithm_, 0);
}

bool IdentityResolver::setKey(const uint8_t* bytes) {
    if (algorithm_ || !bytes) return false;
    if (BCryptOpenAlgorithmProvider(&algorithm_, BCRYPT_AES_ALGORITHM, nullptr, 0) < 0) return false;
    if (BCryptSetProperty(algorithm_, BCRYPT_CHAINING_MODE,
        reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_ECB)),
        sizeof(BCRYPT_CHAIN_MODE_ECB), 0) < 0) return false;
    return BCryptGenerateSymmetricKey(algorithm_, &key_, nullptr, 0,
        const_cast<PUCHAR>(bytes), secretSize, 0) >= 0;
}

bool IdentityResolver::matches(uint64_t address) const {
    if (!key_ || (address >> 46) != 1) return false;
    std::array<uint8_t, 16> input{}, encrypted{};
    // Bluetooth ah(k, r) uses the three address bytes of prand in the low end of the AES block.
    input[13] = static_cast<uint8_t>(address >> 40);
    input[14] = static_cast<uint8_t>(address >> 32);
    input[15] = static_cast<uint8_t>(address >> 24);
    ULONG size = 0;
    if (BCryptEncrypt(key_, input.data(), static_cast<ULONG>(input.size()), nullptr, nullptr, 0,
        encrypted.data(), static_cast<ULONG>(encrypted.size()), &size, 0) < 0 || size != encrypted.size())
        return false;
    const uint32_t hash = (static_cast<uint32_t>(encrypted[13]) << 16) |
                          (static_cast<uint32_t>(encrypted[14]) << 8) | encrypted[15];
    return hash == (address & 0xffffff);
}

void loadIdentityKey(uint64_t address, IdentityResolver& resolver) {
    const auto name = valueName(address);
    std::array<uint8_t, 512> protectedKey{};
    DWORD size = static_cast<DWORD>(protectedKey.size());
    if (RegGetValueW(HKEY_CURRENT_USER, keyPath, name.data(), RRF_RT_REG_BINARY, nullptr,
                     protectedKey.data(), &size) != ERROR_SUCCESS) return;
    DATA_BLOB encrypted{ size, protectedKey.data() }, decoded{};
    DATA_BLOB entropy{ sizeof(address), reinterpret_cast<BYTE*>(&address) };
    if (CryptUnprotectData(&encrypted, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &decoded)) {
        if (decoded.cbData == secretSize) resolver.setKey(decoded.pbData);
        SecureZeroMemory(decoded.pbData, decoded.cbData);
        LocalFree(decoded.pbData);
    }
}

HRESULT saveIdentityKey(uint64_t address, const uint8_t* key) {
    const auto name = valueName(address);
    if (!key) {
        const auto result = RegDeleteKeyValueW(HKEY_CURRENT_USER, keyPath, name.data());
        return result == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(result);
    }
    DATA_BLOB raw{ secretSize, const_cast<BYTE*>(key) }, encrypted{};
    DATA_BLOB entropy{ sizeof(address), reinterpret_cast<BYTE*>(&address) };
    if (!CryptProtectData(&raw, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &encrypted))
        return HRESULT_FROM_WIN32(GetLastError());
    const auto result = RegSetKeyValueW(HKEY_CURRENT_USER, keyPath, name.data(),
        REG_BINARY, encrypted.pbData, encrypted.cbData);
    LocalFree(encrypted.pbData);
    return HRESULT_FROM_WIN32(result);
}
} // namespace airpods

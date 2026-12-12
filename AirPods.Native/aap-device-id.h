#pragma once
#include <string_view>

namespace airpods {

// Windows can attach the AAP service directly to the Bluetooth enumerator.
// In that layout the remote address lives in the service's instance ID.
// Both arguments have already been normalized to uppercase.
inline bool isAapServiceFor(std::wstring_view instance, std::wstring_view address) {
    constexpr std::wstring_view service =
        L"BTHENUM\\{74EC2172-0BAD-4D01-8F77-997B2BE0722A}";
    if (!instance.starts_with(service) || address.size() != 12) return false;
    const auto instanceSeparator = instance.find('\\', service.size());
    if (instanceSeparator == std::wstring_view::npos) return false;
    const auto addressSeparator = instance.find_last_of('&');
    if (addressSeparator == std::wstring_view::npos || addressSeparator <= instanceSeparator) return false;
    const auto tail = instance.substr(addressSeparator + 1);
    return tail.size() > address.size() + 1 && tail.starts_with(address) &&
        tail[address.size()] == L'_' &&
        tail.substr(address.size() + 1).find_first_not_of(L"0123456789ABCDEF") == std::wstring_view::npos;
}

} // namespace airpods

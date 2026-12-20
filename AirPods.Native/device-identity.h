#pragma once
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <algorithm>
#include <chrono>

namespace airpods {
using Clock = std::chrono::steady_clock;

template<typename Operation>
auto awaitResult(const Operation& operation, Clock::time_point deadline) {
    const auto remaining = std::chrono::duration_cast<winrt::Windows::Foundation::TimeSpan>(
        std::max(Clock::duration::zero(), deadline - Clock::now()));
    if (operation.wait_for(remaining) == winrt::Windows::Foundation::AsyncStatus::Started) {
        operation.Cancel();
        winrt::check_hresult(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
    }
    return operation.GetResults();
}

inline GUID associationContainer(const winrt::hstring& id, Clock::time_point deadline) {
    using namespace winrt::Windows::Devices::Enumeration;
    const auto info = awaitResult(DeviceInformation::CreateFromIdAsync(
        id, { L"System.Devices.Aep.ContainerId" }, DeviceInformationKind::AssociationEndpoint), deadline);
    if (!info) winrt::check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    const auto value = info.Properties().TryLookup(L"System.Devices.Aep.ContainerId");
    if (!value) winrt::check_hresult(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    if (auto type = value.try_as<winrt::Windows::Foundation::IPropertyValue>();
        type && type.Type() == winrt::Windows::Foundation::PropertyType::Guid)
        return winrt::unbox_value<winrt::guid>(value);
    GUID result{};
    winrt::check_hresult(CLSIDFromString(winrt::unbox_value<winrt::hstring>(value).c_str(), &result));
    return result;
}
} // namespace airpods

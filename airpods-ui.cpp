#define NOMINMAX
#include <windows.h>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <future>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Gdi32.lib")

namespace {

class Handle {
public:
    explicit Handle(HANDLE value) : value_(value) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { close(); }
    HANDLE get() const { return value_; }
    void close() {
        if (value_ && value_ != INVALID_HANDLE_VALUE) CloseHandle(value_);
        value_ = nullptr;
    }

private:
    HANDLE value_;
};

enum class Command : int { refresh = 100, connect, release, status };
constexpr UINT endpointObservedMessage = WM_APP + 1;

struct Device {
    std::wstring address;
    std::wstring name;
};

struct Result {
    DWORD exitCode = 0;
    std::wstring error;
    std::vector<Device> devices;
    std::optional<bool> playbackActive;
};

std::wstring decodeUtf16(std::string_view output) {
    static_assert(sizeof(wchar_t) == 2);
    std::wstring decoded(output.size() / sizeof(wchar_t), L'\0');
    std::memcpy(decoded.data(), output.data(), decoded.size() * sizeof(wchar_t));
    if (decoded.starts_with(L'\uFEFF')) decoded.erase(0, 1);
    return decoded;
}

std::optional<std::vector<Device>> parseDevices(const std::string& output) {
    if (output.size() % sizeof(wchar_t) != 0) return std::nullopt;
    std::vector<Device> devices;
    std::wistringstream lines(decodeUtf16(output));
    for (std::wstring line; std::getline(lines, line);) {
        if (line.ends_with(L'\r')) line.pop_back();
        if (line == L"No paired classic Bluetooth devices found.") return devices;
        if (line.size() < 14 || line.substr(12, 2) != L"  ") continue;
        auto address = line.substr(0, 12);
        if (address.find_first_not_of(L"0123456789abcdefABCDEF") != std::wstring::npos) continue;
        auto name = line.substr(14);
        if (name.empty()) name = L"Unnamed Bluetooth device";
        devices.push_back({std::move(address), std::move(name)});
    }
    if (devices.empty()) return std::nullopt;
    return devices;
}

std::optional<bool> readEndpointState(std::string& output, Command action) {
    const std::wstring_view prefix = action == Command::connect
        ? L"Observed render endpoint active after " : L"Observed render endpoint inactive after ";
    size_t lineStart = 0;
    // Pipe reads can split a line or a UTF-16 code unit. Only inspect complete lines.
    for (size_t i = 0; i + 1 < output.size(); i += sizeof(wchar_t)) {
        if (output[i] != '\n' || output[i + 1] != '\0') continue;
        auto line = decodeUtf16(std::string_view(output).substr(lineStart, i - lineStart));
        if (line.ends_with(L'\r')) line.pop_back();
        if (action == Command::status) {
            if (line == L"Playback endpoint: active") return true;
            if (line == L"Playback endpoint: inactive") return false;
        } else if (line.starts_with(prefix) && line.ends_with(L" ms.")) {
            return action == Command::connect;
        }
        lineStart = i + sizeof(wchar_t);
    }
    output.erase(0, lineStart);
    return std::nullopt;
}

Result runSpike(const std::filesystem::path& spike, Command action, const std::wstring& address,
                HWND window, WPARAM operationId) {
    Result result;
    const auto fail = [&result](const wchar_t* message, DWORD error) {
        result.error = std::wstring(message) + L" (Windows error " + std::to_wstring(error) + L").";
    };
    const wchar_t* verb = action == Command::refresh ? L"list"
        : action == Command::status ? L"status"
        : action == Command::connect ? L"connect" : L"disconnect";
    auto commandLine = L"\"" + spike.native() + L"\" " + verb;
    if (!address.empty()) commandLine += L" " + address;

    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &security, 0)) {
        fail(L"Could not open the command output pipe", GetLastError());
        return result;
    }
    Handle reader(readEnd);
    Handle writer(writeEnd);
    if (!SetHandleInformation(reader.get(), HANDLE_FLAG_INHERIT, 0)) {
        fail(L"Could not configure the command output pipe", GetLastError());
        return result;
    }
    const HANDLE nullFile = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr);
    Handle noConsoleStream(nullFile);
    if (nullFile == INVALID_HANDLE_VALUE) {
        fail(L"Could not prepare the hidden command", GetLastError());
        return result;
    }

    // Stdout is UTF-16. The spike also writes narrow diagnostics to stderr.
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = noConsoleStream.get();
    startup.hStdOutput = writer.get();
    startup.hStdError = noConsoleStream.get();
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(spike.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child)) {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            result.error = L"Build spike.exe and place it beside airpods-ui.exe.";
        else
            fail(L"Could not start spike.exe", error);
        return result;
    }
    Handle process(child.hProcess);
    Handle thread(child.hThread);
    writer.close();

    // Drain before waiting so a full pipe cannot block the child.
    std::string output;
    char buffer[4096];
    DWORD count = 0;
    for (;;) {
        if (!ReadFile(reader.get(), buffer, sizeof(buffer), &count, nullptr)) {
            const DWORD error = GetLastError();
            if (error != ERROR_BROKEN_PIPE) fail(L"Could not read the command output", error);
            break;
        }
        if (count == 0) break;
        if (result.playbackActive.has_value()) continue;
        output.append(buffer, count);
        if (action != Command::refresh) {
            result.playbackActive = readEndpointState(output, action);
            if (result.playbackActive.has_value() && action != Command::status)
                PostMessageW(window, endpointObservedMessage, operationId, 0);
        }
    }
    reader.close();
    if (WaitForSingleObject(process.get(), INFINITE) != WAIT_OBJECT_0
        || !GetExitCodeProcess(process.get(), &result.exitCode)) {
        fail(L"Could not read the command result", GetLastError());
    }
    if (result.error.empty() && result.exitCode == 0 && action == Command::refresh) {
        if (auto devices = parseDevices(output)) result.devices = std::move(*devices);
        else result.error = L"Could not read the device list. Rebuild spike.exe and try Refresh again.";
    }
    return result;
}

std::filesystem::path spikePath() {
    // GetModuleFileNameW can return paths longer than MAX_PATH.
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length == path.size()) return {};
    path.resize(length);
    return std::filesystem::path(path).parent_path() / L"spike.exe";
}

constexpr int width = 510;
constexpr int height = 197;
constexpr UINT_PTR completionTimer = 1;

struct Window {
    HWND hwnd = nullptr;
    HWND deviceLabel = nullptr;
    HWND picker = nullptr;
    HWND refresh = nullptr;
    HWND connect = nullptr;
    HWND release = nullptr;
    HWND status = nullptr;
    HFONT font = nullptr;
    std::filesystem::path spike;
    std::vector<Device> devices;
    std::future<Result> pending;
    Command action = Command::refresh;
    std::wstring checkedAddress;
    WPARAM operationId = 0;
    HWND previousFocus = nullptr;
    bool closing = false;
    bool endpointShown = false;

    int scale(int value) const { return MulDiv(value, GetDpiForWindow(hwnd), 96); }

    void layout() {
        const auto previousFont = font;
        font = CreateFontW(-scale(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, 0, 0, 0, DEFAULT_PITCH, L"Segoe UI");
        const auto place = [this](HWND control, int x, int y, int w, int h) {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            MoveWindow(control, scale(x), scale(y), scale(w), scale(h), TRUE);
        };
        place(deviceLabel, 20, 18, 470, 22);
        place(picker, 20, 43, 357, 180);
        place(refresh, 386, 41, 104, 30);
        place(connect, 20, 85, 176, 33);
        place(release, 205, 85, 188, 33);
        place(status, 20, 136, 470, 47);
        if (previousFont) DeleteObject(previousFont);
    }

    HWND control(const wchar_t* type, const wchar_t* text, DWORD style, int id = 0) const {
        return CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
                               hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                               GetModuleHandleW(nullptr), nullptr);
    }

    bool createControls() {
        deviceLabel = control(L"STATIC", L"Paired Bluetooth device", 0);
        picker = control(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST);
        refresh = control(L"BUTTON", L"&Refresh", WS_TABSTOP, static_cast<int>(Command::refresh));
        connect = control(L"BUTTON", L"&Connect to Windows", WS_TABSTOP, static_cast<int>(Command::connect));
        release = control(L"BUTTON", L"Re&lease from Windows", WS_TABSTOP, static_cast<int>(Command::release));
        status = control(L"STATIC", L"", SS_NOPREFIX);
        if (!deviceLabel || !picker || !refresh || !connect || !release || !status) return false;
        layout();
        updateInputs();
        return SetTimer(hwnd, completionTimer, 100, nullptr) != 0;
    }

    void show(const wchar_t* message) const {
        SetWindowTextW(status, message);
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, status, OBJID_CLIENT, CHILDID_SELF);
    }

    std::wstring selectedAddress() const {
        const auto index = SendMessageW(picker, CB_GETCURSEL, 0, 0);
        if (index == CB_ERR) return {};
        const auto deviceIndex = SendMessageW(picker, CB_GETITEMDATA, index, 0);
        if (deviceIndex == CB_ERR) return {};
        return devices[static_cast<size_t>(deviceIndex)].address;
    }

    void updateInputs() const {
        const bool idle = !pending.valid();
        const bool selected = idle && !selectedAddress().empty();
        EnableWindow(picker, (idle || action == Command::status) && !devices.empty());
        EnableWindow(refresh, idle);
        EnableWindow(connect, selected);
        EnableWindow(release, selected);
    }

    void setDevices(std::vector<Device> found) {
        const auto previous = selectedAddress();
        SendMessageW(picker, CB_RESETCONTENT, 0, 0);
        devices = std::move(found);
        for (size_t i = 0; i < devices.size(); ++i) {
            const auto& device = devices[i];
            const auto label = device.address + L"   " + device.name;
            const auto index = SendMessageW(picker, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
            if (index == CB_ERR || index == CB_ERRSPACE) continue;
            SendMessageW(picker, CB_SETITEMDATA, index, i);
            if (device.address == previous) SendMessageW(picker, CB_SETCURSEL, index, 0);
        }
    }

    void start(Command next) {
        if (pending.valid()) return;
        if (spike.empty()) {
            show(L"Could not locate the application folder.");
            return;
        }
        const auto address = next == Command::refresh ? std::wstring{} : selectedAddress();
        if (next != Command::refresh && address.empty()) return;
        try {
            pending = std::async(std::launch::async, runSpike, spike, next, address, hwnd, operationId + 1);
        } catch (const std::exception&) {
            show(L"Could not start the background command. Try again.");
            return;
        }
        ++operationId;
        endpointShown = false;
        action = next;
        if (next == Command::status) checkedAddress = address;
        previousFocus = GetFocus();
        updateInputs();
        show(next == Command::refresh ? L"Looking for paired Bluetooth devices…"
             : next == Command::status ? L"Checking Windows playback status…"
             : next == Command::connect ? L"Connecting to Windows…" : L"Releasing from Windows…");
    }

    void showEndpointState() {
        if (endpointShown) return;
        endpointShown = true;
        show(action == Command::connect ? L"Connected to Windows. Play audio to verify the output."
            : L"Released from Windows. Start playback on your iPhone.");
    }

    void finish() {
        using namespace std::chrono_literals;
        if (!pending.valid() || pending.wait_for(0ms) != std::future_status::ready) return;
        Result result;
        try {
            result = pending.get();
        } catch (const std::exception&) {
            result.error = L"The background command failed.";
        }
        if (closing) {
            DestroyWindow(hwnd);
            return;
        }

        if (action == Command::status && checkedAddress != selectedAddress()) {
            // The picker stays enabled during a check. Show only the latest selection.
            start(Command::status);
            updateInputs();
            return;
        }

        if (action == Command::status) {
            if (!result.error.empty()) {
                show(result.error.c_str());
            } else if (result.exitCode == 2) {
                show(L"Windows playback status check timed out. Try Refresh again.");
            } else if (result.exitCode != 0 || !result.playbackActive.has_value()) {
                show(L"Windows playback status unavailable. Check pairing, then try Refresh.");
            } else {
                show(*result.playbackActive ? L"Connected to Windows." : L"Not connected to Windows for playback.");
            }
        } else if (result.playbackActive.has_value() && (!result.error.empty() || result.exitCode != 0)) {
            show(action == Command::connect ? L"Connected to Windows. The background command ended with an error."
                : L"Released from Windows. The background command ended with an error.");
        } else if (!result.error.empty()) {
            show(result.error.c_str());
        } else if (result.exitCode == 2) {
            show(action == Command::refresh ? L"Device lookup timed out. Try Refresh again."
                : L"Switch timed out. Take your AirPods out of the case or move closer, then try again.");
        } else if (result.exitCode != 0) {
            show(action == Command::refresh ? L"Device lookup failed. Check that Bluetooth is on, then refresh."
                : L"Switch failed. Check Bluetooth pairing in Windows Settings, then refresh.");
        } else if (action == Command::refresh) {
            setDevices(std::move(result.devices));
            if (!selectedAddress().empty()) {
                start(Command::status);
                updateInputs();
                return;
            }
            show(devices.empty() ? L"No paired devices found. Pair your AirPods in Windows Settings."
                : L"Choose your AirPods and select Connect or Release.");
        } else {
            showEndpointState();
        }
        updateInputs();
        if (GetActiveWindow() == hwnd) {
            if (previousFocus && IsWindowEnabled(previousFocus))
                SetFocus(previousFocus);
            else
                SetFocus(devices.empty() ? refresh : picker);
        }
    }
};

LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* window = static_cast<Window*>(create->lpCreateParams);
        window->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
    }
    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!window) return DefWindowProcW(hwnd, message, wParam, lParam);
    switch (message) {
    case WM_CREATE:
        return window->createControls() ? 0 : -1;
    case WM_COMMAND:
        if (reinterpret_cast<HWND>(lParam) == window->picker && HIWORD(wParam) == CBN_SELCHANGE) {
            window->updateInputs();
            window->start(Command::status);
        } else if (HIWORD(wParam) == BN_CLICKED) {
            const auto command = static_cast<Command>(LOWORD(wParam));
            if (command == Command::refresh || command == Command::connect || command == Command::release)
                window->start(command);
        }
        return 0;
    case WM_TIMER:
        if (wParam == completionTimer) window->finish();
        return 0;
    case endpointObservedMessage:
        if (window->pending.valid() && !window->closing && wParam == window->operationId)
            window->showEndpointState();
        return 0;
    case WM_DPICHANGED: {
        const auto* bounds = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, bounds->left, bounds->top,
                     bounds->right - bounds->left, bounds->bottom - bounds->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        window->layout();
        return 0;
    }
    case WM_CLOSE:
        if (window->pending.valid()) {
            window->closing = true;
            window->show(L"Closing after the current command finishes…");
            return 0;
        }
        break;
    case WM_DESTROY:
        KillTimer(hwnd, completionTimer);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    constexpr wchar_t windowClass[] = L"AirPodsSwitcherWindow";
    WNDCLASSW definition{};
    definition.lpfnWndProc = windowProc;
    definition.hInstance = instance;
    definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    definition.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    definition.lpszClassName = windowClass;
    if (!RegisterClassW(&definition)) return 1;

    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    const UINT dpi = GetDpiForSystem();
    RECT bounds{0, 0, MulDiv(width, dpi, 96), MulDiv(height, dpi, 96)};
    AdjustWindowRectExForDpi(&bounds, style, FALSE, 0, dpi);
    Window window;
    window.spike = spikePath();
    const HWND hwnd = CreateWindowExW(0, windowClass, L"AirPods Switcher", style,
        CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left, bounds.bottom - bounds.top,
        nullptr, nullptr, instance, &window);
    if (!hwnd) {
        MessageBoxW(nullptr, L"Could not open the AirPods Switcher window.", L"AirPods Switcher", MB_ICONERROR);
        return 1;
    }
    ShowWindow(hwnd, showCommand);
    window.start(Command::refresh);

    MSG message{};
    int received = 0;
    while ((received = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(hwnd, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (window.font) DeleteObject(window.font);
    return received == -1 ? 1 : static_cast<int>(message.wParam);
}

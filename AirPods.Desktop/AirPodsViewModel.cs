using System.ComponentModel;
using System.Runtime.CompilerServices;
using AirPods.Interop;

namespace AirPods.Desktop;

public sealed class AirPodsViewModel(IAirPodsService service, bool mock, IBleService? ble = null) : INotifyPropertyChanged
{
    private BluetoothDevice[] devices = [];
    private BluetoothDevice? selected;
    private bool busy;
    private int? checkingRevision;
    private int revision;
    private AirPodsConnectionState? connection;
    private string playback = "";
    private string feedback = "";

    public event PropertyChangedEventHandler? PropertyChanged;
    public bool IsMock { get; } = mock;
    public LiveStatusViewModel Live { get; } = new(ble ?? (mock ? new MockBleService() : new NativeBleService()));
    public BluetoothDevice[] Devices { get => devices; private set => Set(ref devices, value); }
    public string Playback { get => playback; private set => Set(ref playback, value); }
    public string Feedback
    {
        get => feedback;
        private set { if (Set(ref feedback, value)) Changed(nameof(HasFeedback)); }
    }
    public bool HasFeedback => Feedback.Length > 0;
    public bool HasSelection => Selected is not null;
    public string DeviceTitle => Selected?.Name ?? "Choose a device";
    public bool CanRefresh => !busy;
    public bool CanConnect => !busy && connection is { PlaybackActive: false };
    public bool CanRelease => !busy &&
        (connection is { BluetoothConnected: true } or { PlaybackActive: true });

    // PlaybackActive describes the Windows render endpoint, not the default output.
    public bool IsPlaybackActive => connection is { PlaybackActive: true };
    public string SelectedMarker => IsPlaybackActive ? "✓ Current output" : "Selected";
    public bool CanSwitch => CanConnect || CanRelease;
    public string SwitchLabel => IsPlaybackActive ? "Release from Windows" :
        Selected?.Name.Contains("AirPods", StringComparison.OrdinalIgnoreCase) == true
            ? "Switch to AirPods" : "Connect to Windows";
    // In the Bluetooth-only state both of the original operations remain available.
    public bool ShowSecondaryRelease => connection is { BluetoothConnected: true, PlaybackActive: false };

    public BluetoothDevice? Selected
    {
        get => selected;
        set
        {
            if (!Set(ref selected, value)) return;
            revision++;
            ShowConnection(null, value is null ? "" : "Checking Windows connection…");
            if (!busy)
            {
                Feedback = "";
                Live.SelectDevice(value?.Address);
            }
            Changed(nameof(HasSelection));
            Changed(nameof(DeviceTitle));
            Changed(nameof(SwitchLabel));
            _ = CheckPlaybackAsync();
        }
    }

    public async Task RefreshAsync()
    {
        if (busy) return;
        SetBusy(true);
        Feedback = "Looking for paired Bluetooth devices…";
        try
        {
            ulong? previous = Selected?.Address;
            Devices = await service.GetDevicesAsync();
            Selected = Devices.FirstOrDefault(device => device.Address == previous) ?? OnlyAirPods();
            Feedback = Devices.Length == 0 ? "Pair your AirPods in Windows Settings, then refresh." : "";
        }
        catch (Exception error)
        {
            Feedback = ErrorMessage(error);
        }
        finally
        {
            SetBusy(false);
            Live.SelectDevice(Selected?.Address);
        }
        await CheckPlaybackAsync();
    }

    private BluetoothDevice? OnlyAirPods()
    {
        var matches = Devices.Where(device => device.Name.Contains("AirPods", StringComparison.OrdinalIgnoreCase)).Take(2).ToArray();
        return matches.Length == 1 ? matches[0] : null;
    }

    public async Task CheckPlaybackAsync()
    {
        if (busy || checkingRevision == revision || Selected is not { } device) return;
        int started = revision;
        checkingRevision = started;
        try
        {
            await ReadConnectionAsync(device.Address, started);
        }
        finally
        {
            if (checkingRevision == started) checkingRevision = null;
        }
    }

    private async Task ReadConnectionAsync(ulong address, int started)
    {
        try
        {
            var state = await service.GetConnectionStateAsync(address);
            if (started == revision)
            {
                string status = state.PlaybackActive ? "Windows playback active" :
                    state.BluetoothConnected ? "Bluetooth connected · playback inactive" :
                    "Not connected to Windows";
                ShowConnection(state, status);
            }
        }
        catch (Exception)
        {
            if (started == revision) ShowConnection(null, "Windows connection status unavailable");
        }
    }

    public Task UpdateLiveAsync()
    {
        int started = revision;
        return Live.UpdateAsync(async () =>
        {
            if (started != revision || busy || !IsPlaybackActive) return;
            string message;
            try
            {
                message = await service.PauseCurrentMediaAsync()
                    ? "Paused after AirPod removal."
                    : "Windows did not pause its current media session.";
            }
            catch (Exception error)
            {
                message = "Automatic pause failed. " + ErrorMessage(error);
            }
            if (started == revision && !busy) Feedback = message;
        });
    }

    public async Task SwitchAsync(bool connected)
    {
        if (!(connected ? CanConnect : CanRelease) || Selected is not { } device) return;
        SetBusy(true);
        int started = revision;
        Feedback = connected ? "Connecting to Windows…" : "Releasing from Windows…";
        try
        {
            await service.SetPlaybackStateAsync(device.Address, connected);
            Feedback = "";
        }
        catch (Exception error)
        {
            Feedback = ErrorMessage(error);
        }
        finally
        {
            await ReadConnectionAsync(device.Address, started);
            SetBusy(false);
        }
    }

    private static string ErrorMessage(Exception error) => error is DllNotFoundException or BadImageFormatException
        ? "Build the Windows x64 DLL and place it beside the app." : error.Message;

    private void ShowConnection(AirPodsConnectionState? value, string status)
    {
        bool changed = connection != value;
        connection = value;
        Playback = status;
        if (changed) UpdateActions();
    }

    private void UpdateActions()
    {
        Changed(nameof(CanConnect));
        Changed(nameof(CanRelease));
        Changed(nameof(IsPlaybackActive));
        Changed(nameof(SelectedMarker));
        Changed(nameof(CanSwitch));
        Changed(nameof(SwitchLabel));
        Changed(nameof(ShowSecondaryRelease));
    }

    private void SetBusy(bool value)
    {
        busy = value;
        if (value) revision++;
        Changed(nameof(CanRefresh));
        UpdateActions();
    }

    private bool Set<T>(ref T field, T value, [CallerMemberName] string name = "")
    {
        if (EqualityComparer<T>.Default.Equals(field, value)) return false;
        field = value;
        Changed(name);
        return true;
    }

    private void Changed(string name) => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

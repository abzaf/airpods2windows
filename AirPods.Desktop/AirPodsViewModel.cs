using System.ComponentModel;
using System.Runtime.CompilerServices;
using AirPods.Interop;

namespace AirPods.Desktop;

public sealed class AirPodsViewModel(IAirPodsService service, bool mock) : INotifyPropertyChanged
{
    private BluetoothDevice[] devices = [];
    private BluetoothDevice? selected;
    private bool busy;
    private bool checking;
    private int revision;
    private string playback = "";
    private string feedback = "";

    public event PropertyChangedEventHandler? PropertyChanged;
    public bool IsMock { get; } = mock;
    public LiveStatusViewModel Live { get; } = new(mock ? new MockBleService() : new NativeBleService());
    public BluetoothDevice[] Devices { get => devices; private set => Set(ref devices, value); }
    public string Playback { get => playback; private set => Set(ref playback, value); }
    public string Feedback
    {
        get => feedback;
        private set { if (Set(ref feedback, value)) Changed(nameof(HasFeedback)); }
    }
    public bool HasFeedback => Feedback.Length > 0;
    public bool HasSelection => Selected is not null;
    public string DeviceTitle => Selected?.Name ?? "AirPods Switcher";
    public bool CanRefresh => !busy;
    public bool CanSwitch => !busy && Selected is not null;

    public BluetoothDevice? Selected
    {
        get => selected;
        set
        {
            if (!Set(ref selected, value)) return;
            revision++;
            Playback = value is null ? "" : "Checking Windows playback…";
            if (!busy)
            {
                Feedback = "";
                Live.SelectDevice(value?.Address);
            }
            Changed(nameof(CanSwitch));
            Changed(nameof(HasSelection));
            Changed(nameof(DeviceTitle));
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
        if (busy || checking || Selected is not { } device) return;
        checking = true;
        int started = revision;
        try
        {
            bool connected = await service.GetPlaybackStateAsync(device.Address);
            if (started == revision) ShowPlayback(connected);
        }
        catch (Exception)
        {
            if (started == revision) Playback = "Windows playback status unavailable";
        }
        finally
        {
            checking = false;
        }
    }

    public async Task SwitchAsync(bool connected)
    {
        if (!CanSwitch || Selected is not { } device) return;
        SetBusy(true);
        Feedback = connected ? "Connecting to Windows…" : "Releasing from Windows…";
        try
        {
            await service.SetPlaybackStateAsync(device.Address, connected);
            ShowPlayback(connected);
            Feedback = connected ? "Play audio to verify the output." : "Start playback on your iPhone.";
        }
        catch (Exception error)
        {
            Feedback = ErrorMessage(error);
        }
        finally
        {
            SetBusy(false);
        }
    }

    private static string ErrorMessage(Exception error) => error is DllNotFoundException or BadImageFormatException
        ? "Build the Windows x64 DLL and place it beside the app." : error.Message;

    private void ShowPlayback(bool connected) =>
        Playback = connected ? "Connected to Windows" : "Not connected to Windows for playback";

    private void SetBusy(bool value)
    {
        busy = value;
        if (value) revision++;
        Changed(nameof(CanRefresh));
        Changed(nameof(CanSwitch));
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

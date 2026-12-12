using System.ComponentModel;
using System.Globalization;
using System.Runtime.CompilerServices;
using AirPods.Interop;

namespace AirPods.Desktop;

public sealed class LiveStatusViewModel(IBleService service, bool mock) : INotifyPropertyChanged
{
    private ulong? address;
    private string members = "";
    private string message = "";
    private BleSnapshot snapshot = BleSnapshot.Empty;
    private IBleMonitor? monitor;
    private bool opening;
    private int revision;
    private Task start = Task.CompletedTask;
    private Task stop = Task.CompletedTask;

    public event PropertyChangedEventHandler? PropertyChanged;
    public bool HasDevice => address is not null;
    public bool NeedsAddresses => !mock;
    public bool CanEdit => !opening && monitor is null;
    public bool CanToggle => HasDevice && !opening;
    public string Action => monitor is null ? "Start live status" : "Stop live status";
    public string Members { get => members; set { members = value ?? ""; Changed(); } }
    public string Message { get => message; private set { if (message == value) return; message = value; Changed(); } }
    public string Left => Format(snapshot.Left, true);
    public string Right => Format(snapshot.Right, true);
    public string Case => Format(snapshot.Case, false);

    public void SelectDevice(ulong? selected)
    {
        if (address == selected) return;
        address = selected;
        Stop();
        Members = "";
        Changed(nameof(HasDevice));
        NotifyControls();
    }

    public Task ToggleAsync()
    {
        if (!CanToggle) return Task.CompletedTask;
        if (monitor is not null)
        {
            Stop();
            return stop;
        }
        start = StartAsync();
        return start;
    }

    public void Read()
    {
        if (monitor is null) return;
        try
        {
            var current = monitor.Read();
            Show(current);
            Message = current == BleSnapshot.Empty ? "Waiting for a supported report from your BLE addresses…" : "";
        }
        catch (Exception error)
        {
            Stop();
            Message = error.Message;
        }
    }

    public async Task CloseAsync()
    {
        SelectDevice(null);
        await start;
        await stop;
    }

    private async Task StartAsync()
    {
        ulong[] addresses = [];
        if (!mock && !TryParseMembers(Members, out addresses))
        {
            Message = "Enter your verified BLE addresses as 12 hex digits, separated by commas.";
            return;
        }

        int started = ++revision;
        opening = true;
        NotifyControls();
        Message = "Starting Bluetooth scan…";
        try
        {
            await stop;
            var opened = await service.OpenAsync(addresses);
            if (started != revision)
            {
                await opened.DisposeAsync();
                return;
            }
            monitor = opened;
            Read();
        }
        catch (Exception error)
        {
            if (started == revision)
                Message = error is EntryPointNotFoundException or DllNotFoundException
                    ? "Rebuild AirPodsNative.dll with BLE support." : error.Message;
        }
        finally
        {
            opening = false;
            NotifyControls();
        }
    }

    private void Stop()
    {
        revision++;
        if (monitor is { } previous)
        {
            monitor = null;
            stop = previous.DisposeAsync().AsTask();
        }
        Show(BleSnapshot.Empty);
        Message = "";
        NotifyControls();
    }

    private void Show(BleSnapshot value)
    {
        if (snapshot == value) return;
        snapshot = value;
        Changed(nameof(Left));
        Changed(nameof(Right));
        Changed(nameof(Case));
    }

    private static bool TryParseMembers(string text, out ulong[] members)
    {
        var addresses = new HashSet<ulong>();
        members = [];
        foreach (string entry in text.Split(',', StringSplitOptions.TrimEntries))
        {
            string hex = entry.Replace(":", "").Replace("-", "");
            if (hex.Length != 12 || !ulong.TryParse(hex, NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture,
                    out var member) || member == 0)
                return false;
            addresses.Add(member);
        }
        members = [.. addresses];
        return members.Length != 0;
    }

    private static string Format(BlePart part, bool earbud)
    {
        string battery = part.Battery is int percent ? $"~{percent}%" : "Battery unknown";
        string charging = part.Charging switch { true => "Charging", false => "Not charging", _ => "Charge state unknown" };
        string ear = part.InEar switch { true => "In ear", false => "Out of ear", _ => "Ear status unknown" };
        return earbud ? $"{battery} · {charging} · {ear}" : $"{battery} · {charging}";
    }

    private void NotifyControls()
    {
        Changed(nameof(CanEdit));
        Changed(nameof(CanToggle));
        Changed(nameof(Action));
    }

    private void Changed([CallerMemberName] string name = "") =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

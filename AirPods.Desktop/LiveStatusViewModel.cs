using System.ComponentModel;
using System.Runtime.CompilerServices;
using AirPods.Interop;

namespace AirPods.Desktop;

public sealed class LiveStatusViewModel(IBleService service) : INotifyPropertyChanged
{
    private ulong? address;
    private string message = "";
    private BleSnapshot snapshot = BleSnapshot.Empty;
    private IBleMonitor? monitor;
    private Task transition = Task.CompletedTask;
    private Task update = Task.CompletedTask;
    private int revision;
    private long retryAt;
    private bool closed;

    public event PropertyChangedEventHandler? PropertyChanged;
    public bool HasDevice => address is not null;
    public string Message { get => message; private set { if (message == value) return; message = value; Changed(); } }
    public string Left => Format(snapshot.Left, true);
    public string Right => Format(snapshot.Right, true);
    public string Case => Format(snapshot.Case, false);

    public void SelectDevice(ulong? selected)
    {
        if (address == selected || (closed && selected is not null)) return;
        address = selected;
        retryAt = 0;
        Show(BleSnapshot.Empty);
        Message = selected is null ? "" : "Looking for AirPods readings…";
        Changed(nameof(HasDevice));
        transition = ChangeMonitorAsync(transition, selected, ++revision);
    }

    public Task UpdateAsync()
    {
        if (closed || address is not ulong selected || !transition.IsCompleted) return Task.CompletedTask;
        if (monitor is not { } current)
        {
            if (Environment.TickCount64 < retryAt) return Task.CompletedTask;
            transition = ChangeMonitorAsync(transition, selected, ++revision);
            return transition;
        }
        if (update.IsCompleted) update = ReadAsync(current, revision);
        return update;
    }

    public async Task CloseAsync()
    {
        closed = true;
        SelectDevice(null);
        await transition;
        await update;
    }

    private async Task ChangeMonitorAsync(Task previous, ulong? selected, int started)
    {
        await previous;
        if (started != revision) return;
        try
        {
            if (monitor is { } old)
            {
                monitor = null;
                await old.DisposeAsync();
            }
            if (selected is not ulong address || started != revision) return;
            var opened = await service.OpenAsync(address);
            if (started != revision)
            {
                await opened.DisposeAsync();
                return;
            }
            monitor = opened;
            Message = "Waiting for readings from these AirPods…";
        }
        catch (Exception error)
        {
            if (started == revision) ReportUnavailable(error);
        }
    }

    private async Task ReadAsync(IBleMonitor current, int started)
    {
        try
        {
            var reading = await current.ReadAsync();
            if (started != revision) return;
            Show(reading);
            Message = reading == BleSnapshot.Empty ? "Waiting for readings from these AirPods…" : "";
        }
        catch (Exception error)
        {
            if (started != revision) return;
            ReportUnavailable(error);
            transition = ChangeMonitorAsync(transition, null, ++revision);
        }
    }

    private void ReportUnavailable(Exception error)
    {
        Show(BleSnapshot.Empty);
        Message = error is EntryPointNotFoundException or DllNotFoundException
            ? "Rebuild AirPodsNative.dll with automatic BLE support."
            : "AirPods status unavailable. Retrying automatically…";
        retryAt = Environment.TickCount64 + 5000;
    }

    private void Show(BleSnapshot value)
    {
        if (snapshot == value) return;
        snapshot = value;
        Changed(nameof(Left));
        Changed(nameof(Right));
        Changed(nameof(Case));
    }

    private static string Format(BlePart part, bool earbud)
    {
        string battery = part.Battery is int percent ? $"~{percent}%" : "Battery unknown";
        string charging = part.Charging switch { true => "Charging", false => "Not charging", _ => "Charge state unknown" };
        string ear = part.InEar switch { true => "In ear", false => "Out of ear", _ => "Ear status unknown" };
        return earbud ? $"{battery} · {charging} · {ear}" : $"{battery} · {charging}";
    }

    private void Changed([CallerMemberName] string name = "") =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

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
    public string LeftBattery => Battery(snapshot.Left);
    public string RightBattery => Battery(snapshot.Right);
    public string CaseBattery => Battery(snapshot.Case);
    public string Left => Status(snapshot.Left, true);
    public string Right => Status(snapshot.Right, true);
    public string Case => Status(snapshot.Case, false);

    public void SelectDevice(ulong? selected)
    {
        if (address == selected || (closed && selected is not null)) return;
        address = selected;
        Changed(nameof(HasDevice));
        Restart();
    }

    public void Restart()
    {
        if (closed && address is not null) return;
        retryAt = 0;
        Show(BleSnapshot.Empty);
        Message = address is null ? "" : "Looking for AirPods readings…";
        transition = ChangeMonitorAsync(transition, address, ++revision);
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
            Message = "Waiting for a matching AirPods report…";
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
            Message = reading == BleSnapshot.Empty ? "Waiting for a matching AirPods report…" : "";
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
        Changed(nameof(LeftBattery));
        Changed(nameof(RightBattery));
        Changed(nameof(CaseBattery));
        Changed(nameof(Left));
        Changed(nameof(Right));
        Changed(nameof(Case));
    }

    private static string Battery(BlePart part) => part.Battery is int percent ? $"~{percent}%" : "Unknown";

    private static string Status(BlePart part, bool earbud)
    {
        if (part.Charging == true) return "Charging";
        if (!earbud) return part.Charging == false ? "Not charging" : "Charge status unknown";
        return part.InEar switch { true => "In ear", false => "Out of ear", _ => "Ear status unknown" };
    }

    private void Changed([CallerMemberName] string name = "") =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

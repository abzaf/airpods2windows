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
    private bool hasReading;
    private EarCheckStep earStep;

    public event PropertyChangedEventHandler? PropertyChanged;
    public bool HasDevice => address is not null;
    public bool CanIdentify => monitor is not null && hasReading && snapshot == BleSnapshot.Empty &&
        earStep is not (EarCheckStep.BothIn or EarCheckStep.LeftOut or EarCheckStep.LeftBack);
    public string Message { get => message; private set { if (message == value) return; message = value; Changed(); } }
    public string Left => Format(snapshot.Left, true);
    public string Right => Format(snapshot.Right, true);
    public string Case => Format(snapshot.Case, false);

    public void SelectDevice(ulong? selected)
    {
        if (address == selected || (closed && selected is not null)) return;
        address = selected;
        hasReading = false;
        earStep = EarCheckStep.Idle;
        retryAt = 0;
        Show(BleSnapshot.Empty);
        Message = selected is null ? "" : "Looking for AirPods readings…";
        Changed(nameof(HasDevice));
        Changed(nameof(CanIdentify));
        transition = ChangeMonitorAsync(transition, selected, ++revision);
    }

    public void Identify()
    {
        if (!CanIdentify || monitor is not { } current) return;
        try
        {
            current.BeginEarCheck();
            SetEarStep(EarCheckStep.BothIn);
        }
        catch (Exception error)
        {
            ReportUnavailable(error);
        }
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
            hasReading = false;
            earStep = EarCheckStep.Idle;
            Changed(nameof(CanIdentify));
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
            hasReading = true;
            Show(reading);
            SetEarStep(current.GetEarCheckStep());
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
        hasReading = false;
        Show(BleSnapshot.Empty);
        Changed(nameof(CanIdentify));
        Message = error is EntryPointNotFoundException or DllNotFoundException
            ? "Rebuild AirPodsNative.dll with automatic BLE support."
            : "AirPods status unavailable. Retrying automatically…";
        retryAt = Environment.TickCount64 + 5000;
    }

    private void SetEarStep(EarCheckStep step)
    {
        earStep = step;
        Message = step switch
        {
            EarCheckStep.BothIn => "Put both AirPods in your ears and wait for the next step.",
            EarCheckStep.LeftOut => "Take the left AirPod out. Leave the right one in.",
            EarCheckStep.LeftBack => "Put the left AirPod back in.",
            _ when snapshot != BleSnapshot.Empty => "",
            EarCheckStep.Failed => "Couldn’t confirm one pair. Keep the case closed and try again.",
            _ => "Waiting for readings from these AirPods…",
        };
        Changed(nameof(CanIdentify));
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

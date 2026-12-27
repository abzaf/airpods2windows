using System.ComponentModel;
using System.Runtime.CompilerServices;
using AirPods.Interop;

namespace AirPods.Desktop;

public sealed class LiveStatusViewModel(IBleService service) : INotifyPropertyChanged
{
    private ulong? address;
    private BleSnapshot snapshot = BleSnapshot.Empty;
    private IBleMonitor? monitor;
    private Task transition = Task.CompletedTask;
    private Task update = Task.CompletedTask;
    private int revision;
    private long retryAt;
    private bool closed;

    public event PropertyChangedEventHandler? PropertyChanged;
    public bool CanVerify => service is NativeBleService && address.HasValue && !closed;
    public string VerificationStatus => !CanVerify ? "" : snapshot.Verification switch
    {
        VerificationStep.Open => "Open the lid and wait for the close prompt.",
        VerificationStep.Close => "Close the lid and wait for the reopen prompt.",
        VerificationStep.Reopen => "Reopen the lid and wait for verification.",
        VerificationStep.Matched when !HasLeftEar || !HasRightEar => "Verified. Waiting for fresh ear readings.",
        VerificationStep.Matched => "AirPods verified for this session.",
        VerificationStep.TimedOut => "No matching report arrived for the last lid step. Close the lid and retry.",
        VerificationStep.Unavailable => "Bluetooth monitoring stopped. Close the lid and retry.",
        VerificationStep.Ambiguous => "The lid sequence did not verify a unique pair. Close the lid and retry.",
        _ => "Put both AirPods in the case and close the lid before verifying."
    };

    private bool HasLeftEar => snapshot.Left.InEar.HasValue;
    private bool HasRightEar => snapshot.Right.InEar.HasValue;

    public Task VerifyAsync()
    {
        if (!CanVerify) return Task.CompletedTask;
        Show(BleSnapshot.Empty with { Verification = VerificationStep.Open });
        transition = ChangeMonitorAsync(transition, address, ++revision);
        return transition;
    }

    public bool HasMatchedReadings => HasLeftReading || HasRightReading || HasCaseReading;
    public bool HasLeftReading => HasLeftBattery || Left.Length > 0;
    public bool HasRightReading => HasRightBattery || Right.Length > 0;
    public bool HasCaseReading => HasCaseBattery || Case.Length > 0;
    public bool HasLeftBattery => snapshot.Left.Battery.HasValue;
    public bool HasRightBattery => snapshot.Right.Battery.HasValue;
    public bool HasCaseBattery => snapshot.Case.Battery.HasValue;
    public int LeftPercent => snapshot.Left.Battery.GetValueOrDefault();
    public int RightPercent => snapshot.Right.Battery.GetValueOrDefault();
    public int CasePercent => snapshot.Case.Battery.GetValueOrDefault();
    public string Left => Status(snapshot.Left, true);
    public string Right => Status(snapshot.Right, true);
    public string Case => Status(snapshot.Case, false);

    public void SelectDevice(ulong? selected)
    {
        if (address == selected || (closed && selected is not null)) return;
        address = selected;
        Restart();
        Changed(nameof(CanVerify));
        Changed(nameof(VerificationStatus));
    }

    private void Restart()
    {
        if (closed && address is not null) return;
        retryAt = 0;
        Show(BleSnapshot.Empty);
        transition = ChangeMonitorAsync(transition, service is NativeBleService ? null : address, ++revision);
    }

    public Task UpdateAsync()
    {
        if (closed || address is not ulong selected || !transition.IsCompleted) return Task.CompletedTask;
        if (monitor is not { } current)
        {
            if (CanVerify || Environment.TickCount64 < retryAt) return Task.CompletedTask;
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
        }
        catch (Exception)
        {
            if (started == revision) MarkUnavailable();
        }
    }

    private async Task ReadAsync(IBleMonitor current, int started)
    {
        try
        {
            var reading = await current.ReadAsync();
            if (started != revision) return;
            Show(reading);
        }
        catch (Exception)
        {
            if (started != revision) return;
            MarkUnavailable();
            transition = ChangeMonitorAsync(transition, null, ++revision);
        }
    }

    private void MarkUnavailable()
    {
        Show(BleSnapshot.Empty with { Verification = CanVerify ? VerificationStep.Unavailable : null });
        retryAt = Environment.TickCount64 + 5000;
    }

    private void Show(BleSnapshot value)
    {
        if (snapshot == value) return;
        snapshot = value;
        Changed(nameof(HasMatchedReadings));
        Changed(nameof(VerificationStatus));
        Changed(nameof(HasLeftReading));
        Changed(nameof(HasRightReading));
        Changed(nameof(HasCaseReading));
        Changed(nameof(HasLeftBattery));
        Changed(nameof(HasRightBattery));
        Changed(nameof(HasCaseBattery));
        Changed(nameof(LeftPercent));
        Changed(nameof(RightPercent));
        Changed(nameof(CasePercent));
        Changed(nameof(Left));
        Changed(nameof(Right));
        Changed(nameof(Case));
    }

    private static string Status(BlePart part, bool earbud)
    {
        if (!earbud)
            return part.Charging switch { true => "Charging", false => "Not charging", _ => "" };
        return (part.InEar, part.Charging) switch
        {
            (true, true) => "In ear · Charging",
            (false, true) => "Out of ear · Charging",
            (true, _) => "In ear",
            (false, _) => "Out of ear",
            (null, true) => "Charging",
            _ => ""
        };
    }

    private void Changed([CallerMemberName] string name = "") =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace AirPods.Interop;

public enum VerificationStep { Open, Close, Reopen, Matched, TimedOut, Ambiguous, Unavailable }

public sealed record BlePart(int? Battery, bool? Charging, bool? InEar);
public sealed record BleSnapshot(BlePart Left, BlePart Right, BlePart Case)
{
    public VerificationStep? Verification { get; init; }
    private static readonly BlePart Unknown = new(null, null, null);
    public static readonly BleSnapshot Empty = new(Unknown, Unknown, Unknown);
}

public interface IBleMonitor : IAsyncDisposable
{
    Task<BleSnapshot> ReadAsync();
}

public interface IBleService
{
    Task<IBleMonitor> OpenAsync(ulong pairedAddress);
}

public sealed partial class NativeBleService : IBleService
{
    private const string Library = "AirPodsNative";
    private const int DeviceUnavailable = unchecked((int)0x800710DF);

    [StructLayout(LayoutKind.Sequential)]
    private struct NativePart
    {
        public int Battery;
        public int Charging;
        public int InEar;

        public readonly BlePart Read() => new(Battery < 0 ? null : Battery,
            Charging < 0 ? null : Charging != 0, InEar < 0 ? null : InEar != 0);
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct NativeSnapshot
    {
        public NativePart Left;
        public NativePart Right;
        public NativePart Case;
    }

    [LibraryImport(Library, EntryPoint = "ap_ble_open_for_verification")]
    private static partial int Open(ulong pairedAddress, out nint handle);
    [LibraryImport(Library, EntryPoint = "ap_ble_read")]
    private static partial int Read(MonitorHandle handle, out NativeSnapshot snapshot);
    [LibraryImport(Library, EntryPoint = "ap_ble_get_verification_step")]
    private static partial int ReadVerification(MonitorHandle handle, out VerificationStep step);
    [LibraryImport(Library, EntryPoint = "ap_ble_close")]
    private static partial void CloseMonitor(nint handle);
    [LibraryImport(Library, EntryPoint = "ap_ble_save_irk")]
    private static unsafe partial int StoreIdentityKey(ulong pairedAddress, byte* key, uint size);

    public static unsafe void SetIdentityKey(ulong address, byte[]? key)
    {
        fixed (byte* bytes = key)
            Marshal.ThrowExceptionForHR(StoreIdentityKey(address, bytes, (uint)(key?.Length ?? 0)),
                new IntPtr(-1));
    }

    public Task<IBleMonitor> OpenAsync(ulong pairedAddress) => Task.Run<IBleMonitor>(() => OpenMonitor(pairedAddress));

    private static NativeMonitor OpenMonitor(ulong pairedAddress)
    {
        var handle = new MonitorHandle();
        Marshal.ThrowExceptionForHR(Open(pairedAddress, out nint pointer), new IntPtr(-1));
        handle.Attach(pointer);
        return new NativeMonitor(handle);
    }

    private sealed class MonitorHandle : SafeHandleZeroOrMinusOneIsInvalid
    {
        public MonitorHandle() : base(ownsHandle: true) { }
        public void Attach(nint pointer) => SetHandle(pointer);

        protected override bool ReleaseHandle()
        {
            CloseMonitor(handle);
            return true;
        }
    }

    private sealed class NativeMonitor(MonitorHandle handle) : IBleMonitor
    {
        public Task<BleSnapshot> ReadAsync() => Task.Run(() =>
        {
            int result = NativeBleService.Read(handle, out var snapshot);
            if (result == DeviceUnavailable)
                throw new InvalidOperationException("Windows stopped Bluetooth scanning. Check Bluetooth and start again.");
            Marshal.ThrowExceptionForHR(result, new IntPtr(-1));
            Marshal.ThrowExceptionForHR(ReadVerification(handle, out var step), new IntPtr(-1));
            return new BleSnapshot(snapshot.Left.Read(), snapshot.Right.Read(), snapshot.Case.Read())
            {
                Verification = step
            };
        });

        public ValueTask DisposeAsync() => new(Task.Run(handle.Dispose));

    }
}

public sealed class MockBleService : IBleService
{
    public Task<IBleMonitor> OpenAsync(ulong pairedAddress) => Task.FromResult<IBleMonitor>(new Monitor());

    private sealed class Monitor : IBleMonitor
    {
        private readonly long started = Environment.TickCount64;

        public Task<BleSnapshot> ReadAsync()
        {
            bool wearing = (Environment.TickCount64 - started) / 4000 % 2 == 0;
            return Task.FromResult(new BleSnapshot(new(80, false, wearing), new(90, !wearing, wearing), new(60, false, null)));
        }

        public ValueTask DisposeAsync() => ValueTask.CompletedTask;
    }
}

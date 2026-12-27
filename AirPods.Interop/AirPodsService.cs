using System.Runtime.InteropServices;

namespace AirPods.Interop;

public sealed record BluetoothDevice(ulong Address, string Name)
{
    public string DisplayName => System.Text.RegularExpressions.Regex.Replace(
        Name, @"\s+(['’])\s*s\b|(['’])\s+s\b", "$1$2s",
        System.Text.RegularExpressions.RegexOptions.IgnoreCase);

    public bool IsAirPods => Name.Contains("AirPods", StringComparison.OrdinalIgnoreCase);
    public string Label => $"{Name} ({Address:X12})";
}

public readonly record struct AirPodsConnectionState(bool PlaybackActive, bool BluetoothConnected);

public interface IAirPodsService
{
    Task<BluetoothDevice[]> GetDevicesAsync();
    Task<bool> GetPlaybackStateAsync(ulong address);
    Task<AirPodsConnectionState> GetConnectionStateAsync(ulong address);
    Task SetPlaybackStateAsync(ulong address, bool connected);
}

public sealed partial class NativeAirPodsService : IAirPodsService
{
    private const string Library = "AirPodsNative";
    private const int InsufficientBuffer = unchecked((int)0x8007007A);
    private const int TimedOut = unchecked((int)0x800705B4);
    private const int NotFound = unchecked((int)0x80070490);

    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct NativeDevice
    {
        public ulong Address;
        public fixed char Name[248];
    }

    [LibraryImport(Library, EntryPoint = "ap_get_api_version")]
    private static partial uint GetApiVersion();
    [LibraryImport(Library, EntryPoint = "ap_get_devices")]
    private static unsafe partial int GetDevices(NativeDevice* output, uint capacity, out uint count);
    [LibraryImport(Library, EntryPoint = "ap_get_state")]
    private static partial int GetState(ulong address, out int active);
    [LibraryImport(Library, EntryPoint = "ap_get_connection_state")]
    private static partial int GetConnectionState(ulong address, out int playback, out int bluetooth);
    [LibraryImport(Library, EntryPoint = "ap_connect")]
    private static partial int Connect(ulong address);
    [LibraryImport(Library, EntryPoint = "ap_pause_current_media")]
    private static partial int PauseCurrentMedia();
    [LibraryImport(Library, EntryPoint = "ap_disconnect")]
    private static partial int Disconnect(ulong address);

    public Task<BluetoothDevice[]> GetDevicesAsync() => Task.Run(ReadDevices);

    public Task<bool> GetPlaybackStateAsync(ulong address) => Task.Run(() =>
    {
        Check(GetState(address, out var active));
        return active != 0;
    });

    public Task<AirPodsConnectionState> GetConnectionStateAsync(ulong address) => Task.Run(() =>
    {
        Check(GetConnectionState(address, out var playback, out var bluetooth));
        return new AirPodsConnectionState(playback != 0, bluetooth != 0);
    });

    public Task SetPlaybackStateAsync(ulong address, bool connected) => Task.Run(() =>
    {
        if (connected)
        {
            Check(Connect(address));
            return;
        }

        // A failed or unavailable pause must not prevent releasing the AirPods.
        _ = PauseCurrentMedia();
        Check(Disconnect(address));
    });

    private static unsafe BluetoothDevice[] ReadDevices()
    {
        if (GetApiVersion() != 1) throw new InvalidOperationException("Incompatible AirPodsNative.dll.");
        Check(GetDevices(null, 0, out var count));
        for (int attempt = 0; attempt < 3; attempt++)
        {
            if (count == 0) return [];
            var native = new NativeDevice[count];
            fixed (NativeDevice* buffer = native)
            {
                int result = GetDevices(buffer, (uint)native.Length, out count);
                if (result == InsufficientBuffer) continue;
                Check(result);
                var devices = new BluetoothDevice[count];
                for (int index = 0; index < devices.Length; index++)
                {
                    var name = new ReadOnlySpan<char>(buffer[index].Name, 248);
                    int end = name.IndexOf('\0');
                    if (end >= 0) name = name[..end];
                    devices[index] = new BluetoothDevice(buffer[index].Address,
                        name.IsEmpty ? "Unnamed Bluetooth device" : name.ToString());
                }
                return devices;
            }
        }
        throw new InvalidOperationException("The paired-device list changed. Try refreshing again.");
    }

    private static void Check(int result)
    {
        if (result == TimedOut) throw new TimeoutException("The Windows audio operation timed out.");
        if (result == NotFound) throw new InvalidOperationException("Check Windows pairing and the device’s audio availability.");
        Marshal.ThrowExceptionForHR(result, new IntPtr(-1));
    }
}

public sealed class MockAirPodsService : IAirPodsService
{
    private static readonly BluetoothDevice[] Devices = [new(0x001122334455, "AirPods Pro 3")];
    private bool connected;

    public Task<BluetoothDevice[]> GetDevicesAsync() => Task.FromResult(Devices);
    public Task<bool> GetPlaybackStateAsync(ulong address) => Task.FromResult(connected);
    public Task<AirPodsConnectionState> GetConnectionStateAsync(ulong address) =>
        Task.FromResult(new AirPodsConnectionState(connected, connected));

    public async Task SetPlaybackStateAsync(ulong address, bool connected)
    {
        await Task.Delay(350);
        this.connected = connected;
    }
}

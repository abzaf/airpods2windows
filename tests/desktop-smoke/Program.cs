using System.Reflection;
using AirPods.Desktop;
using AirPods.Interop;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Headless;
using Avalonia.Input;
using Avalonia.Threading;
using Avalonia.VisualTree;

SmokeApp.BuildAvaloniaApp().SetupWithoutStarting();
using var finished = new CancellationTokenSource();
Exception? failure = null;
string output = args.Length == 0 ? Path.Combine(Path.GetTempPath(), "airpods-smoke") : args[0];
Directory.CreateDirectory(output);
Dispatcher.UIThread.Post(async () =>
{
    try { await Run(); }
    catch (Exception error) { failure = error; }
    finally { finished.Cancel(); }
});
Dispatcher.UIThread.MainLoop(finished.Token);
if (failure is not null) throw failure;

async Task Run()
{
    await VerifyAutomaticPause();
    var service = new TestDevices();
    var vm = new AirPodsViewModel(service, true);
    var window = new MainWindow { DataContext = vm };
    window.Show();
    var version = typeof(MainWindow).Assembly
        .GetCustomAttribute<AssemblyInformationalVersionAttribute>()!.InformationalVersion.Split('+')[0];
    Require(window.Title == $"AirPods Switcher {version}", "Window title identifies the application version");
    await WaitFor(() => vm.CanConnect);
    await WaitFor(() => vm.Live.HasMatchedReadings);
    var picker = window.FindControl<ListBox>("DevicePicker")!;
    var primary = window.GetVisualDescendants().OfType<Button>().Single(b => b.Classes.Contains("primary"));
    var release = window.GetVisualDescendants().OfType<Button>()
        .Single(b => b.Content?.ToString() == "Release from Windows" && !b.Classes.Contains("primary"));

    Require(picker.ItemCount == 2 && vm.Selected?.Address == TestDevices.AirPods, "AirPods auto-selected");
    Require(primary.IsEnabled && primary.Content?.ToString() == "Switch to AirPods", "Connect available initially");
    Require(!release.IsVisible, "Only primary action shown initially");
    Require(window.ClientSize.Width == 380 && primary.Bounds.Height >= 36 &&
        primary.Bounds.Width < window.ClientSize.Width - 40, "Compact window and content-width action");
    await Capture("ready");
    await Scale(1.5);
    await Capture("ready-150");
    await Scale(1);

    // Tab from the device list to the switch action and activate using Enter.
    var selectedItem = (ListBoxItem)picker.ContainerFromIndex(0)!;
    Require(selectedItem.Focus(), "Focus device row");
    await Key(PhysicalKey.Tab);
    Require(primary.IsFocused, "Tab reaches the primary action");
    await Capture("keyboard-focus");

    // Exercise the same button and keyboard activation as a desktop user.
    await Key(PhysicalKey.Enter);
    await WaitFor(() => !vm.CanSwitch);
    Require(!primary.IsEnabled && vm.Feedback.Contains("Connecting"), "Busy state disables switch and gives feedback");
    await Capture("busy");
    await Scale(1.5);
    await Capture("busy-150");
    await Scale(1);
    await WaitFor(() => vm.IsPlaybackActive && vm.CanSwitch);
    Require(service.LastSwitch == (TestDevices.AirPods, true), "Connect targets selected Bluetooth address");
    Require(primary.Content?.ToString() == "Release from Windows", "Primary changes to Release");
    Require(window.GetVisualDescendants().OfType<TextBlock>().Any(t =>
        t.IsVisible && t.Text == "✓ Current output"), "Active render endpoint marked on row");
    await Capture("connected");
    await Scale(1.5);
    await Capture("connected-150");
    await Scale(1);

    await Press(primary, PhysicalKey.Space);
    await WaitFor(() => vm.CanConnect);
    Require(service.LastSwitch == (TestDevices.AirPods, false), "Release targets the same address");

    // Bluetooth connected without playback must retain both actions.
    service.SetBluetoothOnly(TestDevices.AirPods);
    await vm.CheckPlaybackAsync();
    await WaitFor(() => vm.CanConnect && vm.CanRelease && release.IsVisible);
    await Capture("bluetooth-only");
    await Press(release, PhysicalKey.Space);
    await WaitFor(() => vm.CanConnect && !vm.CanRelease);
    Require(service.LastSwitch == (TestDevices.AirPods, false), "Secondary release handles Bluetooth-only state");

    // Motion through the list with arrow keys changes the selected address.
    var item = (ListBoxItem)picker.ContainerFromIndex(0)!;
    await Press(item, PhysicalKey.ArrowDown);
    await WaitFor(() => vm.Selected?.Address == TestDevices.Other);
    Require(vm.CanConnect, "Keyboard selects another device");
    picker.SelectedIndex = 0;
    await WaitFor(() => vm.Selected?.Address == TestDevices.AirPods);
    await WaitFor(() => vm.CanConnect);

    service.FailNext = true;
    await Press(primary, PhysicalKey.Space);
    await WaitFor(() => vm.CanConnect && vm.Feedback.Contains("out of range"));
    Require(!vm.IsPlaybackActive, "Failure does not falsely mark playback active");
    await Capture("failure");

    // Refresh with a long name and then no devices; check wrapping and hidden telemetry.
    service.Devices = [new(TestDevices.AirPods, "Abdullah’s AirPods Pro 3 — Personal Wireless Headphones"), new(TestDevices.Other, "Studio Headphones")];
    await vm.RefreshAsync();
    await WaitFor(() => vm.CanConnect);
    await Capture("long-name");
    await Scale(1.5);
    await Capture("long-name-150");
    await Scale(1);

    service.Devices = [new(TestDevices.AirPods, "AirPods Pro 3"), new(TestDevices.Other, "Studio Headphones"),
        .. Enumerable.Range(1, 8).Select(n => new BluetoothDevice((ulong)n, $"Paired device {n}"))];
    await vm.RefreshAsync();
    await WaitFor(() => vm.CanConnect);
    Require(picker.ItemCount == 10 && picker.Bounds.Height <= 180, "Large paired list stays in bounded viewport");
    await Capture("overflow");

    service.Devices = [];
    await vm.RefreshAsync();
    await WaitFor(() => !vm.HasSelection && !vm.Live.HasMatchedReadings);
    Require(!primary.IsEnabled && picker.ItemCount == 0 && vm.Feedback.Contains("Pair your AirPods"), "Empty state disables switch, omits telemetry and gives pairing guidance");
    await Capture("empty");
    await Scale(1.5);
    await Capture("empty-150");
    await Scale(1);
    service.Devices = [new(TestDevices.AirPods, "AirPods Pro 3"), new(TestDevices.Other, "Studio Headphones")];
    await vm.RefreshAsync();
    await WaitFor(() => vm.CanConnect);

    // X should hide instead of disposing the window; reopening preserves selection.
    window.Close();
    Require(!window.IsVisible, "Close hides window");
    window.Show();
    Require(vm.Selected?.Address == TestDevices.AirPods, "Reopen retains selection");
    await window.PrepareToQuitAsync();
    window.Hide();
    Console.WriteLine("PASS: switch, release, Bluetooth-only, keyboard selection, failure, hide/reopen.");

    async Task Capture(string name)
    {
        await Task.Delay(100);
        Dispatcher.UIThread.RunJobs();
        using var image = window.CaptureRenderedFrame() ?? throw new Exception("No rendered frame");
        Require(Math.Abs(image.PixelSize.Width - 380 * window.RenderScaling) <= 1, "Frame width at scale");
        image.Save(Path.Combine(output, name + ".png"), Avalonia.Media.Imaging.PngBitmapEncoderOptions.Default);
    }

    async Task Scale(double scaling)
    {
        window.SetRenderScaling(scaling);
        await Task.Delay(100);
        Dispatcher.UIThread.RunJobs();
        Require(window.RenderScaling == scaling, $"Render scale {scaling:P0}");
    }

    async Task Press(Control control, PhysicalKey key)
    {
        Require(control.Focus(), "Focus " + control.GetType().Name);
        await Key(key);
    }

    async Task Key(PhysicalKey key)
    {
        window.KeyPressQwerty(key, RawInputModifiers.None);
        window.KeyReleaseQwerty(key, RawInputModifiers.None);
        await Task.Delay(20);
    }
}

static async Task VerifyAutomaticPause()
{
    var service = new TestDevices();
    var ble = new TestEarReadings();
    var vm = new AirPodsViewModel(service, true, ble);
    service.SetConnected(TestDevices.AirPods, true);
    await vm.RefreshAsync();

    await Report(false, true);
    Require(service.PauseRequests == 0, "Initial out-of-ear reading does not pause");
    await Report(true, true);
    await Report(false, true);
    await Report(false, true);
    Require(service.PauseRequests == 1 && vm.IsPlaybackActive && service.LastSwitch == default,
        "Removing the left AirPod pauses once and keeps the connection");

    await Report(true, true);
    await Report(true, false);
    Require(service.PauseRequests == 2, "Removing the right AirPod also pauses");
    await Report(true, true);
    await Report(null, true);
    await Report(false, true);
    await Report(false, true, caseCharging: true);
    Require(service.PauseRequests == 2, "Missing ear readings and case-only changes do not pause");

    await Report(true, true);
    vm.Selected = vm.Devices.Single(device => device.Address == TestDevices.Other);
    await WaitFor(() => vm.CanConnect);
    await Report(false, true);
    vm.Selected = vm.Devices.Single(device => device.Address == TestDevices.AirPods);
    await WaitFor(() => vm.IsPlaybackActive);
    await Report(false, true);
    Require(service.PauseRequests == 2, "Changing the selected device resets the removal baseline");

    service.SetConnected(TestDevices.AirPods, false);
    await vm.CheckPlaybackAsync();
    await Report(true, true);
    await Report(false, false);
    Require(service.PauseRequests == 2, "Removing AirPods with Windows playback inactive does not pause");
    await vm.Live.CloseAsync();

    Task Report(bool? left, bool? right, bool? caseCharging = null)
    {
        ble.Snapshot = new(new(null, null, left), new(null, null, right), new(null, caseCharging, null));
        return vm.UpdateLiveAsync();
    }
}

static void Require(bool condition, string message)
{
    if (!condition) throw new InvalidOperationException(message);
    Console.WriteLine("PASS: " + message);
}
static async Task WaitFor(Func<bool> predicate)
{
    for (int n = 0; n < 200; n++)
    {
        if (predicate()) return;
        await Task.Delay(25);
    }
    throw new TimeoutException("Expected state did not arrive.");
}

public static class SmokeApp
{
    public static AppBuilder BuildAvaloniaApp() => AppBuilder.Configure<App>().UseSkia()
        .UseHeadless(new AvaloniaHeadlessPlatformOptions { UseHeadlessDrawing = false, ShouldRenderOnUIThread = true });
}

sealed class TestDevices : IAirPodsService
{
    public const ulong AirPods = 0x001122334455;
    public const ulong Other = 0x001122334466;
    private readonly Dictionary<ulong, AirPodsConnectionState> state = new()
    {
        [AirPods] = new(false, false),
        [Other] = new(false, false)
    };
    public (ulong, bool) LastSwitch { get; private set; }
    public int PauseRequests { get; private set; }
    public bool FailNext { get; set; }
    public BluetoothDevice[] Devices { get; set; } =
        [new(AirPods, "AirPods Pro 3"), new(Other, "Studio Headphones")];
    public Task<BluetoothDevice[]> GetDevicesAsync() => Task.FromResult(Devices);
    public Task<bool> GetPlaybackStateAsync(ulong address) => Task.FromResult(state[address].PlaybackActive);
    public Task<AirPodsConnectionState> GetConnectionStateAsync(ulong address) => Task.FromResult(state[address]);
    public void SetBluetoothOnly(ulong address) => state[address] = new(false, true);
    public void SetConnected(ulong address, bool connected) => state[address] = new(connected, connected);
    public Task<bool> PauseCurrentMediaAsync()
    {
        PauseRequests++;
        return Task.FromResult(true);
    }
    public async Task SetPlaybackStateAsync(ulong address, bool connected)
    {
        LastSwitch = (address, connected);
        await Task.Delay(1400);
        if (FailNext)
        {
            FailNext = false;
            throw new InvalidOperationException("Device is out of range.");
        }
        state[address] = new(connected, connected);
    }
}

sealed class TestEarReadings : IBleService, IBleMonitor
{
    public BleSnapshot Snapshot { get; set; } = BleSnapshot.Empty;
    public Task<IBleMonitor> OpenAsync(ulong pairedAddress) => Task.FromResult<IBleMonitor>(this);
    public Task<BleSnapshot> ReadAsync() => Task.FromResult(Snapshot);
    public ValueTask DisposeAsync() => ValueTask.CompletedTask;
}

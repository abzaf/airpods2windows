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
    var service = new TestDevices();
    var vm = new AirPodsViewModel(service, true);
    var window = new MainWindow { DataContext = vm };
    window.Show();
    await WaitFor(() => vm.CanConnect);
    await WaitFor(() => vm.Live.HasMatchedReadings);
    var picker = window.FindControl<ListBox>("DevicePicker")!;
    var primary = window.GetVisualDescendants().OfType<Button>().Single(b => b.Classes.Contains("primary"));
    var release = window.GetVisualDescendants().OfType<Button>()
        .Single(b => b.Content?.ToString() == "Release from Windows" && !b.Classes.Contains("primary"));

    Require(picker.ItemCount == 2 && vm.Selected?.Address == TestDevices.AirPods, "AirPods auto-selected");
    Require(primary.IsEnabled && primary.Content?.ToString() == "Connect to Windows", "Connect available initially");
    Require(!release.IsVisible, "Only primary action shown initially");
    await Capture("ready");

    // Exercise the same button and keyboard activation as a desktop user.
    await Press(primary, PhysicalKey.Space);
    await WaitFor(() => vm.IsPlaybackActive && vm.CanSwitch);
    Require(service.LastSwitch == (TestDevices.AirPods, true), "Connect targets selected Bluetooth address");
    Require(primary.Content?.ToString() == "Release from Windows", "Primary changes to Release");
    Require(window.GetVisualDescendants().OfType<TextBlock>().Any(t =>
        t.IsVisible && t.Text == "✓ Windows playback active"), "Active render endpoint marked on row");
    await Capture("connected");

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
        image.Save(Path.Combine(output, name + ".png"), Avalonia.Media.Imaging.PngBitmapEncoderOptions.Default);
    }

    async Task Press(Control control, PhysicalKey key)
    {
        Require(control.Focus(), "Focus " + control.GetType().Name);
        window.KeyPressQwerty(key, RawInputModifiers.None);
        window.KeyReleaseQwerty(key, RawInputModifiers.None);
        await Task.Delay(20);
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
    public bool FailNext { get; set; }
    public Task<BluetoothDevice[]> GetDevicesAsync() => Task.FromResult<BluetoothDevice[]>(
        [new(AirPods, "AirPods Pro 3"), new(Other, "Studio Headphones")]);
    public Task<bool> GetPlaybackStateAsync(ulong address) => Task.FromResult(state[address].PlaybackActive);
    public Task<AirPodsConnectionState> GetConnectionStateAsync(ulong address) => Task.FromResult(state[address]);
    public void SetBluetoothOnly(ulong address) => state[address] = new(false, true);
    public async Task SetPlaybackStateAsync(ulong address, bool connected)
    {
        LastSwitch = (address, connected);
        await Task.Delay(150);
        if (FailNext)
        {
            FailNext = false;
            throw new InvalidOperationException("Device is out of range.");
        }
        state[address] = new(connected, connected);
    }
}

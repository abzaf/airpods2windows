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
if (failure is not null) System.Runtime.ExceptionServices.ExceptionDispatchInfo.Throw(failure);

async Task Run()
{
    var service = new TestDevices();
    var vm = new AirPodsViewModel(service, true);
    var window = new MainWindow { DataContext = vm };
    window.Show();
    var version = typeof(MainWindow).Assembly
        .GetCustomAttribute<AssemblyInformationalVersionAttribute>()!.InformationalVersion.Split('+')[0];
    Require(window.Title == $"AirPods Switcher {version}", "Window title identifies the application version");
    await WaitFor(() => vm.CanConnect);
    await WaitFor(() => vm.Live.HasMatchedReadings);
    var picker = window.FindControl<Carousel>("DeviceCarousel")!;
    var primary = window.FindControl<Button>("PrimaryButton")!;
    var release = window.FindControl<Button>("ReleaseButton")!;

    Require(picker.ItemCount == 3 && picker.ViewportFraction == 1 && vm.Selected?.Address == TestDevices.AirPods, "AirPods auto-selected");
    Require(primary.IsEnabled && primary.Content?.ToString() == "Switch to AirPods", "Connect available initially");
    Require(!release.IsVisible, "Only primary action shown initially");
    var bar = window.FindControl<Panel>("ControlBar")!;
    Require(window.ClientSize.Width == 380 && bar.Bounds.Height == 64 && primary.Bounds.Height == 48,
        "Compact window and 64 DIP capsule bar with 48 DIP buttons");
    window.RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Light;
    await Capture("three-devices-light-100");
    window.RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Dark;
    await Capture("three-devices-dark-100");
    await Scale(1.5);
    await Capture("three-devices-dark-150");
    await Scale(1);
    window.RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Light;
    await Scale(1.5);
    await Capture("three-devices-light-150");
    await Scale(1);

    // Verify requires a real BLE service. Stage button visibility for the layout capture only.
    var verify = window.FindControl<Button>("VerifyButton")!;
    using (verify.SetValue(Visual.IsVisibleProperty, true, Avalonia.Data.BindingPriority.Animation))
    {
        await CaptureBothThemes("two-buttons");
        Require(verify.Bounds.Height == 48 && primary.Bounds.Height == 48 &&
            Math.Abs(2 * verify.Bounds.Width - primary.Bounds.Width) <= 2 &&
            Math.Abs(primary.Bounds.Left - verify.Bounds.Right - 8) <= 1,
            "Both buttons are 48 DIP high with a one-to-two split and 8 DIP gap");
    }
    Require(!verify.IsVisible, "Mock keeps hardware verification hidden");
    Require(primary.Focus(), "Primary action is keyboard focusable");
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

    var verification = vm.Live.VerificationStatus;
    Require(picker.IsSwipeEnabled, "Carousel enables swipe input");
    var swipeStart = picker.TranslatePoint(new Point(245, 65), window)!.Value;
    window.MouseDown(swipeStart, MouseButton.Left, RawInputModifiers.None);
    for (int x = 20; x <= 240; x += 20)
    {
        window.MouseMove(swipeStart - new Vector(x, 0), RawInputModifiers.LeftMouseButton);
        await Task.Delay(12);
    }
    window.MouseUp(swipeStart - new Vector(240, 0), MouseButton.Left, RawInputModifiers.None);
    await WaitFor(() => vm.ViewedIndex == 1 && picker.SelectedIndex == 1);
    Require(vm.Selected?.Address == TestDevices.AirPods && vm.Live.VerificationStatus == verification &&
        vm.Live.HasMatchedReadings, "Mouse swipe preserves selected address, verification and matched readings");
    Require(primary.Content?.ToString() == "Use this device", "Unselected page offers explicit selection");
    await CaptureBothThemes("no-readings");
    var dots = window.FindControl<Control>("PageDots")!;
    var leadingDot = dots.TranslatePoint(new Point(dots.Bounds.Width * 0.25, dots.Bounds.Height / 2), window)!.Value;
    window.MouseDown(leadingDot, MouseButton.Left, RawInputModifiers.None);
    window.MouseUp(leadingDot, MouseButton.Left, RawInputModifiers.None);
    await WaitFor(() => vm.ViewedIndex == 0 && picker.SelectedIndex == 0);
    Require(vm.Selected?.Address == TestDevices.AirPods, "Tapping page dots browses without selecting");
    await Press(picker, PhysicalKey.ArrowRight);
    await Press(primary, PhysicalKey.Space);
    await WaitFor(() => vm.Selected?.Address == TestDevices.Other && vm.CanConnect);
    await Press(picker, PhysicalKey.ArrowLeft);
    Require(vm.ViewedIndex == 0 && vm.Selected?.Address == TestDevices.Other, "Arrow keys browse without selecting");
    await Press(primary, PhysicalKey.Space);
    await WaitFor(() => vm.Selected?.Address == TestDevices.AirPods && vm.CanConnect);

    service.FailNext = true;
    await Press(primary, PhysicalKey.Space);
    await WaitFor(() => vm.CanConnect && vm.Feedback.Contains("out of range"));
    Require(!vm.IsPlaybackActive, "Failure does not falsely mark playback active");
    await CaptureBothThemes("error");

    // Refresh with a long name and then no devices; check wrapping and hidden telemetry.
    service.Devices = [new(TestDevices.AirPods, "Abdullah 's AirPods Pro 3 — Personal Wireless Headphones"), new(TestDevices.Other, "Studio Headphones")];
    await vm.RefreshAsync();
    await WaitFor(() => vm.CanConnect);
    Require(vm.Selected?.DisplayName.StartsWith("Abdullah's AirPods") == true, "Possessive apostrophe spacing fixed");
    await CaptureBothThemes("long-name");

    service.Devices = [new(TestDevices.AirPods, "AirPods Pro 3"), new(TestDevices.Other, "Studio Headphones"),
        .. Enumerable.Range(1, 8).Select(n => new BluetoothDevice((ulong)n, $"Paired device {n}"))];
    await vm.RefreshAsync();
    await WaitFor(() => vm.CanConnect);
    Require(picker.ItemCount == 10 && picker.Bounds.Height == 300, "Large paired carousel stays in fixed viewport");
    await Capture("overflow");

    service.Devices = [new(TestDevices.AirPods, "AirPods Pro 3")];
    await vm.RefreshAsync();
    Require(!vm.HasNeighbors && picker.ViewportFraction == 1, "One device uses the full viewport");
    await CaptureBothThemes("one-device");

    service.Devices = [];
    await vm.RefreshAsync();
    await WaitFor(() => vm.Selected is null && !vm.Live.HasMatchedReadings);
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
    Console.WriteLine("PASS: switch, release, Bluetooth-only, mouse and keyboard browsing, explicit selection, failure, hide/reopen.");

    async Task CaptureBothThemes(string name)
    {
        window.RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Light;
        await Capture(name + "-light-100");
        await Scale(1.5);
        await Capture(name + "-light-150");
        window.RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Dark;
        await Capture(name + "-dark-150");
        await Scale(1);
        await Capture(name + "-dark-100");
        window.RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Light;
    }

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
    public BluetoothDevice[] Devices { get; set; } =
        [new(AirPods, "AirPods Pro 3"), new(Other, "Studio Headphones"), new(0x001122334477, "Travel Speaker")];
    public Task<BluetoothDevice[]> GetDevicesAsync() => Task.FromResult(Devices);
    public Task<bool> GetPlaybackStateAsync(ulong address) => Task.FromResult(state[address].PlaybackActive);
    public Task<AirPodsConnectionState> GetConnectionStateAsync(ulong address) => Task.FromResult(state[address]);
    public void SetBluetoothOnly(ulong address) => state[address] = new(false, true);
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

using System.Runtime.InteropServices;
using Avalonia;
using Avalonia.Animation;
using Avalonia.Animation.Easings;
using Avalonia.Input;
using Avalonia.Input.GestureRecognizers;
using Avalonia.Styling;
using LiquidGlassAvaloniaUI;
using Microsoft.Win32;
using System.Reflection;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;

namespace AirPods.Desktop;

public sealed partial class MainWindow : Window
{
    public static Avalonia.Data.Converters.IMultiValueConverter IsSelectedDevice { get; } =
        new Avalonia.Data.Converters.FuncMultiValueConverter<AirPods.Interop.BluetoothDevice, bool>(
            devices => devices.FirstOrDefault() is { } device && device == devices.LastOrDefault());

    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromSeconds(2) };
    private AirPodsViewModel ViewModel => (AirPodsViewModel)DataContext!;
    private Task poll = Task.CompletedTask;
    private Task action = Task.CompletedTask;
    private bool started;
    private bool quitting;
    private bool? animationEffects;
    private double swipeDistance;
    private readonly SwipeGestureRecognizer instantSwipe = new()
    {
        CanHorizontallySwipe = true,
        IsMouseEnabled = true
    };
    private CancellationTokenSource? entrance;
    private readonly PageSlide slide = new(TimeSpan.FromMilliseconds(220), PageSlide.SlideAxis.Horizontal)
    {
        SlideInEasing = new QuadraticEaseOut(),
        SlideOutEasing = new QuadraticEaseOut()
    };

    [DllImport("user32.dll", EntryPoint = "SystemParametersInfoW")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool GetSystemParameter(uint action, uint parameter, out int enabled, uint flags);

    public MainWindow()
    {
        InitializeComponent();
        DeviceCarousel.GestureRecognizers.Add(instantSwipe);
        DeviceCarousel.AddHandler(SwipeGestureEvent, (_, args) =>
        {
            if (args.Source == DeviceCarousel) swipeDistance += args.Delta.X;
        });
        DeviceCarousel.AddHandler(SwipeGestureEndedEvent, (_, args) =>
        {
            if (args.Source != DeviceCarousel) return;
            if (Math.Abs(swipeDistance) >= DeviceCarousel.Bounds.Width / 4 && swipeDistance != 0)
                BrowseBy(Math.Sign(swipeDistance));
            swipeDistance = 0;
        });
        VerifyButton.PropertyChanged += (_, args) =>
        {
            if (args.Property == IsVisibleProperty) UpdateButtonColumns();
        };
        UpdateButtonColumns();
        UpdateEffects();
        // Avalonia 12.2.1 enables touch and pen in Carousel but leaves mouse swipes off.
        DeviceCarousel.LayoutUpdated += (_, _) =>
        {
            if (DeviceCarousel.ItemsPanelRoot is VirtualizingCarouselPanel panel)
            {
                foreach (var recognizer in panel.GestureRecognizers.OfType<SwipeGestureRecognizer>())
                {
                    recognizer.IsMouseEnabled = true;
                    recognizer.IsEnabled = animationEffects == true;
                }
            }
        };
        AddHandler(KeyDownEvent, BrowseWithArrow, RoutingStrategies.Tunnel);
        PropertyChanged += (_, args) =>
        {
            if (args.Property != IsVisibleProperty) return;
            entrance?.Cancel();
            if (IsVisible) PlayEntrance();
        };
        var version = typeof(MainWindow).Assembly
            .GetCustomAttribute<AssemblyInformationalVersionAttribute>()?.InformationalVersion;
        if (!string.IsNullOrEmpty(version))
            Title = $"AirPods Switcher {version.Split('+')[0]}";
        timer.Tick += (_, _) =>
        {
            if (IsVisible) UpdateEffects();
            if (poll.IsCompleted && !quitting)
                poll = Task.WhenAll(ViewModel.Live.UpdateAsync(), ViewModel.CheckPlaybackAsync());
        };
        Opened += (_, _) =>
        {
            if (started || quitting) return;
            started = true;
            action = ViewModel.RefreshAsync();
            timer.Start();
        };
        Closing += (_, args) =>
        {
            if (args.CloseReason != WindowCloseReason.WindowClosing) return;
            args.Cancel = true;
            Hide();
        };
    }

    private bool UpdateEffects()
    {
        const uint getClientAreaAnimation = 0x1042;
        bool animate = OperatingSystem.IsWindows() &&
            GetSystemParameter(getClientAreaAnimation, 0, out int enabled, 0) && enabled != 0;
        if (animationEffects != animate)
        {
            animationEffects = animate;
            DeviceCarousel.PageTransition = animate ? slide : null;
            // Keep pointer navigation available when Windows turns animations off.
            instantSwipe.IsEnabled = !animate;
            swipeDistance = 0;
            DeviceCarousel.InvalidateArrange();
        }
        if (!animate) entrance?.Cancel();

        bool transparent = OperatingSystem.IsWindows() &&
            Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize",
                "EnableTransparency", 1) is not 0;
        WindowContent.SetValue(GlassTheme.SurfaceStyleProperty, transparent ? GlassSurfaceStyle.Glass : GlassSurfaceStyle.Solid);
        ControlGlass.IsVisible = transparent;
        SolidControls.IsVisible = !transparent;
        return animate;
    }

    private async void PlayEntrance()
    {
        if (!UpdateEffects()) return;
        using var cancellation = new CancellationTokenSource();
        entrance = cancellation;
        var animation = new Animation
        {
            Duration = TimeSpan.FromMilliseconds(180),
            Easing = new CubicEaseOut(),
            Children =
            {
                new KeyFrame
                {
                    Cue = new Cue(0),
                    Setters =
                    {
                        new Setter(OpacityProperty, 0d),
                        new Setter(Avalonia.Media.TranslateTransform.YProperty, 8d)
                    }
                },
                new KeyFrame
                {
                    Cue = new Cue(1),
                    Setters =
                    {
                        new Setter(OpacityProperty, 1d),
                        new Setter(Avalonia.Media.TranslateTransform.YProperty, 0d)
                    }
                }
            }
        };
        try
        {
            await animation.RunAsync(WindowContent, cancellation.Token);
        }
        catch (OperationCanceledException) when (cancellation.IsCancellationRequested) { }
        finally
        {
            if (entrance == cancellation) entrance = null;
        }
    }

    private void BrowseWithArrow(object? sender, KeyEventArgs args)
    {
        if (!ViewModel.HasNeighbors || args.KeyModifiers != KeyModifiers.None) return;
        int offset = args.Key switch { Key.Left => -1, Key.Right => 1, _ => 0 };
        if (offset == 0) return;
        BrowseBy(offset);
        args.Handled = true;
    }

    private void BrowseBy(int offset)
    {
        if (ViewModel.HasNeighbors)
            ViewModel.ViewedIndex = Math.Clamp(ViewModel.ViewedIndex + offset, 0, ViewModel.Devices.Length - 1);
    }

    private void UpdateButtonColumns()
    {
        ControlButtons.ColumnDefinitions[0].Width = VerifyButton.IsVisible
            ? new GridLength(1, GridUnitType.Star) : new GridLength(0);
        ControlButtons.ColumnDefinitions[1].Width = new GridLength(2, GridUnitType.Star);
        ControlButtons.ColumnSpacing = VerifyButton.IsVisible ? 8 : 0;
    }

    public async Task PrepareToQuitAsync()
    {
        quitting = true;
        timer.Stop();
        entrance?.Cancel();
        IsEnabled = false;
        try
        {
            await Task.WhenAll(action, poll);
        }
        finally
        {
            await ViewModel.Live.CloseAsync();
        }
    }

    private void Verify(object? sender, RoutedEventArgs args) => RunAction(ViewModel.VerifyAsync);
    private void Reload(object? sender, RoutedEventArgs args) => RunAction(ViewModel.RefreshAsync);
    private void Switch(object? sender, RoutedEventArgs args)
    {
        if (quitting || !action.IsCompleted || !ViewModel.CanRunPrimary) return;
        if (!ViewModel.IsViewingSelected)
        {
            ViewModel.Selected = ViewModel.ViewedDevice;
            return;
        }
        if (ViewModel.CanConnect) RunAction(() => ViewModel.SwitchAsync(true));
        else if (ViewModel.CanRelease) RunAction(() => ViewModel.SwitchAsync(false));
    }
    private void Release(object? sender, RoutedEventArgs args) => RunAction(() => ViewModel.SwitchAsync(false));

    private void RunAction(Func<Task> run)
    {
        if (!quitting && action.IsCompleted) action = run();
    }
}

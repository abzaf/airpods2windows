using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;

namespace AirPods.Desktop;

public sealed partial class MainWindow : Window
{
    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromSeconds(2) };
    private AirPodsViewModel ViewModel => (AirPodsViewModel)DataContext!;
    private bool closing;
    private bool readyToClose;

    public MainWindow()
    {
        InitializeComponent();
        timer.Tick += async (_, _) =>
        {
            ViewModel.Live.Read();
            await ViewModel.CheckPlaybackAsync();
        };
        Opened += async (_, _) =>
        {
            timer.Start();
            await ViewModel.RefreshAsync();
        };
        Closing += CloseMonitor;
    }

    private async void CloseMonitor(object? sender, WindowClosingEventArgs args)
    {
        if (readyToClose) return;
        args.Cancel = true;
        if (closing) return;
        closing = true;
        timer.Stop();
        await ViewModel.Live.CloseAsync();
        readyToClose = true;
        Dispatcher.UIThread.Post(Close);
    }

    private async void Reload(object? sender, RoutedEventArgs args) => await ViewModel.RefreshAsync();
    private async void Connect(object? sender, RoutedEventArgs args) => await ViewModel.SwitchAsync(true);
    private async void Release(object? sender, RoutedEventArgs args) => await ViewModel.SwitchAsync(false);
    private async void ToggleLive(object? sender, RoutedEventArgs args) => await ViewModel.Live.ToggleAsync();
}

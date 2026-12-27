using System.Reflection;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;

namespace AirPods.Desktop;

public sealed partial class MainWindow : Window
{
    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromSeconds(2) };
    private AirPodsViewModel ViewModel => (AirPodsViewModel)DataContext!;
    private Task poll = Task.CompletedTask;
    private Task action = Task.CompletedTask;
    private bool started;
    private bool quitting;

    public MainWindow()
    {
        InitializeComponent();
        var version = typeof(MainWindow).Assembly
            .GetCustomAttribute<AssemblyInformationalVersionAttribute>()?.InformationalVersion;
        if (!string.IsNullOrEmpty(version))
            Title = $"AirPods Switcher {version.Split('+')[0]}";
        timer.Tick += (_, _) =>
        {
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

    public async Task PrepareToQuitAsync()
    {
        quitting = true;
        timer.Stop();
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

    private void Verify(object? sender, RoutedEventArgs args) => RunAction(ViewModel.Live.VerifyAsync);
    private void Reload(object? sender, RoutedEventArgs args) => RunAction(ViewModel.RefreshAsync);
    private void Switch(object? sender, RoutedEventArgs args)
    {
        if (ViewModel.CanConnect) RunAction(() => ViewModel.SwitchAsync(true));
        else if (ViewModel.CanRelease) RunAction(() => ViewModel.SwitchAsync(false));
    }
    private void Release(object? sender, RoutedEventArgs args) => RunAction(() => ViewModel.SwitchAsync(false));

    private void RunAction(Func<Task> run)
    {
        if (!quitting && action.IsCompleted) action = run();
    }
}

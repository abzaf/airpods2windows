using System.Diagnostics;
using Velopack;
using Velopack.Locators;
using Velopack.Logging;
using Velopack.Sources;

namespace AirPods.Desktop;

internal sealed class UpdateService
{
    private UpdateManager? manager;

    public async Task<VelopackAsset?> CheckAndDownloadAsync()
    {
        VelopackAsset? pending = null;
        try
        {
            manager = new UpdateManager(
                new GithubSource("https://github.com/abzaf/airpods2windows", null, prerelease: true));
            if (!manager.IsInstalled) return null;

            pending = manager.UpdatePendingRestart;
            var update = await manager.CheckForUpdatesAsync().ConfigureAwait(false);
            if (update is null)
            {
                VelopackLocator.Current.Log.Info("No newer public update found.");
                return pending;
            }

            await manager.DownloadUpdatesAsync(update).ConfigureAwait(false);
            return manager.UpdatePendingRestart;
        }
        catch (Exception error)
        {
            LogFailure("Velopack update check or download failed", error);
            return pending;
        }
    }

    public bool TryScheduleRestart(VelopackAsset update, string[]? restartArgs)
    {
        if (manager is null) return false;
        try
        {
            manager.WaitExitThenApplyUpdates(update, restartArgs: restartArgs);
            return true;
        }
        catch (Exception error)
        {
            LogFailure("Velopack could not schedule the update restart", error);
            return false;
        }
    }

    private static void LogFailure(string message, Exception error)
    {
        if (VelopackLocator.IsCurrentSet)
            VelopackLocator.Current.Log.Warn($"{message}: {error.Message}");
        else
            Trace.TraceWarning("{0}: {1}", message, error.Message);
    }
}

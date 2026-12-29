[CmdletBinding()]
param(
    [switch]$Local,
    [switch]$Mock,
    [switch]$NoLaunch,
    [switch]$CreateShortcut,
    [switch]$Tray
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
# Explicit exit-code handling also works in Windows PowerShell 5.1.
if (Test-Path Variable:PSNativeCommandUseErrorActionPreference) {
    $PSNativeCommandUseErrorActionPreference = $false
}

function Invoke-Checked {
    param([string]$Command, [string[]]$Arguments)
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Command exited with code $LASTEXITCODE."
    }
}

function Assert-AppStopped {
    if (Get-Process -Name 'AirPods.Desktop' -ErrorAction SilentlyContinue) {
        throw 'Quit AirPods Switcher from the notification-area menu, then rerun the updater. X only hides it.'
    }
}

function Install-StagedBuild {
    param([string]$Stage, [string]$Destination)
    $backup = $null
    if (Test-Path -LiteralPath $Destination) {
        $backup = "$Destination.previous-$(Get-Date -Format yyyyMMdd-HHmmss)-$([guid]::NewGuid().ToString('N').Substring(0,8))"
        Move-Item -LiteralPath $Destination -Destination $backup
    }
    try {
        Move-Item -LiteralPath $Stage -Destination $Destination
    } catch {
        if ($backup -and -not (Test-Path -LiteralPath $Destination)) {
            try {
                Move-Item -LiteralPath $backup -Destination $Destination
            } catch {
                throw "Installation failed and automatic restoration failed. Prior build is at: $backup"
            }
        }
        throw
    }
    if ($backup) { Write-Host "Previous installation retained at: $backup" }
}

function New-AppShortcut {
    param([string]$Executable, [string]$Name, [string[]]$LaunchArguments)
    $desktop = [Environment]::GetFolderPath('DesktopDirectory')
    if (-not $desktop -or -not (Test-Path -LiteralPath $desktop)) {
        throw 'Cannot locate the Windows desktop for shortcut creation.'
    }
    $path = Join-Path $desktop "$Name.lnk"
    $shell = New-Object -ComObject WScript.Shell
    $shortcut = $shell.CreateShortcut($path)
    if ((Test-Path -LiteralPath $path) -and $shortcut.TargetPath -ne $Executable) {
        throw "Existing shortcut points elsewhere: $path. Edit it manually or choose a different name."
    }
    $shortcut.TargetPath = $Executable
    $shortcut.WorkingDirectory = Split-Path -Parent $Executable
    $shortcut.Arguments = $LaunchArguments -join ' '
    $shortcut.Save()
    Write-Host "Shortcut: $path"
}

# Allow tests to load the small helpers without running an update.
if ($MyInvocation.InvocationName -eq '.') { return }

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'Run update.ps1 in native Windows PowerShell (not WSL).'
}

$root = $PSScriptRoot
$stage = $null
Push-Location -LiteralPath $root
try {
    Assert-AppStopped
    $dirty = @(Invoke-Checked 'git' @('status', '--porcelain'))
    if ($dirty.Count -ne 0) {
        throw 'The checkout has local changes. Commit, stash, or otherwise resolve them before updating.'
    }
    if (-not $Local) {
        Invoke-Checked 'git' @('fetch', 'origin', 'main')
        Invoke-Checked 'git' @('switch', 'main')
        Invoke-Checked 'git' @('merge', '--ff-only', 'origin/main')
        $remote = (Invoke-Checked 'git' @('rev-parse', 'origin/main')).Trim()
        $head = (Invoke-Checked 'git' @('rev-parse', 'HEAD')).Trim()
        if ($head -ne $remote) {
            throw 'Local main is ahead of or differs from origin/main. Resolve it before publishing.'
        }
    }
    $commit = (Invoke-Checked 'git' @('rev-parse', 'HEAD')).Trim()
    $versionProps = [xml](Get-Content -LiteralPath (Join-Path $root 'Directory.Build.props') -Raw)
    $version = $versionProps.SelectSingleNode('/Project/PropertyGroup/VersionPrefix').InnerText
    $suffixNode = $versionProps.SelectSingleNode('/Project/PropertyGroup/VersionSuffix')
    $suffix = if ($suffixNode) { $suffixNode.InnerText } else { '' }
    if ($suffix) { $version += "-$suffix" }
    Write-Host "Building $version ($commit)"

    if (-not $Mock) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (-not (Test-Path -LiteralPath $vswhere)) {
            throw 'Visual Studio Build Tools are required. See README.md.'
        }
        $instances = Invoke-Checked $vswhere @('-latest', '-products', '*',
            '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-format', 'json') |
            Out-String | ConvertFrom-Json
        $vs = @($instances) | Select-Object -First 1
        if (-not $vs) { throw 'Install Visual Studio with Desktop development with C++.' }
        $cmake = Join-Path $vs.installationPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
        $ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
        $major = ([version]$vs.installationVersion).Major
        $generator = switch ($major) {
            18 { 'Visual Studio 18 2026' }
            19 { 'Visual Studio 19 2027' }
            default { throw "Unsupported Visual Studio major version: $major. See README.md." }
        }
        $native = Join-Path $root 'build\native'
        Invoke-Checked $cmake @('-S', $root, '-B', $native, '-G', $generator, '-A', 'x64',
            "-DCMAKE_GENERATOR_INSTANCE=$($vs.installationPath)", '-DBUILD_TESTING=ON')
        Invoke-Checked $cmake @('--build', $native, '--config', 'Release')
        Invoke-Checked $ctest @('--test-dir', $native, '-C', 'Release', '--output-on-failure')
        if (-not (Test-Path -LiteralPath (Join-Path $native 'Release\AirPodsNative.dll'))) {
            throw 'Native Release DLL was not produced.'
        }
    }

    Invoke-Checked 'dotnet' @('run', '--project', 'tests/desktop-smoke', '-c', 'Release',
        "-p:SourceRevisionId=$commit", '--', 'build/desktop-smoke')

    $publishRoot = Join-Path $root 'build\publish'
    $folder = if ($Mock) { 'mock-win-x64' } else { 'win-x64' }
    $destination = Join-Path $publishRoot $folder
    New-Item -ItemType Directory -Path $publishRoot -Force | Out-Null
    $stage = Join-Path $publishRoot "$folder.staging-$([guid]::NewGuid().ToString('N'))"
    $publishArgs = @('publish', 'src/AirPods.Desktop/AirPods.Desktop.csproj', '-c', 'Release',
        '-r', 'win-x64', '--self-contained', 'false', '-o', $stage, "-p:SourceRevisionId=$commit")
    if ($Mock) {
        # Do not accidentally package a stale native DLL with a mock build.
        $publishArgs += "-p:NativeBuildDirectory=$stage/no-native"
    }
    Invoke-Checked 'dotnet' $publishArgs
    $required = @('AirPods.Desktop.exe', 'AirPods.Desktop.dll', 'AirPods.Interop.dll',
        'AirPods.Desktop.deps.json', 'AirPods.Desktop.runtimeconfig.json')
    if (-not $Mock) { $required += 'AirPodsNative.dll' }
    foreach ($file in $required) {
        if (-not (Test-Path -LiteralPath (Join-Path $stage $file) -PathType Leaf)) {
            throw "Publish is missing: $file"
        }
    }
    if ($Mock -and (Test-Path -LiteralPath (Join-Path $stage 'AirPodsNative.dll'))) {
        throw 'The mock package unexpectedly contains a native DLL.'
    }
    $productVersion = [Diagnostics.FileVersionInfo]::GetVersionInfo((Join-Path $stage 'AirPods.Desktop.dll')).ProductVersion
    if ($productVersion -ne "$version+$commit") {
        throw "Unexpected published version: $productVersion (expected $version+$commit)."
    }
    [ordered]@{
        version = $version
        commit = $commit
        productVersion = $productVersion
        builtUtc = [DateTime]::UtcNow.ToString('o')
        target = 'win-x64'
        mock = [bool]$Mock
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'build-info.json') -Encoding UTF8

    # A user may have reopened the old process while building. Never kill it.
    Assert-AppStopped
    Install-StagedBuild -Stage $stage -Destination $destination
    $stage = $null
    $exe = Join-Path $destination 'AirPods.Desktop.exe'
    $launchArgs = @()
    if ($Mock) { $launchArgs += '--mock' }
    if ($Tray) { $launchArgs += '--tray' }
    if ($CreateShortcut) {
        $name = if ($Mock) { 'AirPods Switcher (Mock)' } else { 'AirPods Switcher' }
        New-AppShortcut -Executable $exe -Name $name -LaunchArguments $launchArgs
    }
    Write-Host "Installed $version ($commit) at $destination"
    if (-not $NoLaunch) {
        if ($launchArgs.Count -gt 0) {
            Start-Process -FilePath $exe -WorkingDirectory $destination -ArgumentList $launchArgs
        } else {
            Start-Process -FilePath $exe -WorkingDirectory $destination
        }
    }
} finally {
    if ($stage -and (Test-Path -LiteralPath $stage)) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
    Pop-Location
}

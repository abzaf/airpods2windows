$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '../../update.ps1')

function Assert-That {
    param([bool]$Condition, [string]$Message)
    if (-not $Condition) { throw $Message }
    Write-Host "PASS: $Message"
}

$root = Join-Path ([IO.Path]::GetTempPath()) "airpods-updater-test-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $dest = Join-Path $root 'win-x64'
    $stage = Join-Path $root 'stage'
    New-Item -ItemType Directory -Path $stage | Out-Null
    'initial' | Set-Content (Join-Path $stage 'test.txt')
    Install-StagedBuild -Stage $stage -Destination $dest
    Assert-That ((Get-Content (Join-Path $dest 'test.txt')) -eq 'initial') 'Initial install moves staged files'

    New-Item -ItemType Directory -Path $stage | Out-Null
    'new' | Set-Content (Join-Path $stage 'test.txt')
    Install-StagedBuild -Stage $stage -Destination $dest
    Assert-That ((Get-Content (Join-Path $dest 'test.txt')) -eq 'new') 'Successful update replaces installed files'
    $backup = @(Get-ChildItem -Path $root -Directory -Filter 'win-x64.previous-*')
    Assert-That ($backup.Count -eq 1) 'Previous installation retained'
    Assert-That ((Get-Content (Join-Path $backup[0].FullName 'test.txt')) -eq 'initial') 'Backup contains previous file'

    $failed = $false
    try { Install-StagedBuild -Stage $stage -Destination $dest } catch { $failed = $true }
    Assert-That $failed 'Missing staged build reports failure'
    Assert-That ((Get-Content (Join-Path $dest 'test.txt')) -eq 'new') 'Failed replacement restores prior installation'

    $failed = $false
    try { Invoke-Checked (Get-Process -Id $PID).Path @('-NoProfile', '-Command', 'exit 7') } catch { $failed = $true }
    Assert-That $failed 'Failed native command stops update'
} finally {
    Remove-Item -LiteralPath $root -Recurse -Force
}

# The expected native failure leaves $LASTEXITCODE set for the CI shell.
exit 0

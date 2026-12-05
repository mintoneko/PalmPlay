param(
    [Parameter(Mandatory)][string]$Zip,
    [Parameter(Mandatory)][string]$Fixture
)
$ErrorActionPreference = 'Stop'
$env:Path = "$env:SystemRoot\system32;$env:SystemRoot"
foreach ($name in @('QT_PLUGIN_PATH', 'QT_QPA_PLATFORM_PLUGIN_PATH', 'QML_IMPORT_PATH',
                    'QML2_IMPORT_PATH', 'QT_QPA_PLATFORM', 'QT_QUICK_BACKEND', 'QT_SCALE_FACTOR')) {
    Remove-Item "Env:$name" -ErrorAction SilentlyContinue
}
# The CI VM has no guaranteed GPU. Use the desktop renderer, with WARP.
$env:QSG_RHI_BACKEND = 'd3d11'
$env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
$env:QT_FFMPEG_DECODING_HW_DEVICE_TYPES = ','
$env:QT_FORCE_STDERR_LOGGING = '1'
$into = Join-Path $env:RUNNER_TEMP ('PalmPlay 免安装 ' + [Guid]::NewGuid().ToString('N'))
$log = Join-Path $into 'portable.log'
$normalMedia = (Resolve-Path -LiteralPath $Fixture).Path
$expectedTitle = [System.IO.Path]::GetFileName($normalMedia)
$p = $null
try {
    Expand-Archive -LiteralPath (Resolve-Path -LiteralPath $Zip).Path -DestinationPath $into
    $exe = Join-Path $into 'PalmPlay\PalmPlay.exe'
    # Use the public entry point, with an unrelated working directory and no smoke flags.
    $p = Start-Process -FilePath $exe -WorkingDirectory $env:SystemRoot -ArgumentList ('"' + $normalMedia + '"') -PassThru -RedirectStandardError $log
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    while ([DateTime]::UtcNow -lt $deadline) {
        $p.Refresh()
        if ($p.HasExited) { throw "Packaged application exited early ($($p.ExitCode))" }
        if ($p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle.Contains($expectedTitle)) { break }
        Start-Sleep -Milliseconds 150
    }
    if (-not $p.MainWindowTitle.Contains($expectedTitle)) { throw "Missing expected file title: $($p.MainWindowTitle)" }
    Write-Host "Normal executable from unpacked ZIP opened the media window."
    if (-not $p.CloseMainWindow() -or -not $p.WaitForExit(12000) -or $p.ExitCode -ne 0) {
        throw "The unpacked app did not close normally."
    }
    $demoLog = Join-Path $into 'play-sample.log'
    $p = Start-Process -FilePath $exe -WorkingDirectory $env:SystemRoot -ArgumentList '--demo-smoke' -PassThru -RedirectStandardError $demoLog
    if (-not $p.WaitForExit(30000) -or $p.ExitCode -ne 0) {
        if (Test-Path -LiteralPath $demoLog) { Get-Content -LiteralPath $demoLog }
        throw "The unpacked app could not play its sample ($($p.ExitCode))."
    }
    Get-Content -LiteralPath $demoLog
} finally {
    if ($p -and -not $p.HasExited) { $p.Kill(); $p.WaitForExit() }
    if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 12 }
    if (Test-Path -LiteralPath $into) { Remove-Item -LiteralPath $into -Recurse -Force }
}

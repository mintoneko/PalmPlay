param(
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$First,
    [Parameter(Mandatory)][string]$Second
)
$ErrorActionPreference = 'Stop'
$env:Path = "$env:SystemRoot\system32;$env:SystemRoot"
$env:QT_QPA_PLATFORM = 'offscreen'
$env:QT_QUICK_BACKEND = 'software'
$env:QT_MEDIA_BACKEND = 'ffmpeg'
$env:QT_FORCE_STDERR_LOGGING = '1'
foreach ($name in @('QT_PLUGIN_PATH', 'QT_QPA_PLATFORM_PLUGIN_PATH', 'QML_IMPORT_PATH', 'QML2_IMPORT_PATH')) {
    Remove-Item "Env:$name" -ErrorAction SilentlyContinue
}
$env:QT_FFMPEG_DECODING_HW_DEVICE_TYPES = ','
$firstPath = (Resolve-Path -LiteralPath $First).Path
$secondPath = (Resolve-Path -LiteralPath $Second).Path
$exe = (Resolve-Path -LiteralPath $Executable).Path
$log = Join-Path $env:RUNNER_TEMP 'palmplay-endurance.log'
$argv = @('--endurance-smoke', ('"' + $firstPath + '"'), ('"' + $secondPath + '"'))
$p = Start-Process -FilePath $exe -ArgumentList $argv -PassThru -RedirectStandardError $log
$clock = [System.Diagnostics.Stopwatch]::StartNew()
$samples = [System.Collections.Generic.List[long]]::new()
try {
    while (-not $p.HasExited -and $clock.Elapsed.TotalSeconds -lt 555) {
        $p.Refresh()
        if ($p.HasExited) { break }
        try {
            $bytes = $p.PrivateMemorySize64
            if ($bytes -gt 0) { $samples.Add($bytes) }
        } catch {
            if (-not $p.HasExited) { throw }
        }
        Start-Sleep -Seconds 1
    }
    if (-not $p.HasExited) { throw 'Playback endurance run timed out' }
    if ($p.ExitCode -ne 0) { throw "Playback endurance run failed ($($p.ExitCode))" }
    if ($samples.Count -lt 180) { throw "Too few endurance samples: $($samples.Count)" }
    # Compare medians after warm-up and near the end to avoid a single decoder
    # allocation or paging event dominating the result.
    function Get-Median([long[]]$values) {
        $sorted = @($values | Sort-Object)
        return $sorted[[int][Math]::Floor($sorted.Count / 2)]
    }
    $window = [int][Math]::Floor($samples.Count * 0.2)
    $warm = Get-Median @($samples.GetRange($window, $window))
    $late = Get-Median @($samples.GetRange($samples.Count - $window, $window))
    $drift = $late - $warm
    $peak = ($samples | Measure-Object -Maximum).Maximum
    $result = '600 cuts; {0:N0}s; {1} samples; private MiB: warm {2:N1}, late {3:N1}, drift {4:N1}, peak {5:N1}' -f
        $clock.Elapsed.TotalSeconds, $samples.Count, ($warm / 1MB), ($late / 1MB), ($drift / 1MB), ($peak / 1MB)
    Write-Host $result
    if ($env:GITHUB_STEP_SUMMARY) { Add-Content $env:GITHUB_STEP_SUMMARY $result }
    if ($drift -gt 48MB) { throw 'Camera-off private memory increased more than 48 MiB after warm-up' }
} finally {
    if (-not $p.HasExited) { $p.Kill(); $p.WaitForExit() }
    if (Test-Path -LiteralPath $log) { Get-Content $log -Tail 12 }
}

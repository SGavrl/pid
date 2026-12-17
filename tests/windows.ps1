# Run in Windows CI or on a spare Windows PC, with pid closed and no USB boards.
param([string]$Exe = ".\companion\target\release\pid.exe")
$ErrorActionPreference = "Stop"
$old = $env:PID_HOME
$env:PID_HOME = Join-Path $env:TEMP ("pid-test-" + [guid]::NewGuid())
$path = Join-Path $env:PID_HOME "office & test"
New-Item -ItemType Directory -Path $path | Out-Null
Copy-Item -LiteralPath $Exe -Destination $path
$app = Join-Path $path "pid.exe"
Set-Content -LiteralPath (Join-Path $env:PID_HOME "settings.json") -Encoding ascii -Value '{}'
try {
    $worker = Start-Process -FilePath $app -PassThru
    Start-Sleep -Seconds 4
    $worker.Refresh()
    if ($worker.HasExited) { throw "pid exited during startup" }
    $dup = Start-Process -FilePath $app -PassThru
    if (!$dup.WaitForExit(3000)) { throw "Second instance did not quit" }
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $baseline = $worker.TotalProcessorTime.TotalSeconds
    $samples = foreach ($i in 1..30) {
        Start-Sleep -Seconds 1
        $worker.Refresh()
        if ($worker.HasExited) { throw "pid exited" }
        $worker.WorkingSet64
    }
    $cpu = 100 * ($worker.TotalProcessorTime.TotalSeconds - $baseline) / $watch.Elapsed.TotalSeconds
    $memory = ($samples | Measure-Object -Average).Average / 1MB
    "Mean working set {0:N2} MiB, CPU {1:N3}% of one logical core" -f $memory,$cpu
    if ($memory -ge 30 -or $cpu -ge 1) { Write-Warning "Above idle target on this runner" }
    Get-Content -LiteralPath (Join-Path $env:PID_HOME "diagnostics.txt")
} finally {
    if ($worker -and !$worker.HasExited) { Stop-Process -Id $worker.Id; $worker.WaitForExit() }
    Remove-Item -LiteralPath $env:PID_HOME -Recurse -Force
    $env:PID_HOME = $old
}

# Smoke-test the exact files shipped in a clone. Keep the test under TEMP.
$ErrorActionPreference = 'Stop'
$root = Join-Path $env:TEMP ("pid checkout " + [guid]::NewGuid())
$clone = Join-Path $root "office & test"
$previous = @($env:LOCALAPPDATA, $env:APPDATA, $env:PID_HOME)
$app = Join-Path $root 'Local\pid\bin\pid.exe'
$launcher = $null
try {
    $env:LOCALAPPDATA = Join-Path $root 'Local'
    $env:APPDATA = Join-Path $root 'Roaming'
    $env:PID_HOME = Join-Path $env:LOCALAPPDATA 'pid'
    New-Item -ItemType Directory -Path $clone, $env:PID_HOME | Out-Null
    Copy-Item -LiteralPath '.\Install.cmd' -Destination $clone
    Copy-Item -LiteralPath '.\windows' -Destination $clone -Recurse
    # Suppress the first-run message on the non-interactive runner.
    Set-Content -LiteralPath (Join-Path $env:PID_HOME 'settings.json') -Encoding ascii -Value '{}'
    $launcher = Start-Process -FilePath $env:ComSpec -ArgumentList '/D /C Install.cmd' -WorkingDirectory $clone -PassThru
    if (!$launcher.WaitForExit(12000)) { throw 'Installer did not return' }
    if ($launcher.ExitCode -ne 0) { throw 'Installer failed' }
    foreach ($name in 'pid.exe','Notices.txt','Uninstall.cmd') {
        $expected = (Get-FileHash -LiteralPath (Join-Path $clone "windows\$name")).Hash
        $actual = (Get-FileHash -LiteralPath (Join-Path $env:PID_HOME "bin\$name")).Hash
        if ($actual -ne $expected) { throw "Installed file differs from checkout: $name" }
    }
    $menu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\pid - Night Shift.cmd'
    if (!(Test-Path -LiteralPath $menu)) { throw 'Missing Start menu entry' }
    $report = Join-Path $env:PID_HOME 'diagnostics.txt'
    for ($i = 0; $i -lt 40 -and !(Test-Path -LiteralPath $report); $i++) { Start-Sleep -Milliseconds 250 }
    if (!(Test-Path -LiteralPath $report)) { throw 'Installed companion did not start' }
    Get-Content -LiteralPath $report
} finally {
    if ($launcher -and !$launcher.HasExited) { $launcher.Kill(); $launcher.WaitForExit() }
    Get-Process -Name pid -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $app } | ForEach-Object {
        Stop-Process -Id $_.Id
        $_.WaitForExit()
    }
    $env:LOCALAPPDATA, $env:APPDATA, $env:PID_HOME = $previous
    if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
}

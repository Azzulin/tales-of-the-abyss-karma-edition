# Builds toa and toa_launcher below normal priority (docs/fork/STATUS.md); the output goes to build\last_build.log.
param([int]$Jobs = 8)
$root = Split-Path $PSScriptRoot -Parent
$env:JOBS = "$Jobs"
$p = Start-Process cmd.exe -ArgumentList '/c', 'tools\clang_build_windows.bat > build\last_build.log 2>&1' -WorkingDirectory $root -PassThru -WindowStyle Hidden
$null = $p.Handle
$p.PriorityClass = 'BelowNormal'
$p.WaitForExit()
Select-String -Path "$root\build\last_build.log" -Pattern 'error:|error :|FAILED' | Select-Object -First 20 | ForEach-Object { $_.Line }
"exit $($p.ExitCode)"

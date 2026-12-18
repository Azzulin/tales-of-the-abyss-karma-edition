# Saves a PNG of the game window (test runs: docs/fork/STATUS.md). usage: powershell -File tools/grab_window.ps1 -Out shot.png [-ProcessId N]
# The window paints itself into the picture (PrintWindow): nothing else on the screen is ever read, it may be covered, and it does
# not come to the front.
param([string]$Out, [string]$Name = 'toa', [int]$ProcessId = 0)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class W {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  public struct RECT { public int L, T, R, B; }
}
"@
$p = if ($ProcessId) { Get-Process -Id $ProcessId -ErrorAction Stop } else { Get-Process $Name -ErrorAction Stop | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1 }
$h = $p.MainWindowHandle
if ([W]::IsIconic($h)) { Write-Error 'the window is minimized'; exit 1 }
$r = New-Object W+RECT; [W]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $hh = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap $w, $hh
$g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
$ok = [W]::PrintWindow($h, $dc, 2) # 2: PW_RENDERFULLCONTENT, what the GPU presents
$g.ReleaseHdc($dc)
if (-not $ok) { Write-Error 'PrintWindow failed'; exit 1 }
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png); "$w x $hh -> $Out"

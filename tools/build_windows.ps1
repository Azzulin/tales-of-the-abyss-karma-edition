# Builds Tales of the Abyss Karma Edition for Windows from your own disc image, in one step: build_windows.bat in the repository's folder
# starts this. It installs what is missing with winget (it asks first), downloads the compiler into build\toolchain, turns the game's program
# into C++ and compiles it. Run it again after a stop or a "git pull": it goes on from where it was.
#   -Iso FILE       your disc image (USA, SLUS-21386); without it a window asks. Remembered for the next time
#   -Jobs N         files compiled at a time (default: what the memory allows, 8 at most)
#   -Yes            install what is missing without asking
#   -Package V      also make dist\TalesOfTheAbyssKarmaEdition-V-win.zip (V: a version of CHANGELOG.md)
#   -SourceUrl URL  where your source code is, for the package (GPL-3.0)
param(
    [Parameter(Position = 0)] [string]$Iso,
    [int]$Jobs = 0,
    [switch]$Yes,
    [string]$Package,
    [string]$SourceUrl = "https://github.com/Azzulin/tales-of-the-abyss-karma-edition"
)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$root = Split-Path $PSScriptRoot
Set-Location $root
[Environment]::CurrentDirectory = $root # for the .NET calls here and in package_release.ps1
function Step([string]$text) { Write-Host "`n== $text" -ForegroundColor Cyan }
function Stop-Build([string]$text) { Write-Host "`nerror: $text" -ForegroundColor Red; exit 1 }
function Update-Path { # what an installer has just added
    $env:PATH = (@($env:PATH) + [Environment]::GetEnvironmentVariable("PATH", "Machine") + [Environment]::GetEnvironmentVariable("PATH", "User")) -join ";"
}
function Get-ToolVersion([string]$name) { # 0.0 when it is missing, or is the Microsoft Store's stand-in
    foreach ($c in @(Get-Command $name -CommandType Application -All -ErrorAction SilentlyContinue)) {
        if ($c.Source -like "*\WindowsApps\*" -and (Get-Item $c.Source).Length -eq 0) { continue }
        $old = $ErrorActionPreference; $ErrorActionPreference = "Continue"
        $text = & $c.Source --version 2>$null | Out-String
        $ErrorActionPreference = $old
        if ($text -match '(\d+)\.(\d+)') { return [version]"$($Matches[1]).$($Matches[2])" }
    }
    return [version]"0.0"
}
function Get-VisualStudio {
    $where = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $where)) { return $null }
    & $where -products * -version "[17.0,18.0)" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}

if (-not [Environment]::Is64BitOperatingSystem) { Stop-Build "64-bit Windows is needed" }
if ($root.Length -gt 90) { Stop-Build "the folder's path is too long for the compiler ($($root.Length) letters). Move the repository to a short one, such as C:\karma" }
$free = [math]::Floor((Get-PSDrive (Split-Path $root -Qualifier).TrimEnd(":")).Free / 1GB)
if (-not (Test-Path "build\clang\build.ninja") -and $free -lt 12) { Stop-Build "about 12 GB of free disk space are needed, $free GB are free here" }
New-Item -ItemType Directory -Force "build\toolchain" | Out-Null

# ---- The disc image: needed the first time, and remembered.
$remembered = "build\disc-image.txt"
if (-not $Iso -and (Test-Path $remembered)) { $Iso = (Get-Content $remembered -Raw -Encoding UTF8).Trim(); if (-not (Test-Path -LiteralPath $Iso)) { $Iso = "" } }
if (-not $Iso) {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Title = "Choose your Tales of the Abyss disc image (USA, SLUS-21386)"
    $dialog.Filter = "Disc image (*.iso)|*.iso"
    if ($dialog.ShowDialog() -ne "OK") { Stop-Build 'no disc image was chosen: build_windows.bat "D:\path\to\Tales of the Abyss (USA).iso"' }
    $Iso = $dialog.FileName
}
if (-not (Test-Path -LiteralPath $Iso -PathType Leaf)) { Stop-Build "there is no file $Iso" }
$Iso = (Resolve-Path -LiteralPath $Iso).ProviderPath
[IO.File]::WriteAllText((Join-Path $root $remembered), $Iso, (New-Object Text.UTF8Encoding $false))

# ---- The tools.
$missing = @()
if ((Get-ToolVersion "python") -lt [version]"3.10") { $missing += , @("Python 3.12", "Python.Python.3.12", $null) }
if ((Get-ToolVersion "cmake") -lt [version]"3.28") {
    if (Test-Path "$env:ProgramFiles\CMake\bin\cmake.exe") { $env:PATH = "$env:ProgramFiles\CMake\bin;$env:PATH" }
    if ((Get-ToolVersion "cmake") -lt [version]"3.28") { $missing += , @("CMake", "Kitware.CMake", $null) }
}
if (-not (Get-VisualStudio)) {
    $missing += , @("Visual Studio 2022 Build Tools with C++ (several GB)", "Microsoft.VisualStudio.2022.BuildTools",
        "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended")
}
if ($missing.Count) {
    Step "Missing: $(($missing | ForEach-Object { $_[0] }) -join ', ')"
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Stop-Build "winget is not there to install them (Microsoft Store: App Installer). docs\BUILDING.md has the list" }
    if (-not $Yes -and (Read-Host "Install them now with winget? Windows may ask for permission [Y/n]") -match '^\s*n') { Stop-Build "install them, then start this again" }
    foreach ($m in $missing) {
        $arguments = @("install", "-e", "--id", $m[1], "--accept-package-agreements", "--accept-source-agreements")
        if ($m[2]) { $arguments += "--override", $m[2] }
        & winget @arguments
    }
    Update-Path
    if ((Get-ToolVersion "cmake") -lt [version]"3.28" -and (Test-Path "$env:ProgramFiles\CMake\bin\cmake.exe")) { $env:PATH = "$env:ProgramFiles\CMake\bin;$env:PATH" }
    if ((Get-ToolVersion "python") -lt [version]"3.10") { Stop-Build "Python is not found yet: close this window, open a new one and start this again" }
    if ((Get-ToolVersion "cmake") -lt [version]"3.28") { Stop-Build "CMake is not found yet: close this window, open a new one and start this again" }
    if (-not (Get-VisualStudio)) { Stop-Build "Visual Studio's C++ tools are not installed yet: finish its installer, then start this again" }
}
# The Store's stand-in for python must not come first for build.bat.
foreach ($c in @(Get-Command python -CommandType Application -All)) {
    if ($c.Source -like "*\WindowsApps\*" -and (Get-Item $c.Source).Length -eq 0) { continue }
    $env:PATH = "$(Split-Path $c.Source);$env:PATH"
    break
}

# ---- Ninja and the compiler, for this folder only (checked against their published SHA-256).
function Get-Checked([string]$url, [string]$file, [string]$sha256) {
    for ($try = 1; $try -le 4; $try++) {
        if ((Test-Path $file) -and (Get-FileHash $file -Algorithm SHA256).Hash -eq $sha256) { return }
        if ($try -eq 3) { Remove-Item $file -Force -ErrorAction SilentlyContinue } # what is there is damaged
        & curl.exe -fL "-#" --retry 5 --retry-delay 3 -C - -o $file $url | Out-Host
    }
    if ((Test-Path $file) -and (Get-FileHash $file -Algorithm SHA256).Hash -eq $sha256) { return }
    Remove-Item $file -Force -ErrorAction SilentlyContinue
    Stop-Build "the download of $url failed: start this again"
}
$ninja = Join-Path $root "build\toolchain\ninja"
if (-not (Test-Path "$ninja\ninja.exe")) {
    Step "Ninja"
    Get-Checked "https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip" "build\toolchain\ninja.zip" "f550fec705b6d6ff58f2db3c374c2277a37691678d6aba463adcbb129108467a"
    Expand-Archive "build\toolchain\ninja.zip" $ninja -Force
    Remove-Item "build\toolchain\ninja.zip"
}
$env:PATH = "$ninja;$env:PATH"
$llvm = "clang+llvm-23.1.3-x86_64-pc-windows-msvc"
if (-not $env:TOA_LLVM_ROOT -and -not (Test-Path "build\toolchain\$llvm\lib\clang\23\include\immintrin.h")) {
    Step "LLVM 23.1.3 (900 MB to download, 4 GB unpacked)"
    Get-Checked "https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.3/$($llvm.Replace('+', '%2B')).tar.xz" "build\toolchain\llvm.tar.xz" "9ee6a2192fbb30c776415af529927f76ca6b5d1d55699bb1315f9878e610b5b8"
    # Python unpacks it: Windows 10's tar has no .xz. Only what the build uses.
    & python (Join-Path $PSScriptRoot "unpack_llvm.py") "build\toolchain\llvm.tar.xz" "build\toolchain"
    if ($LASTEXITCODE) { Stop-Build "the compiler could not be unpacked" }
    Remove-Item "build\toolchain\llvm.tar.xz"
}

if ($Jobs -le 0) {
    $memory = [math]::Floor((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB) # GB
    $Jobs = [math]::Max(1, [math]::Min([math]::Min(8, [Environment]::ProcessorCount), $memory + 1)) # about 1 GB each
}
$env:JOBS = "$Jobs"
[Diagnostics.Process]::GetCurrentProcess().PriorityClass = "BelowNormal" # the PC stays usable; what is started from here gets the same

# ---- The game's program, from the disc image to C++: again only when the recompiler, its settings or the image changed.
$text = "$Iso $((Get-Item -LiteralPath $Iso).Length) $((Get-Item -LiteralPath $Iso).LastWriteTimeUtc.Ticks)`n"
foreach ($f in @(Get-Item "build.bat") + @(Get-ChildItem "recomp" -File) + @(Get-ChildItem "tools\*.py") + @(Get-ChildItem "runtime\ps2xRecomp" -File -Recurse)) { $text += (Get-FileHash -LiteralPath $f.FullName).Hash }
$bytes = [Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes($text))
$stamp = [BitConverter]::ToString($bytes)
if (-not (Test-Path "generated\register_functions.cpp") -or -not (Test-Path "build\generated.stamp") -or (Get-Content "build\generated.stamp" -Raw).Trim() -ne $stamp) {
    Step "Turning the game's program into C++ (about 10 minutes)"
    $env:DISC = $Iso
    & (Join-Path $root "build.bat") generate # the whole path: the current folder may be kept out of the search
    if ($LASTEXITCODE) { Stop-Build "the game's program could not be recompiled: the lines above say why (docs\BUILDING.md, If the build fails)" }
    Set-Content "build\generated.stamp" $stamp -Encoding ascii
}

Step "Compiling with $Jobs jobs (half an hour to two hours the first time)"
& (Join-Path $PSScriptRoot "clang_build_windows.bat")
if ($LASTEXITCODE) { Stop-Build "the build stopped. Out of memory? Try -Jobs 2. Start this again: it goes on from where it was" }
$ini = Join-Path $root "build\clang\bin\toa.ini"
if (-not (Test-Path $ini)) { [IO.File]::WriteAllText($ini, "[Game]`r`nIso=$Iso`r`n", (New-Object Text.UTF8Encoding $false)) } # the launcher starts with this disc image
if ($Package) {
    Step "The package"
    & (Join-Path $PSScriptRoot "package_release.ps1") -Version $Package -Bin (Join-Path $root "build\clang\bin") -SourceUrl $SourceUrl
}
Write-Host "`nDone. Play: $root\build\clang\bin\toa_launcher.exe" -ForegroundColor Green

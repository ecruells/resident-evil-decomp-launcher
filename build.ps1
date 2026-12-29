# Builds the launcher on Windows, and with -Package its installer and portable
# archive into dist/.
#
#   powershell -ExecutionPolicy Bypass -File build.ps1 [-Package]
#
# Needs Visual Studio's C++ tools and Qt 6.5+ (MSVC 64-bit) at -QtDir or
# $env:QTDIR; -Package also Inno Setup 6 or 7 (-Iscc, or the usual places).
param(
    [string]$QtDir = $(if ($env:QT_ROOT_DIR) { $env:QT_ROOT_DIR } elseif ($env:QTDIR) { $env:QTDIR } else { "C:\Qt\6.8.3\msvc2022_64" }),
    [string]$Generator = "",
    [string]$Iscc = "",
    [switch]$Package
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"

function Invoke-Checked([string]$What, [string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$What failed ($LASTEXITCODE)" }
}

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
    $cmake = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
}
if (-not (Test-Path $cmake)) { throw "cmake was not found" }
if (-not (Test-Path (Join-Path $QtDir "lib\cmake\Qt6\Qt6Config.cmake"))) { throw "Qt 6 was not found at $QtDir (pass -QtDir)" }

$configure = @("-S", $root, "-B", $build, "-DCMAKE_PREFIX_PATH=$($QtDir -replace '\\','/')", "-DCMAKE_BUILD_TYPE=Release")
if ($Generator) { $configure += @("-G", $Generator) }
Invoke-Checked "configure" $cmake $configure
Invoke-Checked "build" $cmake @("--build", $build, "--config", "Release", "--parallel")

# Multi-config generators add a Release folder.
function Find-Built([string]$Name) {
    Get-ChildItem $build -Recurse -Filter $Name | Sort-Object LastWriteTime -Descending | Select-Object -First 1
}
$exe = Find-Built "relauncher.exe"
$cli = Find-Built "relauncher_cli.exe"
Invoke-Checked "self-test" $cli.FullName @("selftest")
Write-Host "built $($exe.FullName)"
if (-not $Package) { return }

$version = (Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern "VERSION (\d+\.\d+\.\d+) ").Matches[0].Groups[1].Value
$dist = Join-Path $root "dist"
$stage = Join-Path $build ("stage-" + [Guid]::NewGuid().ToString("N").Substring(0, 8))
New-Item -ItemType Directory -Force $dist, $stage | Out-Null
Copy-Item $exe.FullName, $cli.FullName $stage
foreach ($f in "README.md", "LICENSE", "THIRD_PARTY_NOTICES.txt") { Copy-Item (Join-Path $root $f) $stage }
Invoke-Checked "windeployqt" (Join-Path $QtDir "bin\windeployqt.exe") @(
    "--release", "--no-translations", "--no-system-d3d-compiler", "--no-opengl-sw",
    "--qmldir", (Join-Path $root "src\app\qml"), (Join-Path $stage "relauncher.exe"))
# The Visual C++ runtime beside the executable, so nothing has to be installed.
$vsRoot = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$crt = Get-ChildItem (Join-Path $vsRoot "VC\Redist\MSVC") -Directory | Where-Object { $_.Name -match '^\d' } |
    Sort-Object { [version]$_.Name } -Descending |
    ForEach-Object { Get-ChildItem (Join-Path $_.FullName "x64") -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue } |
    Select-Object -First 1
if (-not $crt) { throw "the Visual C++ runtime was not found under $vsRoot" }
Copy-Item (Join-Path $crt.FullName "*.dll") $stage
# The launcher only uses the Basic style.
foreach ($style in "Fusion", "Imagine", "Material", "Universal", "FluentWinUI3", "Windows") {
    Get-ChildItem $stage -Filter "Qt6QuickControls2$style*.dll" | Remove-Item
    $dir = Join-Path $stage "qml\QtQuick\Controls\$style"
    if (Test-Path $dir) { Remove-Item -Recurse $dir }
}

if (-not $Iscc) {
    $Iscc = @("$env:ProgramFiles\Inno Setup 7\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 7\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
              "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if ($Iscc) {
    Invoke-Checked "installer" $Iscc @("/Q", "/DAppVersion=$version", "/DStage=$stage", "/DOut=$dist",
                                       (Join-Path $root "packaging\windows\setup.iss"))
}

# The portable copy is the same files plus the marker that keeps everything local.
Set-Content (Join-Path $stage "portable.txt") "The launcher keeps its settings, ffmpeg and the game in this folder while this file is here."
$zip = Join-Path $dist "resident-evil-decomp-launcher-$version-windows-x64-portable.zip"
if (Test-Path $zip) { Remove-Item $zip }
# Not Compress-Archive: Windows PowerShell writes backslashes into the names.
Invoke-Checked "zip" "$env:SystemRoot\System32\tar.exe" (@("-a", "-c", "-f", $zip, "-C", $stage) + (Get-ChildItem $stage).Name)
Get-ChildItem $dist | Select-Object Name, Length
if (-not $Iscc) {
    # Last, where it is seen, and as a failure: half of the package is missing.
    Write-Host ""
    Write-Host "NO INSTALLER WAS BUILT, only the portable zip: Inno Setup is not installed." -ForegroundColor Red
    Write-Host "Install it and run this again:  winget install JRSoftware.InnoSetup" -ForegroundColor Red
    exit 1
}

# Build a portable Windows zip from binaries compiled on Windows.
# Requires Qt's windeployqt and CMake on the *packaging* machine only.
param(
    [string]$Gui = (Join-Path $PSScriptRoot '..\build-desktop\Release\caustic_desktop.exe'),
    [string]$Solver = (Join-Path $PSScriptRoot '..\build\Release\caustic_design.exe'),
    [string]$Output = (Join-Path $PSScriptRoot '..\dist\CausticDesktop-windows-x64'),
    [string[]]$DependencyDirs = @()
)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $Gui -PathType Leaf)) { throw "GUI executable not found: $Gui" }
if (-not (Test-Path -LiteralPath $Solver -PathType Leaf)) { throw "Solver executable not found: $Solver" }
if (-not (Get-Command windeployqt -ErrorAction SilentlyContinue)) {
    throw 'windeployqt not found; run from a Qt-enabled developer shell.'
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw 'CMake not found.' }
$Output = [IO.Path]::GetFullPath($Output)
if (Test-Path -LiteralPath $Output) { throw "Output already exists (will not overwrite): $Output" }
$archive = "$Output.zip"
if (Test-Path -LiteralPath $archive) { throw "Archive already exists (will not overwrite): $archive" }
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$bin = Join-Path $Output 'bin'
$success = $false
try {
    New-Item -ItemType Directory -Path $bin -Force | Out-Null
    Copy-Item -LiteralPath $Gui -Destination $bin
    Copy-Item -LiteralPath $Solver -Destination $bin
    New-Item -ItemType Directory -Path (Join-Path $bin 'samples') -Force | Out-Null
    foreach ($sample in @('ring.png', 'einstein.png')) {
        Copy-Item -LiteralPath (Join-Path $repo "data\$sample") -Destination (Join-Path $bin 'samples')
    }
    New-Item -ItemType Directory -Path (Join-Path $Output 'licenses') -Force | Out-Null
    foreach ($license in @('LICENSE.MPL2.md', 'LICENSE.GPL3.md')) {
        Copy-Item -LiteralPath (Join-Path $repo $license) -Destination (Join-Path $Output 'licenses')
    }
    & windeployqt --release --dir $bin (Join-Path $bin 'caustic_desktop.exe')
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed: $LASTEXITCODE" }
    $dirs = @($DependencyDirs) + @($bin) + @(Split-Path -Parent $Solver)
    # CMake locates transitive Ceres/glog/etc DLLs, then fails if any are missing.
    & cmake "-DSOLVER_EXE=$Solver" "-DSTAGE_BIN=$bin" "-DDEP_DIRS=$($dirs -join ';')" `
        -P (Join-Path $PSScriptRoot 'package_windows_deps.cmake')
    if ($LASTEXITCODE -ne 0) { throw "Solver DLL discovery failed: $LASTEXITCODE" }
    & (Join-Path $bin 'caustic_desktop.exe') --help | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Bundled GUI did not start: $LASTEXITCODE" }
    Compress-Archive -LiteralPath $Output -DestinationPath $archive
    $success = $true
    Write-Host "Windows portable bundle: $archive"
} finally {
    if (-not $success) {
        if (Test-Path -LiteralPath $Output) { Remove-Item -LiteralPath $Output -Recurse -Force }
        if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive -Force }
    }
}

<#
.SYNOPSIS
Builds the pinned TAUREON MIDI Engine revision and installs it into a private prefix.

.DESCRIPTION
Fetches exactly the revision named in cmake/engine-revision.txt, verifies it, builds
Debug and Release, optionally runs the engine's own hardware-free tests and writes the
revision stamp that cmake/D50Engine.cmake checks. Nothing outside -WorkRoot and -Prefix
is changed and no MIDI device is opened.
#>
[CmdletBinding()]
param(
    [string]$Prefix,
    [string]$WorkRoot,
    [string[]]$Configuration = @('Debug', 'Release'),
    [string]$Generator = 'Visual Studio 17 2022',
    # Adds the Windows MIDI Services transport. The pinned and hash-checked build
    # dependencies are downloaded by the engine's own script unless a root is given.
    [switch]$WithWms,
    [string]$WmsDependencyRoot,
    [switch]$RunEngineTests
)

$ErrorActionPreference = 'Stop'
$nativeRoot = Split-Path -Parent $PSScriptRoot
if ($WmsDependencyRoot) { $WithWms = $true }
$suffix = if ($WithWms) { '-wms' } else { '' }
if (-not $Prefix) { $Prefix = Join-Path $nativeRoot "build/engine$suffix" }
if (-not $WorkRoot) { $WorkRoot = Join-Path $nativeRoot "build/engine-work$suffix" }
$repository = 'https://github.com/sscheidl/TAUREON-Synth-Tool-V4.git'
$revision = (Get-Content (Join-Path $nativeRoot 'cmake/engine-revision.txt') -TotalCount 1).Trim()

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE" }
}

$source = Join-Path $WorkRoot 'source'
$build = Join-Path $WorkRoot 'build'
if (-not (Test-Path (Join-Path $source '.git'))) {
    Invoke-Checked git @('init', '--quiet', $source)
}
Invoke-Checked git @('-C', $source, 'fetch', '--quiet', '--depth', '1', $repository, $revision)
Invoke-Checked git @('-C', $source, 'checkout', '--quiet', '--force', '--detach', $revision)
$actual = (& git -C $source rev-parse HEAD).Trim()
if ($actual -ne $revision) { throw "Engine checkout is $actual, expected $revision" }

if ($WithWms -and -not $WmsDependencyRoot) {
    $WmsDependencyRoot = Join-Path $WorkRoot 'wms-dependencies'
    & (Join-Path $source 'tools/AcquireWmsDependencies.ps1') -Destination $WmsDependencyRoot
}

$configure = @(
    '-S', $source, '-B', $build, '-G', $Generator, '-A', 'x64',
    '-DTAUREON_BUILD_PRODUCT_APP=OFF',
    "-DBUILD_TESTING=$(if ($RunEngineTests) { 'ON' } else { 'OFF' })",
    "-DCMAKE_INSTALL_PREFIX=$Prefix"
)
if ($WithWms) {
    $configure += '-DTAUREON_ENABLE_WMS_TRANSPORT=ON'
    $configure += "-DTAUREON_WMS_DEPENDENCY_ROOT=$((Resolve-Path $WmsDependencyRoot).Path -replace '\\', '/')"
} else {
    $configure += '-DTAUREON_ENABLE_WMS_TRANSPORT=OFF'
}
Invoke-Checked cmake $configure
foreach ($item in $Configuration) {
    Invoke-Checked cmake @('--build', $build, '--config', $item, '--parallel')
    if ($RunEngineTests) {
        Invoke-Checked ctest @('--test-dir', $build, '-C', $item, '--output-on-failure', '--no-tests=error')
    }
    Invoke-Checked cmake @('--install', $build, '--config', $item)
}

$stamp = Join-Path $Prefix 'lib/cmake/TaureonMidiEngine/ENGINE_REVISION'
Set-Content -Path $stamp -Value $revision -Encoding ascii
Write-Host "Engine $revision installed in $Prefix"

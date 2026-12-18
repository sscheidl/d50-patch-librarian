<#
.SYNOPSIS
Assembles a portable folder from a Release build and checks that it starts.

.DESCRIPTION
Copies the application, the Qt and MSVC runtime files it needs and their licence texts,
writes a SHA-256 manifest and runs the copied application once with --smoke-test. No MIDI
port is opened or listed. Windows MIDI Services files must never be part of the folder.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    # Engine checkout made by AcquireEngine.ps1; source of the licence texts.
    [Parameter(Mandatory)][string]$EngineSource,
    [Parameter(Mandatory)][string]$Destination,
    [Parameter(Mandatory)][string]$Revision,
    [string]$QtRoot = $env:QT_ROOT_DIR
)

$ErrorActionPreference = 'Stop'
$nativeRoot = Split-Path -Parent $PSScriptRoot
if (Test-Path $Destination) { throw "$Destination already exists" }
$licenses = New-Item -ItemType Directory -Path (Join-Path $Destination 'licenses')
$Destination = (Resolve-Path $Destination).Path

$executable = Join-Path $Destination 'D50PatchLibrarian.exe'
Copy-Item (Join-Path $BuildDirectory 'bin/Release/D50PatchLibrarian.exe') $executable
& (Join-Path $QtRoot 'bin/windeployqt.exe') --release --no-translations --no-opengl-sw `
    --no-system-d3d-compiler --no-system-dxc-compiler --no-compiler-runtime --no-network --no-svg `
    --skip-plugin-types generic,iconengines,imageformats,networkinformation,tls --dir $Destination $executable
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit code $LASTEXITCODE" }
# windeployqt copies this one from System32. It belongs to Windows 10 and later.
Remove-Item (Join-Path $Destination 'icuuc.dll') -ErrorAction Ignore

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$visualStudio = & $vswhere -latest -products * -version '[17.0,18.0)' -property installationPath `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64
$runtime = Get-ChildItem (Join-Path $visualStudio 'VC/Redist/MSVC') -Directory |
    Where-Object Name -Match '^\d+(\.\d+)+$' |
    Sort-Object { [version]$_.Name } -Descending |
    ForEach-Object { Join-Path $_.FullName 'x64/Microsoft.VC143.CRT' } |
    Where-Object { Test-Path $_ } |
    Select-Object -First 1
if (-not $runtime) { throw 'The redistributable MSVC v143 runtime was not found' }
Copy-Item (Join-Path $runtime '*.dll') $Destination

Copy-Item (Join-Path $nativeRoot 'packaging/THIRD-PARTY-NOTICES.txt') $Destination
Copy-Item (Join-Path $EngineSource 'LICENSE') (Join-Path $licenses 'TAUREON-MIDI-Engine-MIT.txt')
foreach ($name in 'Qt-LGPL-3.0-only.txt', 'Qt-GPL-3.0-only.txt') {
    Copy-Item (Join-Path $EngineSource "docs/licenses/$name") $licenses
}
(Get-Content (Join-Path $nativeRoot 'packaging/PREVIEW-README.txt.in') -Raw).Replace('@REVISION@', $Revision) |
    Set-Content (Join-Path $Destination 'README.txt') -Encoding utf8 -NoNewline

$forbidden = Get-ChildItem $Destination -Recurse -File |
    Where-Object { $_.Name -like 'Windows.Devices.Midi2*' -or $_.Extension -in '.pdb', '.syx', '.d50proj' }
if ($forbidden) { throw "Files that must not be distributed: $($forbidden.Name -join ', ')" }

# The smoke test must not find Qt or the compiler runtime anywhere else.
$path = $env:PATH
try {
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $process = Start-Process $executable '--smoke-test' -PassThru -WorkingDirectory $Destination
    $null = $process.Handle  # keeps ExitCode available
    if (-not $process.WaitForExit(60000)) {
        $process.Kill()
        throw 'The packaged application did not end its smoke test'
    }
    if ($process.ExitCode -ne 0) { throw "The packaged application ended with $($process.ExitCode)" }
} finally {
    $env:PATH = $path
}

Get-ChildItem $Destination -Recurse -File |
    Sort-Object FullName |
    ForEach-Object {
        $relative = [IO.Path]::GetRelativePath($Destination, $_.FullName).Replace('\', '/')
        "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant())  $relative"
    } | Set-Content (Join-Path $Destination 'SHA256SUMS.txt') -Encoding ascii
Write-Host "Portable folder ready: $Destination"

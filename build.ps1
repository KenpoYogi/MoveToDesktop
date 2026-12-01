<#
.SYNOPSIS
    Builds MoveToDesktop and collects the finished app in .\dist.

.DESCRIPTION
    Needs Visual Studio 2026 (or its Build Tools) with the "Desktop development with C++"
    workload and the .NET Framework 4.8 targeting pack.

    The parts must be built in order: the hook DLL and the runner for both Win32 and x64,
    then the settings app, which copies them next to MoveToDesktop.exe.

.EXAMPLE
    .\build.ps1
#>
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    throw 'Visual Studio or its Build Tools are not installed (vswhere.exe not found).'
}
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\amd64\MSBuild.exe' |
    Select-Object -First 1
if (-not $msbuild) {
    throw 'MSBuild was not found. Install the Visual Studio Build Tools.'
}

function Invoke-MSBuild {
    & $msbuild @args /nologo /verbosity:minimal
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed: $args"
    }
}

Push-Location $root
try {
    foreach ($platform in 'Win32', 'x64') {
        Invoke-MSBuild 'Hook\Hook.vcxproj' "/p:Configuration=$Configuration" "/p:Platform=$platform"
        Invoke-MSBuild 'MoveToDesktopRunner\MoveToDesktopRunner.vcxproj' "/p:Configuration=$Configuration" "/p:Platform=$platform"
    }
    Invoke-MSBuild 'MoveToDesktop.sln' '-t:restore' '-p:RestorePackagesConfig=true'
    Invoke-MSBuild 'MoveToDesktop\MoveToDesktop.csproj' "/p:Configuration=$Configuration"

    $output = Join-Path $root "MoveToDesktop\bin\$Configuration"
    $dist = Join-Path $root 'dist'
    $app = Join-Path $dist 'MoveToDesktop'
    if (Test-Path $dist) {
        Remove-Item -Recurse -Force $dist
    }
    New-Item -ItemType Directory -Force $app | Out-Null
    Get-ChildItem $output -File | Where-Object { $_.Extension -notin '.pdb', '.xml' } |
        Copy-Item -Destination $app
    Copy-Item (Join-Path $root 'MoveToDesktop.ini') $app
    Compress-Archive -Path $app -DestinationPath (Join-Path $dist 'MoveToDesktop.zip')

    Write-Host "`nBuilt MoveToDesktop ($Configuration):"
    Get-ChildItem $app | ForEach-Object { Write-Host "  $($_.Name)" }
    Write-Host "`nApp folder: $app"
    Write-Host "Zip:        $(Join-Path $dist 'MoveToDesktop.zip')"
}
finally {
    Pop-Location
}

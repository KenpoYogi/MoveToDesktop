<#
.SYNOPSIS
    Builds MoveToDesktop and collects the finished app in .\dist.

.DESCRIPTION
    Needs Visual Studio 2026 (or its Build Tools) with the "Desktop development with C++"
    workload and the .NET Framework 4.8 targeting pack.

    The parts must be built in order: the hook DLL for both Win32 and x64, which this script
    names after its content, then the runners, which load the DLL by that name, then the
    settings app, which copies them all next to MoveToDesktop.exe.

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
    }

    # Name each hook DLL after its content, such as hook.x64.1a2b3c4d.dll, so a new build never takes the
    # name of an old one. Programs can keep the old DLL loaded after MoveToDesktop exits, and Windows gives
    # them that old copy when a hook asks for the same path again, which crashes them.
    $hookNames = @{}
    foreach ($arch in 'x86', 'x64') {
        $hash = (Get-FileHash "Hook\hook.$arch.dll" -Algorithm SHA256).Hash.Substring(0, 8).ToLowerInvariant()
        $hookNames[$arch] = "hook.$arch.$hash.dll"
    }
    Invoke-MSBuild 'MoveToDesktopRunner\MoveToDesktopRunner.vcxproj' "/p:Configuration=$Configuration" '/p:Platform=Win32' "/p:HookDllName=$($hookNames.x86)"
    Invoke-MSBuild 'MoveToDesktopRunner\MoveToDesktopRunner.vcxproj' "/p:Configuration=$Configuration" '/p:Platform=x64' "/p:HookDllName=$($hookNames.x64)"

    $output = Join-Path $root "MoveToDesktop\bin\$Configuration"
    # Hook DLLs of earlier builds would otherwise end up in dist.
    if (Test-Path $output) {
        Get-ChildItem $output -Filter 'hook.*.dll' | Remove-Item
    }
    Invoke-MSBuild 'MoveToDesktop.sln' '-t:restore' '-p:RestorePackagesConfig=true'
    Invoke-MSBuild 'MoveToDesktop\MoveToDesktop.csproj' "/p:Configuration=$Configuration" "/p:HookX86Name=$($hookNames.x86)" "/p:HookX64Name=$($hookNames.x64)"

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

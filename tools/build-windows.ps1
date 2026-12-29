#Requires -Version 7.4
param([Parameter(Mandatory)][string]$Output)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
Set-Location (Join-Path $PSScriptRoot '..')

function Set-StaticRuntime([string]$Runtime) {
    $studio = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    Import-Module (Join-Path $studio 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $studio -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
    Copy-Item "$env:VCToolsInstallDir\lib\x64\libcmt.lib" "$Runtime\msvcrt.lib"
    Copy-Item "$env:VCToolsInstallDir\lib\x64\libvcruntime.lib" "$Runtime\vcruntime.lib"
    Copy-Item "$env:UniversalCRTSdkDir\Lib\$env:UCRTVersion\ucrt\x64\ucrt.lib" "$Runtime\libucrt.lib"
    $env:LIB = "$Runtime;$env:LIB"
}

function Assert-Clean([string]$Program) {
    $latin = [Text.Encoding]::Latin1
    $text = $latin.GetString([IO.File]::ReadAllBytes($Program))
    if ($text -match '(?i)(vcruntime|msvcp)\d+\w*\.dll') { throw "CleanX needs $($Matches[0]), which Windows does not always have" }
    foreach ($place in $HOME, $PWD.Path, $env:BLOOD_CACHE_DIR | Where-Object { $_ }) {
        foreach ($path in $place, $place.Replace('\', '/')) {
            foreach ($encoding in [Text.Encoding]::UTF8, [Text.Encoding]::Unicode) {
                $written = $latin.GetString($encoding.GetBytes($path))
                if ($text.Contains($written, [StringComparison]::OrdinalIgnoreCase)) { throw "CleanX contains the path $path" }
            }
        }
    }
}

$folder = Join-Path $Output 'CleanX'
$runtime = Join-Path ([IO.Path]::GetTempPath()) "runtime-$([guid]::NewGuid())"
if (Test-Path $folder) { Remove-Item -Recurse -Force $folder }
New-Item -ItemType Directory -Force "$folder\licenses", $runtime | Out-Null
try {
    Set-StaticRuntime $runtime
    $env:BLOOD_CPU = 'x86-64-v2'
    blood build cleanx.app.main --release -o "$folder\CleanX.exe"
} finally {
    Remove-Item -Recurse -Force $runtime
}
Assert-Clean "$folder\CleanX.exe"
Copy-Item LICENSE "$folder\licenses\CleanX.txt"
Copy-Item pkg\LICENSE "$folder\licenses\Blood.txt"

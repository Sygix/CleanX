param([Parameter(Mandatory)][string]$Output)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
Set-Location (Join-Path $PSScriptRoot '..')

function Set-StaticRuntime {
    $studio = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    Import-Module (Join-Path $studio 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $studio -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
    $runtime = Join-Path ([IO.Path]::GetTempPath()) "runtime-$([guid]::NewGuid())"
    New-Item -ItemType Directory $runtime | Out-Null
    Copy-Item "$env:VCToolsInstallDir\lib\x64\libcmt.lib" "$runtime\msvcrt.lib"
    Copy-Item "$env:VCToolsInstallDir\lib\x64\libvcruntime.lib" "$runtime\vcruntime.lib"
    Copy-Item "$env:UniversalCRTSdkDir\Lib\$env:UCRTVersion\ucrt\x64\ucrt.lib" "$runtime\libucrt.lib"
    $env:LIB = "$runtime;$env:LIB"
}

$folder = Join-Path $Output 'CleanX'
New-Item -ItemType Directory -Force "$folder\licenses" | Out-Null
Set-StaticRuntime
$env:BLOOD_CPU = 'x86-64-v2'
blood build cleanx.app.main --release -o "$folder\CleanX.exe"
$text = [Text.Encoding]::Latin1.GetString([IO.File]::ReadAllBytes("$folder\CleanX.exe"))
if ($text -match '(?i)(vcruntime|msvcp)\d+\w*\.dll') { throw "CleanX needs $($Matches[0]), which Windows does not always have" }
Copy-Item LICENSE "$folder\licenses\CleanX.txt"
Copy-Item pkg\LICENSE "$folder\licenses\Blood.txt"

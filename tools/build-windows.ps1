param([Parameter(Mandatory)][string]$Output)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
Set-Location (Join-Path $PSScriptRoot '..')

$folder = Join-Path $Output 'CleanX'
New-Item -ItemType Directory -Force "$folder\licenses" | Out-Null
$env:BLOOD_CPU = 'x86-64-v2'
blood build cleanx.app.main --release -o "$folder\CleanX.exe"
Copy-Item LICENSE "$folder\licenses\CleanX.txt"
Copy-Item pkg\LICENSE "$folder\licenses\Blood.txt"

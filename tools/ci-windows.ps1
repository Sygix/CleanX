param(
    [Parameter(Mandatory)][ValidateSet('test', 'build')][string]$Task,
    [string]$Output = 'dist'
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Set-Location (Join-Path $PSScriptRoot '..')

$blood = 'https://github.com/anomalyco/blood/releases/download/v0.0.25/blood-0.0.25-windows-x86_64.zip'
$bloodSha = '5a1b0c39c73243f5371d05e60f9f9880255f1d8e3b5069a86c4c77f4bf81b914'

$tools = Join-Path $env:RUNNER_TEMP 'blood'
$archive = Join-Path $env:RUNNER_TEMP 'blood.zip'
curl.exe -fsSL --retry 5 --retry-all-errors -o $archive $blood
if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $bloodSha) { throw 'the Blood archive is not the expected one' }
Expand-Archive $archive $tools
$program = Get-ChildItem $tools -Recurse -Filter blood.exe | Select-Object -First 1
$env:PATH = "$($program.DirectoryName);$env:ProgramFiles\LLVM\bin;$env:PATH"

& "$env:ProgramFiles\Git\bin\bash.exe" tools/setup.sh

if ($Task -eq 'test') {
    $failed = @()
    foreach ($package in 'core', 'cleanup', 'cleanup/live', 'history', 'look', 'app') {
        Write-Host "== $package"
        $only = if ($package -eq 'cleanup/live') { @('-k', 'Windows') } else { @() }
        try { blood test "cleanx/$package" @only --show-output } catch { $failed += $package }
    }
    if ($failed) { throw "tests failed: $($failed -join ', ')" }
} else {
    & (Join-Path $PSScriptRoot 'build-windows.ps1') $Output
    & (Join-Path $PSScriptRoot 'open-windows.ps1') (Join-Path $Output 'CleanX\CleanX.exe') (Join-Path $Output 'window')
}
